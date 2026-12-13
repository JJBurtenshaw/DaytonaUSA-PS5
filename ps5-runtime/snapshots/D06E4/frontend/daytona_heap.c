/* Derived in design from OpenNOW-PS5 src/platform/app_heap.c,
 * commit b98068112d6697f1ed8c32939171102dc0f7c785.
 * Original copyright (C) 2026 BlackBearReloaded.
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Daytona changes: explicit activation, qualified mapping, strict OOM,
 * deterministic owned realloc(p,0), aligned_alloc, allocation telemetry.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>
#include <errno.h>
#include <sys/types.h>
#include <stdlib.h>
void *__real_malloc(size_t);
void *__real_calloc(size_t,size_t);
void *__real_realloc(void*,size_t);
void __real_free(void*);
int __real_posix_memalign(void**,size_t,size_t);
size_t __real_malloc_usable_size(const void*);
int sceKernelAllocateMainDirectMemory(size_t,size_t,int,off_t*);
int sceKernelMapDirectMemory(void**,size_t,int,int,off_t,size_t);
int sceKernelReleaseDirectMemory(off_t,size_t);
void *sceLibcMspaceCreate(const char*,void*,size_t,unsigned);
void *sceLibcMspaceMalloc(void*,size_t);
void *sceLibcMspaceCalloc(void*,size_t,size_t);
void *sceLibcMspaceRealloc(void*,void*,size_t);
void sceLibcMspaceFree(void*,void*);
int sceLibcMspacePosixMemalign(void*,void**,size_t,size_t);
size_t sceLibcMspaceMallocUsableSize(const void*);
#define CAP ((size_t)512*1024*1024)
#define ALIGN ((size_t)0x20000)
static atomic_int state;
static void *base,*space;
static atomic_size_t live,peak,blocks,failures;
static int ready(void){return atomic_load_explicit(&state,memory_order_acquire)==2;}
int daytona_heap_start(void){
 int expected=0; if(!atomic_compare_exchange_strong(&state,&expected,1))return expected==2;
 off_t phys=0; void *p=NULL;
 if(sceKernelAllocateMainDirectMemory(CAP,ALIGN,12,&phys)!=0){atomic_store(&state,-1);return 0;}
 if(sceKernelMapDirectMemory(&p,CAP,0x33,0,phys,ALIGN)!=0||!p){sceKernelReleaseDirectMemory(phys,CAP);atomic_store(&state,-1);return 0;}
 space=sceLibcMspaceCreate("DaytonaHeap",p,CAP,0);
 /* Process-lifetime mapping even if create fails; do not retry or unmap late. */
 if(!space){atomic_store(&state,-1);return 0;}
 base=p; atomic_store_explicit(&state,2,memory_order_release);return 1;
}
int daytona_heap_owns(const void *p){if(!p||!ready())return 0;uintptr_t a=(uintptr_t)p,b=(uintptr_t)base;return a>=b&&a-b<CAP;}
size_t daytona_heap_live(void){return atomic_load(&live);}
size_t daytona_heap_peak(void){return atomic_load(&peak);}
size_t daytona_heap_blocks(void){return atomic_load(&blocks);}
size_t daytona_heap_failures(void){return atomic_load(&failures);}
static void resize_stats(size_t before,size_t after){
 size_t n=after>=before?atomic_fetch_add(&live,after-before)+after-before:atomic_fetch_sub(&live,before-after)-(before-after);
 size_t p=atomic_load(&peak);while(n>p&&!atomic_compare_exchange_weak(&peak,&p,n)){}
}
static void *oom(void){atomic_fetch_add(&failures,1);errno=ENOMEM;return NULL;}
static void *record(void *p){if(!p)return oom();resize_stats(0,sceLibcMspaceMallocUsableSize(p));atomic_fetch_add(&blocks,1);return p;}
void *__wrap_malloc(size_t n){if(!ready())return __real_malloc(n);if(n>CAP)return oom();return record(sceLibcMspaceMalloc(space,n?n:1));}
void *__wrap_calloc(size_t n,size_t s){if(!ready())return __real_calloc(n,s);if(s&&n>SIZE_MAX/s)return oom();if(n*s>CAP)return oom();return record(sceLibcMspaceCalloc(space,n&&s?n:1,n&&s?s:1));}
void __wrap_free(void *p){if(!p)return;if(daytona_heap_owns(p)){size_t n=sceLibcMspaceMallocUsableSize(p);resize_stats(n,0);atomic_fetch_sub(&blocks,1);sceLibcMspaceFree(space,p);}else __real_free(p);}
void *__wrap_realloc(void *p,size_t n){
 if(!p)return __wrap_malloc(n);
 if(!daytona_heap_owns(p))return __real_realloc(p,n);
 if(!n){__wrap_free(p);return NULL;}
 if(n>CAP)return oom();
 size_t before=sceLibcMspaceMallocUsableSize(p);void *q=sceLibcMspaceRealloc(space,p,n);
 if(!q)return oom();
 resize_stats(before,sceLibcMspaceMallocUsableSize(q));return q;
}
int __wrap_posix_memalign(void **out,size_t a,size_t n){
 if(!out||a<sizeof(void*)||(a&(a-1)))return EINVAL;
 if(!ready())return __real_posix_memalign(out,a,n);
 if(n>CAP){atomic_fetch_add(&failures,1);return ENOMEM;}
 void *p=NULL;int rc=sceLibcMspacePosixMemalign(space,&p,a,n?n:1);
 if(rc||!p){atomic_fetch_add(&failures,1);return rc?rc:ENOMEM;}
 *out=record(p);return 0;
}
void *__wrap_aligned_alloc(size_t a,size_t n){if(!a||(a&(a-1))||n%a){errno=EINVAL;return NULL;}if(a<sizeof(void*))a=sizeof(void*);void *p=NULL;int rc=__wrap_posix_memalign(&p,a,n);if(rc){errno=rc;return NULL;}return p;}
size_t __wrap_malloc_usable_size(const void *p){if(!p)return 0;return daytona_heap_owns(p)?sceLibcMspaceMallocUsableSize(p):__real_malloc_usable_size(p);}
