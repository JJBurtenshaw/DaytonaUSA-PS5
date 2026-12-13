/* Diagnostic allocator: never reuses memory, so heap corruption from reuse is impossible. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <sys/types.h>
#include <stdatomic.h>
#include <stdbool.h>
void *ps5_heap_memalign(size_t alignment, size_t bytes);
bool ps5_heap_owns(const void *p);
void *__real_malloc(size_t); void __real_free(void*); void *__real_realloc(void*,size_t);
size_t __real_malloc_usable_size(void*);
#define SLAB ((size_t)512<<20)
static atomic_flag lk=ATOMIC_FLAG_INIT;
static char *cur,*end; size_t bump_total;
static void L(void){while(atomic_flag_test_and_set_explicit(&lk,memory_order_acquire));}
static void U(void){atomic_flag_clear_explicit(&lk,memory_order_release);}
static void *bump(size_t align,size_t n){
  if(align<32)align=32;
  if(n>((size_t)1<<40))return NULL;
  L();
  for(;;){
    if(cur){
      uintptr_t p=((uintptr_t)cur+16+align-1)&~(uintptr_t)(align-1);
      if(p+n<=(uintptr_t)end){((size_t*)p)[-1]=n;((size_t*)p)[-2]=0xB0B0B0B0B0B0B0B0ull;cur=(char*)((p+n+15)&~(uintptr_t)15);bump_total+=n;U();return (void*)p;}
    }
    size_t s=SLAB; if(n+align+32>s)s=(n+align+32+((1u<<21)-1))&~(size_t)((1u<<21)-1);
    char *b=ps5_heap_memalign(1u<<21,s);
    if(!b){U();return NULL;}
    cur=b;end=b+s;
  }
}
static size_t bsize(void*p){return ((size_t*)p)[-1];}
void *__wrap_malloc(size_t n){void*p=bump(16,n?n:1);if(!p)errno=ENOMEM;return p;}
void *__wrap_calloc(size_t a,size_t b){size_t n;if(__builtin_mul_overflow(a,b,&n))return NULL;void*p=__wrap_malloc(n);if(p)memset(p,0,n);return p;}
void __wrap_free(void*p){if(!p)return;if(ps5_heap_owns(p))return;__real_free(p);}
void *__wrap_realloc(void*p,size_t n){
  if(!p)return __wrap_malloc(n);
  if(!ps5_heap_owns(p))return __real_realloc(p,n);
  if(!n)return NULL;
  size_t o=bsize(p); if(n<=o){((size_t*)p)[-1]=n;return p;}
  void*q=__wrap_malloc(n); if(q)memcpy(q,p,o); return q;}
void *__wrap_reallocf(void*p,size_t n){void*q=__wrap_realloc(p,n);if(!q&&n)__wrap_free(p);return q;}
void *__wrap_reallocarray(void*p,size_t a,size_t b){size_t n;if(__builtin_mul_overflow(a,b,&n)){errno=ENOMEM;return NULL;}return __wrap_realloc(p,n);}
int __wrap_posix_memalign(void**r,size_t a,size_t n){void*p=bump(a,n?n:1);if(!p)return ENOMEM;*r=p;return 0;}
void *__wrap_aligned_alloc(size_t a,size_t n){return bump(a,n?n:1);}
void *__wrap_memalign(size_t a,size_t n){return bump(a,n?n:1);}
size_t __wrap_malloc_usable_size(void*p){if(!p)return 0;if(ps5_heap_owns(p))return bsize(p);return __real_malloc_usable_size(p);}
ssize_t __wrap_getdelim(char**lp,size_t*cap,int d,FILE*f){
  if(!lp||!cap){errno=EINVAL;return -1;}
  if(!*lp||!*cap){*cap=128;*lp=__wrap_malloc(*cap);if(!*lp)return -1;}
  size_t n=0;int c;
  while((c=fgetc(f))!=EOF){
    if(n+2>*cap){size_t nc=*cap*2;char*q=__wrap_realloc(*lp,nc);if(!q)return -1;*lp=q;*cap=nc;}
    (*lp)[n++]=(char)c; if(c==d)break;}
  if(!n)return -1; (*lp)[n]=0; return (ssize_t)n;}
ssize_t __wrap_getline(char**lp,size_t*cap,FILE*f){return __wrap_getdelim(lp,cap,'\n',f);}
