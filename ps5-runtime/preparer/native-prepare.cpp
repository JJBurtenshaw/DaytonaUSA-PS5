// DaytonaUSA-PS5 native ZIP preparation. GPL-3.0-or-later.
//
// Finds each required ROM by content (size, CRC32, then SHA-256), not by file name,
// across any number of ZIP archives and loose files, then rebuilds the reference
// daytona93.zip from them. A ROM can be in any input, under any name, in any folder
// of a ZIP, stored or deflated.
//
// When ROMs are missing it writes a report (see --report) naming each missing ROM,
// and, where a file with that ROM's name was found with other contents, its CRC.
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include <span>
#include <fcntl.h>
#include <unistd.h>
#include <zlib.h>
#include "hash.hpp"
#include "rom-manifest.hpp"
using Bytes=std::vector<uint8_t>;
static void require(bool b,const char* m){if(!b)throw std::runtime_error(m);}
static uint16_t u16(const Bytes& b,size_t o){require(o<=b.size()&&b.size()-o>=2,"truncated ZIP field");return uint16_t(b[o])|(uint16_t(b[o+1])<<8);}
static uint32_t u32(const Bytes& b,size_t o){return uint32_t(u16(b,o))|(uint32_t(u16(b,o+2))<<16);}
static std::string hexhash(const Bytes& b){auto d=ps5::crypto::sha256(std::span<const uint8_t>(b));static constexpr char hx[]="0123456789abcdef";std::string s;for(auto x:d){s+=hx[x>>4];s+=hx[x&15];}return s;}
static std::string lower(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
static std::string base_name(const std::string& p){auto s=p.find_last_of("/\\");return lower(s==std::string::npos?p:p.substr(s+1));}
static Bytes unhex(const char* s){Bytes b;auto n=[](char c)->unsigned{require((c>='0'&&c<='9')||(c>='a'&&c<='f'),"bad hex contract");return c<='9'?c-'0':c-'a'+10;};size_t len=std::strlen(s);require(len%2==0,"bad hex length");for(size_t i=0;i<len;i+=2)b.push_back(uint8_t(n(s[i])*16+n(s[i+1])));return b;}
static uint32_t crc_of(const Bytes& b){return uint32_t(crc32(0,b.data(),static_cast<uInt>(b.size())));}

// What the scan learned about one required ROM.
struct Slot{
 Bytes data; bool seen=false;
 std::string from;            // where the verified copy came from
 std::string near_from;       // a same-named file with other contents
 uint32_t near_crc=0; uint64_t near_size=0; bool near=false;
 bool bad_sha=false;          // right size and CRC, but not the expected bytes
};
struct Scan{std::vector<Slot> slots=std::vector<Slot>(kMemberCount);std::vector<std::string> notes;};

static bool wanted(uint64_t size,uint32_t crc,const Scan& s){
 for(size_t j=0;j<kMemberCount;++j)if(!s.slots[j].seen&&kMembers[j].size==size&&kMembers[j].crc==crc)return true;
 return false;}
// Remember a file named like a required ROM whose contents differ, to report it if that ROM stays missing.
static void note_near(Scan& s,const std::string& name,const std::string& where,uint64_t size,uint32_t crc){
 const std::string key=base_name(name);
 for(size_t j=0;j<kMemberCount;++j){auto& sl=s.slots[j];
  if(!sl.seen&&!sl.near&&key==lower(kMembers[j].name)&&(size!=kMembers[j].size||crc!=kMembers[j].crc)){sl.near=true;sl.near_crc=crc;sl.near_size=size;sl.near_from=where;}}
}
// Offer one candidate file. data is only read when its size and CRC match a ROM still needed.
template<class Load> static void offer(Scan& s,const std::string& name,const std::string& where,uint64_t size,uint32_t crc,Load load){
 if(wanted(size,crc,s)){
  Bytes raw=load();
  require(raw.size()==size&&crc_of(raw)==crc,"CRC check failed while reading");
  const std::string sha=hexhash(raw);
  for(size_t j=0;j<kMemberCount;++j){auto& sl=s.slots[j];const auto& m=kMembers[j];
   if(sl.seen||m.size!=size||m.crc!=crc)continue;
   if(sha==m.sha){sl.data=raw;sl.seen=true;sl.from=where;sl.bad_sha=false;}else sl.bad_sha=true;}
  return;}
 note_near(s,name,where,size,crc);
}

struct Reader{
 std::ifstream f;uint64_t size;
 explicit Reader(const char* p):f(p,std::ios::binary){require(bool(f),"cannot open file");f.seekg(0,std::ios::end);auto end=f.tellg();require(end>=0,"cannot size file");size=uint64_t(end);}
 Bytes read(uint64_t o,size_t n){require(o<=size&&n<=size-o,"ZIP range out of bounds");Bytes b(n);f.seekg(std::streamoff(o));require(bool(f),"seek failed");if(n){f.read(reinterpret_cast<char*>(b.data()),std::streamsize(n));require(bool(f),"read failed");}return b;}
};
static voidpf alloc_z(voidpf,uInt n,uInt s){return std::calloc(n,s);}
static void free_z(voidpf,voidpf p){std::free(p);}
static Bytes decode(const Bytes& in,uint16_t method,size_t n){
 if(method==0){require(in.size()==n,"stored size mismatch");return in;}
 require(method==8,"unsupported compression");Bytes out(n+1);z_stream z{};z.zalloc=alloc_z;z.zfree=free_z;z.next_in=const_cast<Bytef*>(in.data());z.avail_in=static_cast<uInt>(in.size());z.next_out=out.data();z.avail_out=static_cast<uInt>(out.size());require(inflateInit2(&z,-MAX_WBITS)==Z_OK,"inflate initialization failed");int rc=inflate(&z,Z_FINISH);bool ok=rc==Z_STREAM_END&&z.total_out==n&&z.total_in==in.size();int er=inflateEnd(&z);require(ok&&er==Z_OK,"invalid deflate stream or length");out.resize(n);return out;
}
static bool is_zip(Reader& r){if(r.size<22)return false;auto m=r.read(0,4);return u32(m,0)==0x04034b50||u32(m,0)==0x06054b50;}
static void scan_zip(Reader& r,const std::string& path,Scan& s){
 require(r.size<=512ull*1024*1024,"ZIP over 512 MB");
 auto tail=r.read(r.size-std::min<uint64_t>(r.size,65557),size_t(std::min<uint64_t>(r.size,65557)));size_t e=tail.size()-22;bool ok=false;for(;;){if(u32(tail,e)==0x06054b50&&size_t(u16(tail,e+20))==tail.size()-e-22){ok=true;break;}if(e==0)break;--e;}require(ok,"missing ZIP end record");require(!u16(tail,e+4)&&!u16(tail,e+6)&&u16(tail,e+8)==u16(tail,e+10),"multi-disk ZIP unsupported");size_t count=u16(tail,e+10);uint64_t cdsize=u32(tail,e+12),cdoff=u32(tail,e+16),eoff=r.size-tail.size()+e;require(count<=4096&&cdsize<=32*1024*1024&&cdoff+cdsize==eoff,"unsupported ZIP directory layout");auto cd=r.read(cdoff,size_t(cdsize));size_t pos=0;
 for(size_t i=0;i<count;++i){require(pos<=cd.size()&&cd.size()-pos>=46&&u32(cd,pos)==0x02014b50,"invalid central record");auto flags=u16(cd,pos+8),method=u16(cd,pos+10);uint32_t crc=u32(cd,pos+16),comp=u32(cd,pos+20),unc=u32(cd,pos+24),off=u32(cd,pos+42);size_t nl=u16(cd,pos+28),xl=u16(cd,pos+30),cl=u16(cd,pos+32);require(nl&&nl+xl+cl<=cd.size()-pos-46,"invalid central lengths");std::string name(reinterpret_cast<char*>(cd.data()+pos+46),nl);unsigned mode=(u32(cd,pos+38)>>16)&0170000;pos+=46+nl+xl+cl;
  // Folders, encrypted entries and links can't be ROMs: skip them rather than reject the archive.
  if(name.back()=='/'||(flags&1)||(flags&64)||!(mode==0||mode==0100000))continue;
  const std::string where=path+": "+name;
  try{
   offer(s,name,where,unc,crc,[&]{
    require(method==0||method==8,"unsupported compression");require((flags&~0x080eu)==0,"unsupported ZIP flags");require(comp<=16*1024*1024&&uint64_t(off)+30<=cdoff,"entry out of bounds");auto local=r.read(off,30);require(u32(local,0)==0x04034b50&&u16(local,8)==method,"local header mismatch");if(!(flags&8))require(u32(local,14)==crc&&u32(local,18)==comp&&u32(local,22)==unc,"local size/CRC mismatch");size_t lnl=u16(local,26),lxl=u16(local,28);uint64_t dataoff=uint64_t(off)+30+lnl+lxl;require(lnl==nl&&dataoff+comp<=cdoff,"local entry bounds");return decode(r.read(dataoff,comp),method,unc);});
  }catch(const std::exception& x){s.notes.push_back("SKIP "+where+": "+x.what());}
 }
 require(pos==cd.size(),"unexpected central directory bytes");
}
static void scan_input(const char* path,Scan& s){
 try{
  Reader r(path);
  if(is_zip(r)){scan_zip(r,path,s);return;}
  // A loose ROM file: CRC it only when its size is one we need.
  bool sized=false;for(size_t j=0;j<kMemberCount;++j)if(!s.slots[j].seen&&kMembers[j].size==r.size)sized=true;
  if(!sized){note_near(s,path,path,r.size,0);return;}  // no ROM has this size; its CRC never matters
  Bytes raw=r.read(0,size_t(r.size));const uint32_t c=crc_of(raw);
  offer(s,path,path,r.size,c,[&]{return raw;});
 }catch(const std::exception& x){s.notes.push_back(std::string("SKIP ")+path+": "+x.what());}
}
static void append(Bytes& a,const Bytes& b){a.insert(a.end(),b.begin(),b.end());}
static std::string hex8(uint32_t v){char b[16];std::snprintf(b,sizeof b,"%08x",v);return b;}

// One line per required ROM:
//   OK <name> <crc> <source>
//   MISSING <name> <crc>
//   WRONG <name> <crc> <found-crc> <source>      same name, other contents
//   BAD <name> <crc>                             right CRC but not the expected bytes
static std::string report(const Scan& s,size_t& missing){
 std::string out;missing=0;
 for(size_t j=0;j<kMemberCount;++j){const auto& m=kMembers[j];const auto& sl=s.slots[j];
  if(sl.seen){out+="OK "+std::string(m.name)+" "+hex8(m.crc)+" "+sl.from+"\n";continue;}
  ++missing;
  if(sl.bad_sha)out+="BAD "+std::string(m.name)+" "+hex8(m.crc)+"\n";
  else if(sl.near)out+="WRONG "+std::string(m.name)+" "+hex8(m.crc)+" "+(sl.near_size==m.size?hex8(sl.near_crc):"size-"+std::to_string(sl.near_size))+" "+sl.near_from+"\n";
  else out+="MISSING "+std::string(m.name)+" "+hex8(m.crc)+"\n";}
 for(auto& n:s.notes)out+=n+"\n";
 return out;
}
static void write_text(const std::string& path,const std::string& text){
 if(path.empty())return;
 FILE* f=std::fopen(path.c_str(),"w");if(!f)return;std::fwrite(text.data(),1,text.size(),f);std::fclose(f);}

// Output must be a newly created path in a private workspace. No overwrite;
// an interrupted write can leave a partial file which must be rejected on retry.
// Exit codes: 0 prepared, 2 required ROMs missing or wrong (see the report), 1 any other failure.
int d08_prepare_main(int argc,char** argv){std::string rep;try{
 int a=1;if(a+1<argc&&std::strcmp(argv[a],"--report")==0){rep=argv[a+1];a+=2;}
 require(argc-a>=1&&argc-a<=257,"usage: prepare [--report report.txt] output/daytona93.zip [input ...]");std::string out=argv[a++];auto slash=out.find_last_of('/');require(out.substr(slash==std::string::npos?0:slash+1)=="daytona93.zip","output basename must be daytona93.zip");
 Scan s;for(int i=a;i<argc;++i)scan_input(argv[i],s);
 size_t missing=0;const std::string text=report(s,missing);write_text(rep,text);std::fputs(text.c_str(),stdout);
 if(missing){std::fprintf(stderr,"REJECT: %zu of %zu required ROMs missing or wrong\n",missing,kMemberCount);return 2;}
 Bytes bytes;bytes.reserve(kArchiveSize);for(size_t j=0;j<kMemberCount;++j){append(bytes,unhex(kMembers[j].header));append(bytes,s.slots[j].data);}append(bytes,unhex(kCentral));require(bytes.size()==kArchiveSize&&hexhash(bytes)==kArchiveSHA,"prepared ZIP differs from reference");
 int fd=open(out.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);require(fd>=0,"cannot create new output (existing output preserved)");bool good=true;size_t at=0;while(at<bytes.size()){auto n=write(fd,bytes.data()+at,std::min<size_t>(bytes.size()-at,1u<<20));if(n<0&&errno==EINTR)continue;if(n<=0){good=false;break;}at+=size_t(n);}if(good&&fsync(fd)!=0)good=false;if(close(fd)!=0)good=false;if(!good){unlink(out.c_str());throw std::runtime_error("output write failed");}std::printf("PASS %zu verified members; %zu bytes\n",kMemberCount,bytes.size());return 0;
 }catch(const std::exception& e){std::fprintf(stderr,"REJECT: %s\n",e.what());return 1;}catch(...){std::fprintf(stderr,"REJECT: unexpected exception\n");return 1;}}
#ifndef D08_PREP_LIBRARY
int main(int argc,char** argv){return d08_prepare_main(argc,argv);}
#endif
