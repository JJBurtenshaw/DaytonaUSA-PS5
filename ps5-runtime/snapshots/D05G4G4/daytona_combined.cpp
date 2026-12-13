#include "daytona_combined.hpp"
#include "daytona_fp.hpp"
#include <pthread.h>
#include <thread>
#include <stdexcept>
#include <cstring>
#include <cstdlib>
#include <cstdio>
namespace { FILE* diagnostic_report=nullptr; }
extern "C" void combined_diagnostic_report(FILE* f){diagnostic_report=f;}
namespace combined { namespace {
bool ieee(){auto s=fp_probe::read_state();return (s.mxcsr&0xffc0)==0x1f80 && (s.x87&0x0f3f)==0x033f;}
bool typed(){int n=0;try{raise(n);}catch(const std::runtime_error& e){return n==1 && std::strcmp(e.what(),"daytona-eh")==0 && ieee();}catch(...){return false;}}
bool unwind(){int n=0;try{Guard outer{n,2};raise(n);}catch(const std::exception&){return n==12 && ieee();}catch(...){return false;}}
bool rethrow(){int n=0;try{try{raise(n);}catch(const std::runtime_error&){if(n!=1)return false;Guard outer{n,3};throw;}}catch(const std::runtime_error& e){return n==13 && std::strcmp(e.what(),"daytona-eh")==0 && ieee();}catch(...){return false;}}
bool repeated(){for(int i=0;i<128;++i)if(!typed()||!unwind()||!rethrow())return false;return true;}
bool fp_main(){for(unsigned i=0;i<5;++i)if(!fp_probe::tests[i].run())return false;return true;}
struct State {pthread_key_t key{}; int id=0, order=0, calls=0,key_calls=0; bool ok=false; int initial_sentinel=-1, initial_ieee=-1, key_rc=-999, tls_a=-1, tls_b=-1, eh_typed=-1, eh_unwind=-1, eh_rethrow=-1, fp=-1, final_ieee=-1, body_ok=-1, key_order=-1, key_seen_calls=-1, dtor_sentinel[2]={-1,-1}, dtor_ieee[2]={-1,-1};};
static thread_local volatile int sentinel=17;
struct TLSGuard {State* s; int digit; ~TLSGuard(){s->dtor_sentinel[digit-1]=sentinel; s->dtor_ieee[digit-1]=ieee(); s->ok=s->ok && sentinel==s->id && ieee();s->order=s->order*10+digit;++s->calls;}};
void key_end(void* p){auto& s=*static_cast<State*>(p);s.key_order=s.order; s.key_seen_calls=s.calls; s.ok=s.ok&&s.order==21&&s.calls==2;++s.key_calls;}
void worker_body(State& s){
 fp_probe::normalize(); s.initial_sentinel=sentinel; s.initial_ieee=ieee(); if(sentinel!=17 || !s.initial_ieee)return; s.key_rc=pthread_setspecific(s.key,&s); if(s.key_rc!=0)return; sentinel=s.id;
 static thread_local TLSGuard a{&s,1}; static thread_local TLSGuard b{&s,2};
 s.ok=(s.tls_a=(a.s==&s)) && (s.tls_b=(b.s==&s)) && (s.eh_typed=typed()) && (s.eh_unwind=unwind()) && (s.eh_rethrow=rethrow()) && (s.fp=fp_main()) && (s.final_ieee=ieee()); s.body_ok=s.ok;
 // Must return normally through the qualified wrapper. No main-thread TLS registration.
}
void* entry(void* p){worker_body(*static_cast<State*>(p));return p;}
bool valid(const State& s){return s.ok&&s.order==21&&s.calls==2&&s.key_calls==1;}
void diagnostic_state(const char* mode,int i,const State& s,int create,int join,int result){
 if(!diagnostic_report)return;
 std::fprintf(diagnostic_report,"THREAD DETAIL mode=%s iteration=%d create=%d join=%d result_match=%d sentinel=%d initial_ieee=%d key_set=%d tls_a=%d tls_b=%d typed=%d unwind=%d rethrow=%d fp=%d final_ieee=%d body_ok=%d order=%d calls=%d key_calls=%d key_order=%d key_seen_calls=%d dtor1_sentinel=%d dtor2_sentinel=%d dtor1_ieee=%d dtor2_ieee=%d final_ok=%d parent_ieee=%d\n",mode,i,create,join,result,s.initial_sentinel,s.initial_ieee,s.key_rc,s.tls_a,s.tls_b,s.eh_typed,s.eh_unwind,s.eh_rethrow,s.fp,s.final_ieee,s.body_ok,s.order,s.calls,s.key_calls,s.key_order,s.key_seen_calls,s.dtor_sentinel[0],s.dtor_sentinel[1],s.dtor_ieee[0],s.dtor_ieee[1],int(s.ok),int(ieee()));
 std::fflush(diagnostic_report);
}
void diagnostic_rc(const char* mode,const char* op,int rc){if(diagnostic_report){std::fprintf(diagnostic_report,"THREAD API mode=%s op=%s rc=%d\n",mode,op,rc);std::fflush(diagnostic_report);}}
bool pthread_case(){pthread_key_t k{};int kr=pthread_key_create(&k,key_end);diagnostic_rc("pthread","key_create",kr);if(kr)return false;bool ok=true;for(int i=0;i<16&&ok;++i){State s{k,100+i};pthread_t t{};int cr=pthread_create(&t,nullptr,entry,&s);if(cr){diagnostic_rc("pthread","create",cr);ok=false;break;}void* result=nullptr;int jr=pthread_join(t,&result);if(jr){diagnostic_rc("pthread","join",jr);std::abort();}diagnostic_state("pthread",i,s,cr,jr,result==&s);ok=result==&s&&valid(s)&&ieee();}int kd=pthread_key_delete(k);diagnostic_rc("pthread","key_delete",kd);return kd==0&&ok;}
bool cpp_thread_case(){pthread_key_t k{};int kr=pthread_key_create(&k,key_end);diagnostic_rc("std","key_create",kr);if(kr)return false;bool ok=true;for(int i=0;i<16&&ok;++i){State s{k,200+i};std::thread t;try{t=std::thread([&]{worker_body(s);});}catch(...){diagnostic_rc("std","create_exception",1);ok=false;break;}try{t.join();}catch(...){diagnostic_rc("std","join_exception",1);std::abort();}diagnostic_state("std",i,s,0,0,-1);ok=valid(s)&&ieee();}int kd=pthread_key_delete(k);diagnostic_rc("std","key_delete",kd);return kd==0&&ok;}
bool fp_worker(){return fp_probe::tests[5].run()&&ieee();}
}
const Test tests[8]={{"TYPED CROSS TU CATCH",typed},{"RAII UNWIND ORDER",unwind},{"NESTED RETHROW",rethrow},{"REPEATED EXCEPTIONS",repeated},{"PTHREAD EH TLS FP",pthread_case},{"STD THREAD EH TLS FP",cpp_thread_case},{"MAIN IEEE FP",fp_main},{"WORKER IEEE FP",fp_worker}};
}
