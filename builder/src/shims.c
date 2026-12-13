#include <stddef.h>
#include <string.h>
#include <errno.h>
struct passwd;
char* strsignal(int s){(void)s;return (char*)"signal";}
void* sbrk(long inc){(void)inc;errno=ENOMEM;return (void*)-1;}
int posix_madvise(void* a,size_t l,int adv){(void)a;(void)l;(void)adv;return 0;}
int getpwnam_r(const char* n,struct passwd* p,char* b,size_t l,struct passwd** r){(void)n;(void)p;(void)b;(void)l;*r=NULL;return ENOENT;}

/* The PS5 system qsort corrupts elements wider than 8 bytes (seen as pointers
 * with a mangled upper half in LLVM's BranchFolder). Use a stable merge sort,
 * like glibc's, so results also match a Linux host for tied keys. */
#include <stdlib.h>
static void msort_rec(char* b, char* t, size_t n, size_t s, int (*cmp)(const void*, const void*)) {
  if (n < 2) return;
  size_t n1 = n / 2, n2 = n - n1;
  char* b1 = b; char* b2 = b + n1 * s;
  msort_rec(b1, t, n1, s, cmp);
  msort_rec(b2, t, n2, s, cmp);
  char* tmp = t;
  while (n1 > 0 && n2 > 0) {
    if (cmp(b1, b2) <= 0) { memcpy(tmp, b1, s); b1 += s; --n1; }
    else { memcpy(tmp, b2, s); b2 += s; --n2; }
    tmp += s;
  }
  if (n1 > 0) memcpy(tmp, b1, n1 * s);
  memcpy(b, t, (n - n2) * s);
}
void qsort(void* base, size_t n, size_t s, int (*cmp)(const void*, const void*)) {
  if (n < 2 || s == 0) return;
  char* t = (char*)malloc(n * s);
  if (!t) { /* insertion sort fallback */
    char* a = (char*)base; char* k = (char*)malloc(s); if (!k) return;
    for (size_t i = 1; i < n; i++) { size_t j = i; memcpy(k, a + i * s, s);
      while (j > 0 && cmp(a + (j - 1) * s, k) > 0) { memcpy(a + j * s, a + (j - 1) * s, s); j--; }
      memcpy(a + j * s, k, s); }
    free(k); return;
  }
  msort_rec((char*)base, t, n, s, cmp);
  free(t);
}

/* LLVM 21's crash-report path asks for the loaded modules; the app has none to list. */
struct dl_phdr_info;
int dl_iterate_phdr(int (*cb)(struct dl_phdr_info*, unsigned long, void*), void* data){ (void)cb; (void)data; return 0; }
