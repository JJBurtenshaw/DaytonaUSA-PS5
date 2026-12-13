/* SPDX-License-Identifier: GPL-3.0-or-later
 * DaytonaUSA-PS5 isolated worker-return TLS compatibility experiment.
 * Independent implementation of the early-drain design documented by Mihawk:
 * https://github.com/mihawk-99/PS5_PayloadSDK/commit/5fa43c4d7e19bb31de5370b1ff1d776b8450067d
 * No upstream source copied. Not a general-purpose C++ ABI implementation.
 * Scope: normal returns from application-linked pthread_create (including
 * std::thread). No DSO unload, main-thread TLS finalization, cancellation,
 * pthread_exit, or threads created entirely inside external modules.
 * Unsupported registration fails closed. No late pthread-key callback:
 * it could run after emutls storage has been reclaimed.
 */
#include <pthread.h>
#include <stdlib.h>
#include <errno.h>
#include <stddef.h>

typedef void (*destroy_fn)(void *);
struct node { destroy_fn fn; void *object; struct node *next; };
struct scope { struct node *head; };
struct launch { void *(*entry)(void *); void *arg; };
static pthread_key_t scope_key;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static int key_result;
static void init_key(void) { key_result = pthread_key_create(&scope_key, NULL); }
static int ensure_key(void) {
    int rc = pthread_once(&once, init_key);
    return rc ? rc : key_result;
}
/* Explicit linker interposition avoids relying on weak-symbol resolution
 * of __cxa_thread_atexit_impl in the pinned libc++abi archive. */
int __wrap___cxa_thread_atexit(destroy_fn fn, void *object, void *dso) {
    (void)dso; /* monolithic diagnostic, no unload */
    if (ensure_key() || !fn) abort();
    struct scope *s = pthread_getspecific(scope_key);
    if (!s) abort(); /* outside the supported worker-return scope */
    struct node *n = malloc(sizeof *n);
    if (!n) abort(); /* compiler may ignore registration error */
    n->fn=fn; n->object=object; n->next=s->head; s->head=n;
    return 0;
}
static void drain(struct scope *s) {
    while (s->head) {
        struct node *n=s->head;
        s->head=n->next;
        destroy_fn fn=n->fn; void *object=n->object;
        free(n);
        fn(object); /* registrations during a callback are pushed onto head */
    }
}
static void *trampoline(void *opaque) {
    struct launch begin=*(struct launch *)opaque;
    free(opaque);
    struct scope s={NULL};
    if (pthread_setspecific(scope_key,&s)) abort();
    void *result=begin.entry(begin.arg);
    drain(&s); /* before returning into libkernel's key cleanup */
    if (pthread_setspecific(scope_key,NULL)) abort();
    return result;
}
int __real_pthread_create(pthread_t *,const pthread_attr_t *,void *(*)(void *),void *);
int __wrap_pthread_create(pthread_t *t,const pthread_attr_t *a,void *(*entry)(void *),void *arg) {
    int rc=ensure_key(); if (rc) return rc;
    struct launch *l=malloc(sizeof *l); if (!l) return EAGAIN;
    l->entry=entry; l->arg=arg;
    rc=__real_pthread_create(t,a,trampoline,l);
    if (rc) free(l);
    return rc;
}
