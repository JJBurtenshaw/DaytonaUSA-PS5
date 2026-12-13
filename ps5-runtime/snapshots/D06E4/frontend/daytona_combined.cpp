#include "daytona_combined.hpp"
#include "daytona_fp.hpp"
#include <pthread.h>
#include <thread>
#include <stdexcept>
#include <cstring>
#include <cstdlib>
namespace combined { namespace {
bool ieee(){auto s=fp_probe::read_state();return (s.mxcsr&0xffc0)==0x1f80 && (s.x87&0x0f3f)==0x033f;}
bool typed(){int n=0;try{raise(n);}catch(const std::runtime_error& e){return n==1 && std::strcmp(e.what(),"daytona-eh")==0 && ieee();}catch(...){return false;}}
bool unwind(){int n=0;try{Guard outer{n,2};raise(n);}catch(const std::exception&){return n==12 && ieee();}catch(...){return false;}}
bool rethrow(){int n=0;try{try{raise(n);}catch(const std::runtime_error&){if(n!=1)return false;Guard outer{n,3};throw;}}catch(const std::runtime_error& e){return n==13 && std::strcmp(e.what(),"daytona-eh")==0 && ieee();}catch(...){return false;}}
bool repeated(){for(int i=0;i<128;++i)if(!typed()||!unwind()||!rethrow())return false;return true;}
bool fp_main(){for(unsigned i=0;i<5;++i)if(!fp_probe::tests[i].run())return false;return true;}
struct State {pthread_key_t key{}; int id=0, order=0, calls=0,key_calls=0; bool ok=false;};
static thread_local volatile int sentinel=17;
struct TLSGuard {State* s; int digit; ~TLSGuard(){s->ok=s->ok && sentinel==s->id && ieee();s->order=s->order*10+digit;++s->calls;}};
void key_end(void* p){auto& s=*static_cast<State*>(p);s.ok=s.ok&&s.order==21&&s.calls==2;++s.key_calls;}
void worker_body(State& s){
 fp_probe::normalize(); if(sentinel!=17 || !ieee() || pthread_setspecific(s.key,&s)!=0)return; sentinel=s.id;
 static thread_local TLSGuard a{&s,1}; static thread_local TLSGuard b{&s,2};
 s.ok=a.s==&s && b.s==&s && typed() && unwind() && rethrow() && fp_main() && ieee();
 // Must return normally through the qualified wrapper. No main-thread TLS registration.
}
void* entry(void* p){worker_body(*static_cast<State*>(p));return p;}
bool valid(const State& s){return s.ok&&s.order==21&&s.calls==2&&s.key_calls==1;}
bool pthread_case(){pthread_key_t k{};if(pthread_key_create(&k,key_end))return false;bool ok=true;for(int i=0;i<16&&ok;++i){State s{k,100+i};pthread_t t{};if(pthread_create(&t,nullptr,entry,&s)){ok=false;break;}void* result=nullptr;if(pthread_join(t,&result))std::abort();ok=result==&s&&valid(s)&&ieee();}return pthread_key_delete(k)==0&&ok;}
bool cpp_thread_case(){pthread_key_t k{};if(pthread_key_create(&k,key_end))return false;bool ok=true;for(int i=0;i<16&&ok;++i){State s{k,200+i};std::thread t;try{t=std::thread([&]{worker_body(s);});}catch(...){ok=false;break;}try{t.join();}catch(...){std::abort();}ok=valid(s)&&ieee();}return pthread_key_delete(k)==0&&ok;}
bool fp_worker(){return fp_probe::tests[5].run()&&ieee();}
}
const Test tests[8]={{"TYPED CROSS TU CATCH",typed},{"RAII UNWIND ORDER",unwind},{"NESTED RETHROW",rethrow},{"REPEATED EXCEPTIONS",repeated},{"PTHREAD EH TLS FP",pthread_case},{"STD THREAD EH TLS FP",cpp_thread_case},{"MAIN IEEE FP",fp_main},{"WORKER IEEE FP",fp_worker}};
}
