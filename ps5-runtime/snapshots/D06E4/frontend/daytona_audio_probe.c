#include "daytona_audio_probe.h"
#include <stddef.h>
/* Linker interposition only: return original values and never touch PCM bytes.
 * No heap, locks, TLS, logging or I/O in the audio thread. x86-64 atomic counters.
 * Queue identity captured from NativeStream's explicit SDL_QueueAudio call.
 */
typedef struct SDL_DataQueue SDL_DataQueue;
extern int __real_SDL_WriteToDataQueue(SDL_DataQueue*,const void*,size_t);
extern size_t __real_SDL_ReadFromDataQueue(SDL_DataQueue*,void*,size_t);
extern int32_t __real_sceAudioOutOutput(int32_t,const void*);
static SDL_DataQueue *selected;
static unsigned marked;
static struct daytona_audio_probe_stats counters;
_Static_assert(__atomic_always_lock_free(8,0),"64-bit atomics required");
#define ADD(field,n) ((void)__atomic_fetch_add(&counters.field,(uint64_t)(n),__ATOMIC_RELAXED))
void daytona_probe_mark_write(int active){__atomic_store_n(&marked,(unsigned)(active!=0),__ATOMIC_RELEASE);}
int __wrap_SDL_WriteToDataQueue(SDL_DataQueue*q,const void*p,size_t n){
 int track=__atomic_load_n(&marked,__ATOMIC_ACQUIRE)!=0;
 if(track){
  SDL_DataQueue *expected=0;
  if(!__atomic_compare_exchange_n(&selected,&expected,q,0,__ATOMIC_RELEASE,__ATOMIC_RELAXED)&&expected!=q)ADD(anomalies,1);
  if(!q||!n||n%4)ADD(anomalies,1);
  ADD(writes,1);
 }
 return __real_SDL_WriteToDataQueue(q,p,n);
}
size_t __wrap_SDL_ReadFromDataQueue(SDL_DataQueue*q,void*p,size_t n){
 size_t got=__real_SDL_ReadFromDataQueue(q,p,n);
 if(q&&q==__atomic_load_n(&selected,__ATOMIC_ACQUIRE)){
  ADD(reads,1);
  if(!n||n%4||got%4||got>n)ADD(anomalies,1);
  else{ADD(real_frames,got/4);if(got<n){ADD(short_reads,1);ADD(missing_frames,(n-got)/4);}}
 }
 return got;
}
int32_t __wrap_sceAudioOutOutput(int32_t handle,const void*p){
 int32_t rc=__real_sceAudioOutOutput(handle,p);
 ADD(device_calls,1);if(rc<0)ADD(device_errors,1);return rc;
}
struct daytona_audio_probe_stats daytona_probe_snapshot(void){
 struct daytona_audio_probe_stats s;
#define GET(field) s.field=__atomic_load_n(&counters.field,__ATOMIC_RELAXED)
 GET(writes);GET(reads);GET(short_reads);GET(missing_frames);GET(real_frames);GET(device_calls);GET(device_errors);GET(anomalies);
#undef GET
 return s;
}
