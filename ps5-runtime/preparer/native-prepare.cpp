// DaytonaUSA-PS5 native ZIP preparation prototype. GPL-3.0-or-later.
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
static Bytes unhex(const char* s){Bytes b;auto n=[](char c)->unsigned{require((c>='0'&&c<='9')||(c>='a'&&c<='f'),"bad hex contract");return c<='9'?c-'0':c-'a'+10;};size_t len=std::strlen(s);require(len%2==0,"bad hex length");for(size_t i=0;i<len;i+=2)b.push_back(uint8_t(n(s[i])*16+n(s[i+1])));return b;}
static std::string safe_name(const std::string& full){require(!full.empty()&&full[0]!='/'&&full.find('\\')==std::string::npos&&full.find(':')==std::string::npos,"unsafe ZIP name");for(unsigned char c:full)require(c>=32&&c<127,"non-ASCII ZIP name");std::string s=full;if(s.back()=='/')s.pop_back();require(!s.empty(),"empty name");size_t begin=0;for(;;){size_t end=s.find('/',begin);auto part=s.substr(begin,end==std::string::npos?end:end-begin);require(!part.empty()&&part!="."&&part!="..","unsafe ZIP path");if(end==std::string::npos)return lower(part);begin=end+1;}}
struct Reader{
 std::ifstream f;uint64_t size;
 explicit Reader(const char* p):f(p,std::ios::binary){require(bool(f),"cannot open ZIP");f.seekg(0,std::ios::end);auto end=f.tellg();require(end>=22&&end<=512ll*1024*1024,"invalid or oversized ZIP");size=uint64_t(end);}
 Bytes read(uint64_t o,size_t n){require(o<=size&&n<=size-o,"ZIP range out of bounds");Bytes b(n);f.seekg(std::streamoff(o));require(bool(f),"ZIP seek failed");if(n){f.read(reinterpret_cast<char*>(b.data()),std::streamsize(n));require(bool(f),"ZIP read failed");}return b;}
};
static voidpf alloc_z(voidpf,uInt n,uInt s){return std::calloc(n,s);}
static void free_z(voidpf,voidpf p){std::free(p);}
static Bytes decode(const Bytes& in,uint16_t method,size_t n){
 if(method==0){require(in.size()==n,"stored size mismatch");return in;}
 require(method==8,"unsupported compression");Bytes out(n+1);z_stream z{};z.zalloc=alloc_z;z.zfree=free_z;z.next_in=const_cast<Bytef*>(in.data());z.avail_in=static_cast<uInt>(in.size());z.next_out=out.data();z.avail_out=static_cast<uInt>(out.size());require(inflateInit2(&z,-MAX_WBITS)==Z_OK,"inflate initialization failed");int rc=inflate(&z,Z_FINISH);bool ok=rc==Z_STREAM_END&&z.total_out==n&&z.total_in==in.size();int er=inflateEnd(&z);require(ok&&er==Z_OK,"invalid deflate stream or length");out.resize(n);return out;
}
static void scan(const char* path,std::vector<Bytes>& found,std::vector<bool>& seen){
 Reader r(path);auto tail=r.read(r.size-std::min<uint64_t>(r.size,65557),size_t(std::min<uint64_t>(r.size,65557)));size_t e=tail.size()-22;bool ok=false;for(;;){if(u32(tail,e)==0x06054b50&&size_t(u16(tail,e+20))==tail.size()-e-22){ok=true;break;}if(e==0)break;--e;}require(ok,"missing ZIP end record");require(!u16(tail,e+4)&&!u16(tail,e+6)&&u16(tail,e+8)==u16(tail,e+10),"multi-disk ZIP unsupported");size_t count=u16(tail,e+10);uint64_t cdsize=u32(tail,e+12),cdoff=u32(tail,e+16),eoff=r.size-tail.size()+e;require(count<=4096&&cdsize<=32*1024*1024&&cdoff+cdsize==eoff,"unsupported ZIP directory layout");auto cd=r.read(cdoff,size_t(cdsize));size_t pos=0;std::set<std::string> paths;
 for(size_t i=0;i<count;++i){require(pos<=cd.size()&&cd.size()-pos>=46&&u32(cd,pos)==0x02014b50,"invalid central record");auto flags=u16(cd,pos+8),method=u16(cd,pos+10);uint32_t crc=u32(cd,pos+16),comp=u32(cd,pos+20),unc=u32(cd,pos+24),off=u32(cd,pos+42);size_t nl=u16(cd,pos+28),xl=u16(cd,pos+30),cl=u16(cd,pos+32);require(u16(cd,pos+34)==0&&nl&&nl+xl+cl<=cd.size()-pos-46,"invalid central lengths");std::string name(reinterpret_cast<char*>(cd.data()+pos+46),nl);auto key=safe_name(name);require(paths.insert(lower(name)).second,"duplicate ZIP path");unsigned mode=(u32(cd,pos+38)>>16)&0170000;require(!(flags&1)&&!(flags&64)&&(mode==0||mode==0100000||mode==0040000),"encrypted or special ZIP entry");pos+=46+nl+xl+cl;if(name.back()=='/')continue;
  size_t j=0;for(;j<kMemberCount;++j)if(key==lower(kMembers[j].name))break;if(j==kMemberCount)continue;const auto& m=kMembers[j];if(unc!=m.size||crc!=m.crc)continue;
  require(method==0||method==8,"unsupported required compression");require((flags&~0x080eu)==0,"unsupported required ZIP flags");require(comp<=16*1024*1024&&uint64_t(off)+30<=cdoff,"required entry bounds");auto local=r.read(off,30);require(u32(local,0)==0x04034b50&&u16(local,6)==flags&&u16(local,8)==method,"local header mismatch");if(!(flags&8))require(u32(local,14)==crc&&u32(local,18)==comp&&u32(local,22)==unc,"local size/CRC mismatch");size_t lnl=u16(local,26),lxl=u16(local,28);uint64_t dataoff=uint64_t(off)+30+lnl+lxl;require(lnl==nl&&dataoff+comp<=cdoff,"local entry bounds");auto lname=r.read(uint64_t(off)+30,lnl);require(std::equal(lname.begin(),lname.end(),name.begin(),name.end()),"local filename mismatch");auto raw=decode(r.read(dataoff,comp),method,unc);require(crc32(0,raw.data(),static_cast<uInt>(raw.size()))==m.crc&&hexhash(raw)==m.sha,"required member digest mismatch");found[j]=std::move(raw);seen[j]=true;
 }
 require(pos==cd.size(),"unexpected central directory bytes");
}
static void append(Bytes& a,const Bytes& b){a.insert(a.end(),b.begin(),b.end());}
// Output must be a newly created path in a private workspace. No overwrite;
// an interrupted write can leave a partial file which must be rejected on retry.
int d08_prepare_main(int argc,char** argv){try{
 require(argc>=3&&argc<=10,"usage: prepare output/daytona93.zip input.zip [input.zip ...]");std::string out=argv[1];auto slash=out.find_last_of('/');require(out.substr(slash==std::string::npos?0:slash+1)=="daytona93.zip","output basename must be daytona93.zip");
 std::vector<Bytes> found(kMemberCount);std::vector<bool> seen(kMemberCount,false);for(int i=2;i<argc;++i)scan(argv[i],found,seen);Bytes bytes;bytes.reserve(kArchiveSize);for(size_t j=0;j<kMemberCount;++j){require(seen[j],"missing verified required ROM member");append(bytes,unhex(kMembers[j].header));append(bytes,found[j]);}append(bytes,unhex(kCentral));require(bytes.size()==kArchiveSize&&hexhash(bytes)==kArchiveSHA,"prepared ZIP differs from reference");
 int fd=open(out.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);require(fd>=0,"cannot create new output (existing output preserved)");bool good=true;size_t at=0;while(at<bytes.size()){auto n=write(fd,bytes.data()+at,std::min<size_t>(bytes.size()-at,1u<<20));if(n<0&&errno==EINTR)continue;if(n<=0){good=false;break;}at+=size_t(n);}if(good&&fsync(fd)!=0)good=false;if(close(fd)!=0)good=false;if(!good){unlink(out.c_str());throw std::runtime_error("output write failed");}std::printf("PASS %zu verified members; %zu bytes\n",kMemberCount,bytes.size());return 0;
 }catch(const std::exception& e){std::fprintf(stderr,"REJECT: %s\n",e.what());return 1;}catch(...){std::fprintf(stderr,"REJECT: unexpected exception\n");return 1;}}
#ifndef D08_PREP_LIBRARY
int main(int argc,char** argv){return d08_prepare_main(argc,argv);}
#endif
