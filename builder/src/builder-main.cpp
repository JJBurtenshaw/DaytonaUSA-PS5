// Daytona PS5 on-console compile benchmark. Runs clang -cc1 in-process.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <mutex>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/stat.h>
#include <dirent.h>
#include <cctype>
#include <cerrno>
#include <algorithm>
#include "llvm/ADT/ArrayRef.h"
#include "ps5platform/heap.h"

int cc1_main(llvm::ArrayRef<const char*> Argv, const char* Argv0, void* MainAddr);
extern "C" int ps5_lld_link(int argc, const char** argv, char* errbuf, unsigned long errcap);
int ps5_native_tool_main(int argc, char** argv);
int d08_prepare_main(int,char**);
int d08_import_main(int,char**);
int d08_tgp_main(int,char**);
int d08_snd_main(int,char**);
int d08_i960_main(int,char**);
#include "sha256.h"
#include "progress.h"
// Bar layout from PS5 timings (seconds): generate 8, compile 27, link 11, convert 4.6, sign 3, install 2 (~56 total)
static const double B_GEN=0.0,B_CC=0.14,B_LINK=0.62,B_CONV=0.82,B_SIGN=0.90,B_INST=0.95,B_END=1.0;
static std::atomic<int> files_done{0};
static void fail_screen(const char* what,int code){char b[160];std::snprintf(b,sizeof b,"%s (code %d)",what,code);progress_finish(0,b);}

extern "C" int sceSystemServiceLoadExec(const char*, char* const*);
extern "C" int sceKernelUsleep(unsigned);

// Where the builder's files live. Title mode: the builder ships inside the game's own
// title folder and swaps itself for the game when the build succeeds.
#define TITLE_DIR "/data/homebrew/PPSA98638"
#define DEV_ROOT "/data/daytona-cc"
static std::string g_root=DEV_ROOT;
static bool g_title_mode=false;
static std::string RP(const char* rel){return g_root+rel;}
#include "cc1_template.inc"

static std::mutex log_mu;
static int log_fd=-1;
static void lograw(const char* b,size_t n){
  if(log_fd<0) log_fd=open(g_title_mode? "/data/daytona-build-log.txt" : RP("/bench-log.txt").c_str(),O_WRONLY|O_CREAT|O_APPEND,0666);
  if(log_fd>=0){ssize_t r=write(log_fd,b,n);(void)r;}
}
static void logf(const char* fmt,...) __attribute__((format(printf,1,2)));
static void logf(const char* fmt,...){
  char b[1024]; va_list ap; va_start(ap,fmt); int n=vsnprintf(b,sizeof b,fmt,ap); va_end(ap);
  if(n<0)return; if((size_t)n>=sizeof b)n=sizeof b-1;
  std::lock_guard<std::mutex> g(log_mu); lograw(b,(size_t)n);
}
static double now(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}

static int compile_path(const std::string& src,const std::string& out,const char* name,const char* opt){
  std::vector<std::string> st; st.reserve(sizeof TEMPLATE/sizeof *TEMPLATE);
  bool nextIsMainName=false;
  for(const char* t: TEMPLATE){
    std::string a=t;
    if(nextIsMainName){a=name;nextIsMainName=false;}
    else if(a=="-main-file-name")nextIsMainName=true;
    else if(a=="@SRC@")a=src;
    else if(a=="@OUT@")a=out;
    else if(opt && a=="-O3")a=opt;
    size_t p; while((p=a.find("@ROOT@"))!=std::string::npos)a.replace(p,6,g_root);
    st.push_back(a);
  }
  std::vector<const char*> argv; for(auto& s:st)argv.push_back(s.c_str());
  double t0=now();
  int rc=cc1_main(argv,"clang",(void*)&compile_path);
  logf("FILE %s rc=%d seconds=%.2f\n",name,rc,now()-t0);
  { int d=++files_done; char b[96]; std::snprintf(b,sizeof b,"%d of 26 files compiled",d); progress_detail(b); }
  return rc;
}
static int compile_one(const std::string& f){
  std::string base=f.substr(0,f.size()-4);
  std::string src = (f=="tgp_gen.cpp"||f=="snd_gen.cpp") ? g_root+"/work/"+f : g_root+"/work/generated/"+f;
  return compile_path(src,g_root+"/out/"+base+".o",f.c_str(),nullptr);
}

// ---- crash reporting ----
static void on_fault(int sig,siginfo_t* si,void* uc){
  char b[256];
  struct ps5_heap_stats h{}; ps5_heap_stats(&h);
  int n=snprintf(b,sizeof b,"FAULT sig=%d code=%d addr=%p compile_one=%p ucontext=%p heap_base=%#lx heap_range=%zu mapped=%zu peak=%zu owned_fault=%d\n",
    sig,si?si->si_code:0,si?si->si_addr:nullptr,(void*)&compile_one,uc,(unsigned long)h.range_base,h.range_bytes,h.mapped_bytes,h.peak_bytes,(int)(si&&ps5_heap_owns(si->si_addr)));
  lograw(b,(size_t)n);
  const unsigned long* w=(const unsigned long*)uc;
  const unsigned long* sp=(const unsigned long*)w[31];
  for(int i=0;i<2048;i++){unsigned long v=sp[i]; if(v>=0x400000&&v<0x5400000){n=snprintf(b,sizeof b,"RET[%d] %#lx\n",i,v);lograw(b,(size_t)n);}}
  _exit(3);
}
static void install_fault(){
  static char alt[1<<16]; stack_t ss{}; ss.ss_sp=alt; ss.ss_size=sizeof alt; sigaltstack(&ss,nullptr);
  struct sigaction sa{}; sa.sa_sigaction=on_fault; sa.sa_flags=SA_SIGINFO|SA_ONSTACK; sigemptyset(&sa.sa_mask);
  for(int s: {SIGSEGV,SIGBUS,SIGILL,SIGFPE,SIGABRT,SIGTRAP}) sigaction(s,&sa,nullptr);
}

// ---- threads with big stacks (clang recurses deeply) ----
static void* trampoline(void* p){
  static thread_local bool alt_done=false;
  if(!alt_done){static std::atomic<int> k{0}; static char alts[16][1<<16]; int i=k++; if(i<16){stack_t ss{}; ss.ss_sp=alts[i]; ss.ss_size=sizeof alts[i]; sigaltstack(&ss,nullptr);} alt_done=true;}
  (*(std::function<void()>*)p)(); return nullptr;
}
static void run_big_stack(std::vector<std::function<void()>>& jobs){
  std::vector<pthread_t> ts(jobs.size()); std::vector<bool> ok(jobs.size(),false);
  for(size_t i=0;i<jobs.size();i++){
    int rc=-1; size_t mb=0;
    for(size_t want: {64u,32u,16u}){
      pthread_attr_t a;pthread_attr_init(&a);pthread_attr_setstacksize(&a,want<<20);
      rc=pthread_create(&ts[i],&a,trampoline,&jobs[i]);pthread_attr_destroy(&a);
      if(rc==0){mb=want;break;}
    }
    ok[i]=(rc==0);
    if(rc!=0) logf("THREAD_CREATE_FAILED %zu rc=%d stack_mb=%zu\n",i,rc,mb);
  }
  for(size_t i=0;i<ts.size();i++) if(ok[i]) pthread_join(ts[i],nullptr);
}


static std::vector<std::string> read_lines(const char* path){
  std::vector<std::string> v; FILE* f=std::fopen(path,"r"); if(!f)return v;
  char b[4096]; while(std::fgets(b,sizeof b,f)){size_t n=std::strlen(b); while(n&&(b[n-1]=='\n'||b[n-1]=='\r'))b[--n]=0; if(n)v.push_back(b);} std::fclose(f); return v;
}
// The shipped response files name DEV_ROOT; rewrite them for wherever the builder lives.
static bool relocate_file(const std::string& src,const std::string& dst){
  FILE* f=std::fopen(src.c_str(),"rb"); if(!f)return false;
  std::string d; char b[65536]; size_t n; while((n=std::fread(b,1,sizeof b,f))>0)d.append(b,n); std::fclose(f);
  const std::string from=DEV_ROOT; size_t p=0; while((p=d.find(from,p))!=std::string::npos){d.replace(p,from.size(),g_root);p+=g_root.size();}
  FILE* o=std::fopen(dst.c_str(),"wb"); if(!o)return false; bool ok=std::fwrite(d.data(),1,d.size(),o)==d.size(); return std::fclose(o)==0&&ok;
}
static int run_native_tool(const char* argsfile){
  std::vector<std::string> a=read_lines(argsfile); if(a.empty())return -1;
  std::vector<char*> argv; static char name[]="ps5-native-tool"; argv.push_back(name);
  for(auto& s:a)argv.push_back(s.data()); argv.push_back(nullptr);
  return ps5_native_tool_main((int)a.size()+1,argv.data());
}
static std::string file_sha256(const char* path){
  FILE* f=std::fopen(path,"rb"); if(!f)return "missing";
  Sha256 h; std::vector<unsigned char> b(1<<20); size_t n; while((n=std::fread(b.data(),1,b.size(),f))>0)h.update(b.data(),n); std::fclose(f);
  return h.hex();
}

static int invoke(int (*entry)(int,char**),std::vector<std::string> args){
  std::vector<char*> argv; for(auto& a:args)argv.push_back(a.data()); argv.push_back(nullptr);
  int rc=-1; std::vector<std::function<void()>> j{[&]{rc=entry((int)args.size(),argv.data());}}; run_big_stack(j); return rc;
}
static bool exists(const std::string& p){struct stat st{};return stat(p.c_str(),&st)==0;}
// stat()'s struct layout from these headers doesn't match the PS5 libc, so S_ISDIR is unreliable here:
// a folder is whatever opendir() accepts.
static bool is_dir(const std::string& p){ if(DIR* d=opendir(p.c_str())){closedir(d);return true;} return false; }
static void rm_tree(const std::string& d){
  // Read the whole directory first, then delete: deleting while readdir() walks a
  // directory can skip entries on the PS5, which left old build output behind.
  for(int pass=0;pass<3;pass++){
    std::vector<std::string> names;
    if(DIR* dp=opendir(d.c_str())){ while(dirent* e=readdir(dp)){ std::string n=e->d_name; if(n!="."&&n!="..")names.push_back(n);} closedir(dp); }
    else break;
    if(names.empty())break;
    for(auto& n:names){ std::string p=d+"/"+n; if(is_dir(p))rm_tree(p); else unlink(p.c_str()); }
  }
  rmdir(d.c_str());
}
// ROM inputs: every file in these folders, and one level of subfolders, whatever it is named.
// prepare finds each required ROM by size and CRC32 (then SHA-256) inside ZIPs or as a loose file.
// A USB drive's top level is only searched for .zip files.
static std::vector<std::string> find_roms(){
  std::vector<std::string> out; const size_t cap=200;
  std::string rr=RP("/roms"), tr=std::string(TITLE_DIR)+"/roms";
  auto lower=[](std::string s){for(auto& c:s)c=(char)tolower((unsigned char)c);return s;};
  auto add_dir=[&](const std::string& d,bool zips_only,int depth,auto& self)->void{
    DIR* dp=opendir(d.c_str()); if(!dp)return;
    std::vector<std::string> names; while(dirent* e=readdir(dp)){std::string n=e->d_name; if(n!="."&&n!=".."&&n[0]!='.')names.push_back(n);} closedir(dp);
    std::sort(names.begin(),names.end());
    for(auto& n:names){ if(out.size()>=cap)return; std::string p=d+"/"+n, l=lower(n);
      if(is_dir(p)){ if(depth>0)self(p,zips_only,depth-1,self); continue; }
      if(l=="put-roms-here.txt")continue;
      if(zips_only&&!(l.size()>4&&l.compare(l.size()-4,4,".zip")==0))continue;
      if(std::find(out.begin(),out.end(),p)==out.end())out.push_back(p); } };
  for(const std::string& d:{tr,rr,std::string("/data/roms"),std::string("/mnt/usb0/roms"),std::string("/mnt/usb1/roms")}) add_dir(d,false,1,add_dir);
  for(const char* d:{"/mnt/usb0","/mnt/usb1"}) add_dir(d,true,0,add_dir);
  return out;
}
// The ROM screen: prepare's report, cut down to the ROMs that are missing or wrong.
static void show_rom_report(const std::string& path){
  std::vector<std::string> lines=read_lines(path.c_str()); std::string list; int ok=0,bad=0;
  for(auto& l:lines){ char kind[16]={0},name[64]={0},want[16]={0},got[32]={0};
    int n=std::sscanf(l.c_str(),"%15s %63s %15s %31s",kind,name,want,got); if(n<2)continue; std::string k=kind;
    if(k=="OK"){ok++;continue;}
    if(k=="SKIP"){logf("ROM_%s\n",l.c_str());continue;}
    logf("ROM_%s\n",l.c_str()); bad++; char row[160];
    if(k=="MISSING") std::snprintf(row,sizeof row,"%s\tmissing (CRC %s)",name,want);
    else if(k=="WRONG"&&std::strncmp(got,"size-",5)==0) std::snprintf(row,sizeof row,"%s\twrong size (%s bytes)",name,got+5);
    else if(k=="WRONG") std::snprintf(row,sizeof row,"%s\twrong CRC %s, need %s",name,got,want);
    else std::snprintf(row,sizeof row,"%s\tbad dump (CRC %s matches, data differs)",name,want);
    list+=row; list+="\n"; }
  char head[160]; std::snprintf(head,sizeof head,"%d of %d ROMs found. These are missing or wrong:",ok,ok+bad);
  progress_message_only(1); progress_detail(head); progress_list(list.c_str());
}
static int run_generators(){
  std::string w=g_root+"/work";
  rm_tree(w); if(exists(w)) logf("WORK_NOT_REMOVED %s errno=%d\n",w.c_str(),errno);
  unlink((w+"/prepared/daytona93.zip").c_str());
  mkdir(w.c_str(),0777); mkdir((w+"/prepared").c_str(),0777); mkdir((w+"/daytona93").c_str(),0777); mkdir((w+"/generated").c_str(),0777);
  std::vector<std::string> roms=find_roms();
  for(auto& r:roms)logf("ROM_FOUND %s\n",r.c_str());
  const std::string tr=std::string(TITLE_DIR)+"/roms";
  if(roms.empty()){logf("ROM_MISSING put the Daytona USA ROMs in %s\n",tr.c_str());progress_message_only(1);progress_detail(("Put your Daytona USA ROM zips (daytona.zip and daytona93.zip) in "+tr).c_str());return 10;}
  progress_stage("Checking your ROMs",B_GEN,B_GEN+0.02,1);
  const std::string report=w+"/rom-report.txt";
  double t=now(); std::vector<std::string> a={"prepare","--report",report,w+"/prepared/daytona93.zip"}; for(auto& r:roms)a.push_back(r);
  int rc=invoke(d08_prepare_main,a); logf("PREPARE rc=%d seconds=%.2f\n",rc,now()-t);
  if(rc==2){show_rom_report(report);return 16;}
  if(rc!=0)return 11;
  logf("PREPARED_ZIP sha256=%s\n",file_sha256((w+"/prepared/daytona93.zip").c_str()).c_str());
  progress_stage("Reading the ROMs",B_GEN+0.02,B_GEN+0.11,5.6); t=now(); rc=invoke(d08_import_main,{"m2import",w+"/prepared/daytona93.zip",w+"/daytona93"}); logf("IMPORT rc=%d seconds=%.2f\n",rc,now()-t); if(rc!=0)return 12;
  progress_stage("Translating the geometry processor",B_GEN+0.11,B_GEN+0.115,0.1); t=now(); rc=invoke(d08_tgp_main,{"m2tgprecomp",w+"/daytona93/tgp_program.bin",w+"/tgp_gen.cpp"}); logf("TGP rc=%d seconds=%.2f\n",rc,now()-t); if(rc!=0)return 13;
  progress_stage("Translating the sound CPU",B_GEN+0.115,B_GEN+0.12,0.1); t=now(); rc=invoke(d08_snd_main,{"m2sndrecomp",w+"/daytona93/sound_program.bin",w+"/snd_gen.cpp"}); logf("SND rc=%d seconds=%.2f\n",rc,now()-t); if(rc!=0)return 14;
  progress_stage("Translating the main CPU",B_GEN+0.12,B_CC,1); t=now(); rc=invoke(d08_i960_main,{"m2recomp",w+"/daytona93/program.bin",w+"/generated","--seeds",g_root+"/seeds/daytona93.txt","--hooks",g_root+"/seeds/daytona93_hooks.txt"}); logf("I960 rc=%d seconds=%.2f\n",rc,now()-t); if(rc!=0)return 15;
  logf("GEN chunk_000 sha256=%s\n",file_sha256((w+"/generated/chunk_000.cpp").c_str()).c_str());
  return 0;
}

static bool copy_file(const std::string& a,const std::string& b){
  FILE* i=std::fopen(a.c_str(),"rb"); if(!i)return false; FILE* o=std::fopen(b.c_str(),"wb"); if(!o){std::fclose(i);return false;}
  std::vector<char> buf(1<<20); size_t n; bool ok=true; while((n=std::fread(buf.data(),1,buf.size(),i))>0) if(std::fwrite(buf.data(),1,n,o)!=n){ok=false;break;}
  std::fclose(i); if(std::fclose(o)!=0)ok=false; return ok;
}
// The qualified title (contracts/title-lock.json). Never changes an existing title.
static int assemble_title(){
  struct Pin{const char* rel; const char* src; const char* sha;};
  const std::string R=g_root;
  const Pin pins[]={
    {"eboot.bin",nullptr,"7846c9df9842ed8255f1f63455e1f285c23b426c1eb9aed838db49ce1f17493c"},
    {"roms/daytona93.zip",nullptr,"a4d52932ca015b505f419a4b3d9ede0c7a4df91735d4ec2f1f0e0b3b7b25ef82"},
    {"sce_module/libc.prx",nullptr,"7e82ce9a4259d0db815e7e734ed49afd7bd4aaf33beaefa968ba6d1ff8a8b315"},
    {"sce_sys/icon0.png",nullptr,"662bbc21c216826be8d6d3781bb454c96f3410b67c8c405088dd405b1ad2cc60"},
    {"sce_sys/param.json",nullptr,"84eda2ef4669977477c85d48bc02851a1f47cfee957c2720506e39628302b530"},
    {"sce_sys/pic0.dds",nullptr,"82454031c0f20b3d00b5c222101819aac6167d7f821e73ce51a9284346e1464c"},
    {"sce_sys/pic1.dds",nullptr,"82454031c0f20b3d00b5c222101819aac6167d7f821e73ce51a9284346e1464c"}};
  auto source=[&](const std::string& rel)->std::string{
    if(rel=="eboot.bin")return R+"/out/eboot.bin";
    if(rel=="roms/daytona93.zip")return R+"/work/prepared/daytona93.zip";
    return R+"/title/"+rel; };
  const std::string dest="/data/homebrew/PPSA98638", tmp="/data/homebrew/.PPSA98638-new";
  if(exists(dest)){
    bool same=true; for(auto& p:pins) if(file_sha256((dest+"/"+p.rel).c_str())!=p.sha){same=false; logf("TITLE_EXISTING_DIFFERS %s\n",p.rel);}
    if(same){logf("TITLE %s ALREADY_EXACT\n",dest.c_str()); return 0;}
    logf("TITLE %s EXISTS_DIFFERENT_WILL_BACK_UP\n",dest.c_str());
  }
  mkdir("/data/homebrew",0777); rm_tree(tmp); mkdir(tmp.c_str(),0777);
  mkdir((tmp+"/sce_module").c_str(),0777); mkdir((tmp+"/sce_sys").c_str(),0777); mkdir((tmp+"/roms").c_str(),0777);
  for(auto& p:pins){
    std::string src=source(p.rel), dst=tmp+"/"+p.rel;
    if(!copy_file(src,dst)){logf("TITLE_COPY_FAILED %s\n",p.rel);rm_tree(tmp);return 31;}
    std::string h=file_sha256(dst.c_str());
    if(h!=p.sha){logf("TITLE_PIN_MISMATCH %s %s\n",p.rel,h.c_str());rm_tree(tmp);return 32;}
  }
  // The new copy is complete and verified. Only now move any older install aside (never delete it).
  std::string backup;
  if(exists(dest)){
    time_t now_t=time(nullptr); struct tm tmv{}; localtime_r(&now_t,&tmv); char ts[32]; std::snprintf(ts,sizeof ts,"%04d%02d%02d-%02d%02d%02d",tmv.tm_year+1900,tmv.tm_mon+1,tmv.tm_mday,tmv.tm_hour,tmv.tm_min,tmv.tm_sec);
    backup=dest+"-old-"+ts;
    if(rename(dest.c_str(),backup.c_str())!=0){logf("TITLE_BACKUP_FAILED errno=%d\n",errno);rm_tree(tmp);return 34;}
    logf("TITLE_BACKUP %s\n",backup.c_str());
  }
  if(rename(tmp.c_str(),dest.c_str())!=0){
    logf("TITLE_RENAME_FAILED errno=%d\n",errno);
    if(!backup.empty() && rename(backup.c_str(),dest.c_str())==0) logf("TITLE_BACKUP_RESTORED\n");
    rm_tree(tmp); return 33;}
  logf("TITLE %s %s\n",dest.c_str(),backup.empty()?"CREATED_EXACT":"REPLACED_EXACT"); return 0;
}

// Title mode: the builder is the game's own title. Once the game is built and verified,
// swap the game's eboot.bin in for the builder's, so the same icon launches the game.
static const char* PIN_ZEROED_ELF="713091cb2c4576f1a45f5f7972a8ede0258121facbe996c2cf52e3bba6ebc1b5";
static const char* PIN_EBOOT="7846c9df9842ed8255f1f63455e1f285c23b426c1eb9aed838db49ce1f17493c";  // signed after zeroing; an FTP download decrypts it back to PIN_ZEROED_ELF
static const char* PIN_LIBC_GAME="8a29784545983fffd7428446912711ec4e269672673e2d281612d3dbf4c39e88";  // signed; decrypts to the reference 7e82ce9a
static const char* PIN_PARAM_BUILDER="b93916e68b79403d5d97f7245e8d0319f017513c140de21851e23b9a99af3164";  // 1.0's param.json: what the builder runs with
static const char* PIN_PARAM_GAME="84eda2ef4669977477c85d48bc02851a1f47cfee957c2720506e39628302b530";     // the game's, with the 4.50 sound fix
static const char* PIN_ROM="a4d52932ca015b505f419a4b3d9ede0c7a4df91735d4ec2f1f0e0b3b7b25ef82";
// The converted eboot ends with a module-version table (after the "eboot.elf" PATH record).
// Current loaders reject the game when it is present, so zero it before signing, as the
// last known-good builds did. Verified by hash before and after.
static bool zero_version_table(const std::string& path){
  FILE* f=std::fopen(path.c_str(),"rb"); if(!f)return false;
  std::string d; char b[65536]; size_t n; while((n=std::fread(b,1,sizeof b,f))>0)d.append(b,n); std::fclose(f);
  static const char mark[]="PATH\x10\0\0\0\n\0\0\0eboot.elf"; const size_t ml=sizeof mark; // includes the trailing NUL
  size_t at=d.rfind(std::string(mark,ml)); if(at==std::string::npos){logf("ZERO_TABLE marker missing\n");return false;}
  for(size_t i=at+ml;i<d.size();i++)d[i]=0;
  FILE* o=std::fopen(path.c_str(),"wb"); if(!o)return false; bool ok=std::fwrite(d.data(),1,d.size(),o)==d.size(); return std::fclose(o)==0&&ok;
}
// Make the title folder look exactly like the verified working install:
// first-run files present, and only daytona93.zip left in roms/.
static int copy_tree(const std::string& a,const std::string& b){
  mkdir(b.c_str(),0777); DIR* d=opendir(a.c_str()); if(!d)return 1; std::vector<std::string> names;
  while(dirent* e=readdir(d)){std::string n=e->d_name; if(n!="."&&n!="..")names.push_back(n);} closedir(d);
  int bad=0; for(auto& n:names){ std::string x=a+"/"+n,y=b+"/"+n; if(is_dir(x)) bad+=copy_tree(x,y); else if(!copy_file(x,y)) bad++; }
  return bad;
}
static int finish_title_layout(){
  const std::string T=TITLE_DIR;
  // move everything but daytona93.zip out of roms/, outside /data/homebrew so nothing rescans it
  const std::string keep="/data/daytona-rom-originals"; mkdir(keep.c_str(),0777);
  DIR* d=opendir((T+"/roms").c_str()); std::vector<std::string> names;
  if(d){ while(dirent* e=readdir(d)){std::string n=e->d_name; if(n!="."&&n!=".."&&n!="daytona93.zip")names.push_back(n);} closedir(d); }
  for(auto& n:names){ std::string src=T+"/roms/"+n, dst=keep+"/"+n;
    if(n=="PUT-ROMS-HERE.txt"){unlink(src.c_str()); continue;}
    for(int i=2;exists(dst)&&i<100;i++) dst=keep+"/"+std::to_string(i)+"-"+n;
    if(rename(src.c_str(),dst.c_str())!=0){ if(copy_file(src,dst)) unlink(src.c_str()); else {logf("ROM_MOVE_FAILED %s errno=%d\n",n.c_str(),errno); return 57;} }
    logf("ROM_MOVED %s -> %s\n",n.c_str(),dst.c_str()); }
  logf("TITLE_LAYOUT_OK\n"); return 0;
}
static int install_in_place(){
  const std::string T=TITLE_DIR;
  struct Pin{const char* rel; const char* sha;};
  const Pin fixed[]={
    {"sce_module/libc.prx","e6ff45d16adf687855cc3b33b0c8a4132b6504360b221e0a34c7e99fb3ba0036"},  // signed shim: what the builder itself runs with
    {"sce_sys/icon0.png","662bbc21c216826be8d6d3781bb454c96f3410b67c8c405088dd405b1ad2cc60"},
    {"sce_sys/param.json",PIN_PARAM_BUILDER},
    {"sce_sys/pic0.dds","82454031c0f20b3d00b5c222101819aac6167d7f821e73ce51a9284346e1464c"},
    {"sce_sys/pic1.dds","82454031c0f20b3d00b5c222101819aac6167d7f821e73ce51a9284346e1464c"}};
  for(auto& p:fixed){ std::string h=file_sha256((T+"/"+p.rel).c_str()); if(h!=p.sha){logf("SWAP_TITLE_FILE_BAD %s %s\n",p.rel,h.c_str()); return 41;} }
  // stage both new files next to their final names and verify them before touching anything
  const std::string eb_new=T+"/eboot.game.new", rom_new=T+"/roms/daytona93.zip.new";
  if(!copy_file(RP("/out/eboot.bin"),eb_new)||file_sha256(eb_new.c_str())!=PIN_EBOOT){logf("SWAP_STAGE_EBOOT_FAILED\n");unlink(eb_new.c_str());return 42;}
  mkdir((T+"/roms").c_str(),0777);
  if(!copy_file(RP("/work/prepared/daytona93.zip"),rom_new)||file_sha256(rom_new.c_str())!=PIN_ROM){logf("SWAP_STAGE_ROM_FAILED\n");unlink(eb_new.c_str());unlink(rom_new.c_str());return 43;}
  // keep the user's own daytona93.zip under another name rather than overwrite it
  const std::string rom=T+"/roms/daytona93.zip";
  if(exists(rom) && file_sha256(rom.c_str())!=PIN_ROM){
    std::string keep=T+"/roms/daytona93-original.zip";
    for(int i=2;exists(keep)&&i<100;i++) keep=T+"/roms/daytona93-original-"+std::to_string(i)+".zip";
    if(rename(rom.c_str(),keep.c_str())!=0){logf("SWAP_KEEP_ROM_FAILED errno=%d\n",errno);return 44;}
    logf("SWAP_KEPT_ORIGINAL_ROM %s\n",keep.c_str());
  }
  if(rename(rom_new.c_str(),rom.c_str())!=0){logf("SWAP_ROM_FAILED errno=%d\n",errno);return 45;}
  // the game needs the unsigned shim with its module-version table zeroed; the builder needs the signed one
  const std::string lc=T+"/sce_module/libc.prx", lc_new=T+"/sce_module/libc.prx.new", lc_old=T+"/.libc-builder.prx";
  if(!copy_file(RP("/libc-game.prx"),lc_new)||file_sha256(lc_new.c_str())!=PIN_LIBC_GAME){logf("SWAP_STAGE_LIBC_FAILED\n");unlink(lc_new.c_str());unlink(eb_new.c_str());return 49;}
  // the eboot swap itself: builder out, game in; put the builder back if the second step fails
  const std::string eb=T+"/eboot.bin", eb_old=T+"/.eboot-builder.bin";
  if(rename(eb.c_str(),eb_old.c_str())!=0){logf("SWAP_MOVE_BUILDER_FAILED errno=%d\n",errno);return 46;}
  if(rename(eb_new.c_str(),eb.c_str())!=0){
    logf("SWAP_EBOOT_FAILED errno=%d\n",errno);
    if(rename(eb_old.c_str(),eb.c_str())==0) logf("SWAP_BUILDER_RESTORED\n");
    return 47;}
  if(file_sha256(eb.c_str())!=PIN_EBOOT){logf("SWAP_VERIFY_FAILED\n");return 48;}
  if(rename(lc.c_str(),lc_old.c_str())!=0||rename(lc_new.c_str(),lc.c_str())!=0){logf("SWAP_LIBC_FAILED errno=%d\n",errno); if(!exists(lc)) rename(lc_old.c_str(),lc.c_str()); return 50;}
  if(file_sha256(lc.c_str())!=PIN_LIBC_GAME){logf("SWAP_LIBC_VERIFY_FAILED\n");return 51;}
  unlink(lc_old.c_str());
  // The game gets its own param.json (the firmware 4.50 sound fix). The builder keeps
  // running with 1.0's: the game's smaller flexible-memory budget (298 MiB) is too small
  // for the builder's 64 MiB thread stacks, and pthread_create fails with EAGAIN.
  const std::string pj=T+"/sce_sys/param.json", pj_new=T+"/sce_sys/param.json.new";
  if(!copy_file(RP("/param-game.json"),pj_new)||file_sha256(pj_new.c_str())!=PIN_PARAM_GAME){logf("SWAP_STAGE_PARAM_FAILED\n");unlink(pj_new.c_str());return 52;}
  if(rename(pj_new.c_str(),pj.c_str())!=0){logf("SWAP_PARAM_FAILED errno=%d\n",errno);unlink(pj_new.c_str());return 53;}
  if(file_sha256(pj.c_str())!=PIN_PARAM_GAME){logf("SWAP_PARAM_VERIFY_FAILED\n");return 54;}
  logf("SWAP %s GAME_INSTALLED_EXACT\n",T.c_str());
  return finish_title_layout();
}
static int rm_fail=0, rm_files=0;
static void rm_tree_counted(const std::string& d){
  for(int pass=0;pass<3;pass++){
    std::vector<std::string> names;
    DIR* dp=opendir(d.c_str()); if(!dp){ if(pass==0){rm_fail++; logf("RM_OPENDIR_FAILED %s errno=%d\n",d.c_str(),errno);} break; }
    while(dirent* e=readdir(dp)){ std::string n=e->d_name; if(n!="."&&n!="..")names.push_back(n);} closedir(dp);
    if(names.empty())break;
    for(auto& n:names){ std::string p=d+"/"+n; if(is_dir(p)) rm_tree_counted(p);
      else if(unlink(p.c_str())==0) rm_files++;
      else if(pass==2){ rm_fail++; if(rm_fail<10) logf("RM_UNLINK_FAILED %s errno=%d\n",p.c_str(),errno);} }
  }
  if(rmdir(d.c_str())!=0){ rm_fail++; if(rm_fail<10) logf("RM_RMDIR_FAILED %s errno=%d\n",d.c_str(),errno);}
}
static void remove_builder_files(){
  // everything the build needed lives under builder/; the game needs none of it
  double t=now(); rm_tree_counted(g_root);
  if(unlink((std::string(TITLE_DIR)+"/.eboot-builder.bin").c_str())!=0) logf("BUILDER_EBOOT_KEPT errno=%d\n",errno);
  logf("BUILDER_REMOVED files=%d failures=%d exists_after=%d seconds=%.2f\n",rm_files,rm_fail,(int)exists(g_root),now()-t);
}
static int fix_fail=0;
static void open_up(const std::string& p,bool dir){
  if(chmod(p.c_str(),0777)!=0 && fix_fail++<5) logf("CHMOD_FAILED %s errno=%d\n",p.c_str(),errno);
  // chown lives only in libkernel_sys, which this app cannot load: leave ownership alone
}
// The console will only exec eboot.bin if it has the execute bit (EACCES otherwise; see
// playden-ps5 issue 590). Files this app writes come out rw-rw-rw-, so open everything up to 0777.
static void chmod_tree(const std::string& d){
  open_up(d,true); DIR* dp=opendir(d.c_str()); if(!dp)return; std::vector<std::string> names;
  while(dirent* e=readdir(dp)){std::string n=e->d_name; if(n!="."&&n!="..")names.push_back(n);} closedir(dp);
  for(auto& n:names){ std::string p=d+"/"+n; if(is_dir(p)) chmod_tree(p); else open_up(p,false); }
}
static int finalize_title(){
  // Files and folders you copied over FTP belong to root, so chmod on them fails with EPERM.
  // They are already 0777 from the upload, so only the files this app wrote must succeed.
  chmod_tree(TITLE_DIR);
  logf("CHMOD_0777 failures=%d (folders and files you uploaded are expected to refuse)\n",fix_fail);
  int bad=0;
  for(const char* f:{"/eboot.bin","/sce_module/libc.prx"}){ std::string p=std::string(TITLE_DIR)+f;
    if(chmod(p.c_str(),0777)!=0){ bad++; logf("CHMOD_REQUIRED_FAILED %s errno=%d\n",f,errno); } }
  return bad? 84 : 0;
}
static int verify_installed(){
  const std::string T=TITLE_DIR;
  struct Pin{const char* rel; const char* sha;};
  const Pin pins[]={
    {"eboot.bin",PIN_EBOOT},{"sce_module/libc.prx",PIN_LIBC_GAME},{"roms/daytona93.zip",PIN_ROM},
    {"sce_sys/icon0.png","662bbc21c216826be8d6d3781bb454c96f3410b67c8c405088dd405b1ad2cc60"},
    {"sce_sys/param.json",PIN_PARAM_GAME},
    {"sce_sys/pic0.dds","82454031c0f20b3d00b5c222101819aac6167d7f821e73ce51a9284346e1464c"},
    {"sce_sys/pic1.dds","82454031c0f20b3d00b5c222101819aac6167d7f821e73ce51a9284346e1464c"}};
  int bad=0;
  for(auto& p:pins){ std::string h=file_sha256((T+"/"+p.rel).c_str()); if(h!=p.sha){bad++; logf("FINAL_PIN_BAD %s %s\n",p.rel,h.c_str());} }
  if(bad) return 70;
  if(exists(T+"/builder")){logf("FINAL_BUILDER_STILL_PRESENT\n"); return 71;}
  for(const char* f:{"/.eboot-builder.bin","/.libc-builder.prx","/eboot.game.new","/sce_module/libc.prx.new","/roms/daytona93.zip.new"})
    if(exists(T+f)){logf("FINAL_LEFTOVER %s\n",f); return 72;}
  if(DIR* d=opendir((T+"/roms").c_str())){ int n=0; while(dirent* e=readdir(d)){std::string x=e->d_name; if(x!="."&&x!=".."&&x!="daytona93.zip"){n++; logf("FINAL_EXTRA_ROM %s\n",x.c_str());}} closedir(d); if(n) return 74; }
  logf("FINAL_VERIFY_OK\n"); return 0;
}
int main(int,char**){
  { struct stat st{}; if(stat(TITLE_DIR "/builder/link.rsp",&st)==0){ g_root=TITLE_DIR "/builder"; g_title_mode=true; } }
  logf("DAYTONA BUILDER 1.1.0-beta2 root=%s\n",g_root.c_str());
  { int pr=progress_start("Daytona USA for PS5 - 1.1.0 beta 2"); progress_set_total(56); if(pr!=0) logf("PROGRESS_SCREEN_FAILED rc=%d\n",pr); }
  // clang and lld print their errors to stderr: keep them
  if(std::freopen(g_title_mode? "/data/daytona-build-stderr.txt" : RP("/stderr.txt").c_str(),"w",stderr)) setvbuf(stderr,nullptr,_IONBF,0);
  install_fault();
  std::string outdir=g_root+"/out"; mkdir(outdir.c_str(),0777);
  // An FTP upload that keeps the PC's file modes (lftp mirror -R, for example) can leave the
  // title read-only to this app. Try to open it up first. That only works on what this app
  // owns: what the FTP server wrote belongs to root and refuses chmod (EPERM). Then check
  // every folder the build writes to, and if one still refuses, say how to fix it.
  if(g_title_mode){
    chmod_tree(TITLE_DIR); logf("PERMS_FIX chmod_failures=%d\n",fix_fail); fix_fail=0;
    std::string bad;
    for(const std::string& d:{outdir,std::string(TITLE_DIR),std::string(TITLE_DIR)+"/roms",std::string(TITLE_DIR)+"/sce_module",g_root}){
      std::string probe=d+"/.write-test"; int fd=open(probe.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0666);
      if(fd<0){ logf("NOT_WRITABLE %s errno=%d\n",d.c_str(),errno); if(bad.empty())bad=d; } else { close(fd); unlink(probe.c_str()); } }
    if(!bad.empty()){
      progress_message_only(1);
      progress_detail("The FTP upload left this folder read-only. Run chmod -R 777 /data/homebrew/PPSA98638 over FTP, then start again.");
      progress_finish(0,"Can't write to the PPSA98638 folder");
      if(log_fd>=0)fsync(log_fd); progress_wait_x(600); sceSystemServiceLoadExec("exit",nullptr); for(;;)sceKernelUsleep(100000); }
  }
  for(const char* f:{"/link.rsp","/native-convert.args","/native-sign.args"})
    if(!relocate_file(RP(f),RP("/out")+f)) logf("RELOCATE_FAILED %s\n",f);
  int threads=6;
  if(FILE* f=std::fopen(RP("/threads.txt").c_str(),"r")){if(std::fscanf(f,"%d",&threads)!=1)threads=6;std::fclose(f);}
  if(threads<1)threads=1; if(threads>16)threads=16;
  // longest first (measured on PS5), so the slowest file never runs last
  std::vector<std::string> files={"snd_gen.cpp","chunk_021.cpp","chunk_019.cpp","chunk_020.cpp","chunk_006.cpp",
    "chunk_022.cpp","chunk_000.cpp","tgp_gen.cpp","chunk_015.cpp","chunk_008.cpp","chunk_013.cpp","chunk_018.cpp",
    "chunk_012.cpp","chunk_005.cpp","chunk_011.cpp","chunk_016.cpp","chunk_017.cpp","chunk_010.cpp","chunk_001.cpp",
    "chunk_004.cpp","chunk_009.cpp","chunk_003.cpp","chunk_007.cpp","chunk_002.cpp","chunk_014.cpp","gen_table.cpp"};
  { double tg=now(); int grc=run_generators(); logf("GENERATE rc=%d seconds=%.2f\n",grc,now()-tg);
    if(grc!=0){ if(grc==10) progress_finish(0,"No Daytona ROMs found"); else if(grc==16) progress_finish(0,"Some ROMs are missing or wrong"); else fail_screen("Could not prepare the ROMs",grc); if(log_fd>=0)fsync(log_fd); progress_wait_x(600); sceSystemServiceLoadExec("exit",nullptr); for(;;)sceKernelUsleep(100000);} }
  logf("START threads=%d files=%zu\n",threads,files.size());
  progress_stage("Compiling the game",B_CC,B_LINK,27); progress_note("This only needs to be done once"); progress_detail("0 of 26 files compiled");
  double t0=now();
  std::atomic<size_t> next{0}; std::atomic<int> fails{0};
  std::vector<std::function<void()>> pool;
  for(int i=0;i<threads;i++)pool.push_back([&]{for(;;){size_t k=next++;if(k>=files.size())break;if(compile_one(files[k])!=0)fails++;}});
  run_big_stack(pool);
  double t1=now();
  logf("COMPILE_DONE failures=%d seconds=%.2f\n",fails.load(),t1-t0);
  // ---- link (LLD 21 in-process), convert, sign ----
  std::string err(1<<16,'\0'); int lrc=-1; double t2=t1,t3=t1,t4=t1; int crc=-1,src=-1;
  if(fails==0){
    unlink(RP("/out/combined.elf").c_str()); unlink(RP("/out/eboot.elf").c_str()); unlink(RP("/out/eboot.bin").c_str());
    std::string rsp="@"+RP("/out/link.rsp");
    const char* largv[]={"ld.lld",rsp.c_str()};
    std::vector<std::function<void()>> lj{[&]{lrc=ps5_lld_link(2,largv,err.data(),err.size());}};
    progress_stage("Linking",B_LINK,B_CONV,11); progress_note(""); progress_detail("");
    logf("LINK_BEGIN\n"); run_big_stack(lj); t2=now();
    logf("LINK rc=%d seconds=%.2f\n",lrc,t2-t1);
    if(err[0]){err.resize(std::strlen(err.c_str())); if(err.size()>3000)err.resize(3000); logf("LINK_OUTPUT %s\n",err.c_str());}
    if(lrc==0){
      logf("COMBINED_ELF sha256=%s\n",file_sha256(RP("/out/combined.elf").c_str()).c_str());
      progress_stage("Packaging",B_CONV,B_SIGN,4.6);
      std::vector<std::function<void()>> cj{[&]{crc=run_native_tool(RP("/out/native-convert.args").c_str());}}; run_big_stack(cj); t3=now();
      logf("CONVERT rc=%d seconds=%.2f eboot_elf_sha256=%s\n",crc,t3-t2,file_sha256(RP("/out/eboot.elf").c_str()).c_str());
      if(crc==0){
        if(file_sha256(RP("/out/eboot.elf").c_str())!="55fe18c37c1dfc1aa9db54b1764f4e4bd14eb14fc57ead2b4c822734acffaa19"){logf("CONVERT_UNEXPECTED\n");crc=60;}
        else if(!zero_version_table(RP("/out/eboot.elf"))){logf("ZERO_TABLE_FAILED\n");crc=61;}
        else logf("ZERO_TABLE eboot_elf_sha256=%s\n",file_sha256(RP("/out/eboot.elf").c_str()).c_str());
      }
      if(crc==0){
        if(file_sha256(RP("/out/eboot.elf").c_str())!=PIN_ZEROED_ELF){logf("ZERO_TABLE_UNEXPECTED\n");}
        progress_stage("Signing",B_SIGN,B_INST,3);
        std::vector<std::function<void()>> sj{[&]{src=run_native_tool(RP("/out/native-sign.args").c_str());}}; run_big_stack(sj); t4=now();
        std::string h=file_sha256(RP("/out/eboot.bin").c_str());
        logf("SIGN rc=%d seconds=%.2f eboot_bin_sha256=%s\n",src,t4-t3,h.c_str());
        logf("QUALIFIED_MATCH %s\n",h==PIN_EBOOT?"YES":"NO");
        if(h==PIN_EBOOT){ progress_stage("Installing",B_INST,B_END,2); int trc=g_title_mode? install_in_place() : assemble_title(); logf("INSTALL rc=%d\n",trc);
          if(trc==0){
            if(g_title_mode){
              progress_stage("Cleaning up",B_END-0.02,B_END,2); progress_detail("Removing build files");
              remove_builder_files();
              progress_detail("Setting file permissions");
              int wrc=finalize_title(); logf("REWRITE rc=%d\n",wrc);
              int vrc=wrc? wrc : verify_installed(); logf("FINAL_VERIFY rc=%d\n",vrc);
              progress_detail("");
              if(vrc==0) progress_finish(1,"Done! Start Daytona USA again to play.");
              else if(vrc==90) fail_screen("Could not reach the payload loader or FTP server",vrc); else fail_screen("Final check failed",vrc);
            } else progress_finish(1,"Done! Daytona USA is installed.");
          } else fail_screen("Install step failed",trc); }
        else fail_screen("Build did not match the expected game",40);
      }
    }
  }
  logf("PIPELINE compile=%.2f link=%.2f convert=%.2f sign=%.2f total=%.2f\n",t1-t0,t2-t1,t3-t2,t4-t3,now()-t0);
  struct ps5_heap_stats h{}; ps5_heap_stats(&h);
  logf("DONE failures=%d threads=%d total_seconds=%.2f heap_peak_mb=%zu fallbacks=%zu\n",fails.load(),threads,t1-t0,h.peak_bytes>>20,(size_t)h.libc_fallbacks);
  if(fails) fail_screen("Compile failed",20); else if(lrc!=0) fail_screen("Link failed",21); else if(crc!=0) fail_screen("Packaging failed",22); 
  if(log_fd>=0){fsync(log_fd);}
  progress_wait_x(600);  // until X (or 10 minutes, if no controller answers)
  sceSystemServiceLoadExec("exit",nullptr);
  for(;;)sceKernelUsleep(100000);
}
