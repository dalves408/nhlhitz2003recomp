/* Linux calls Android's C library lacks below API 30 (or at all), under their own names; every file gets this first. */
#ifndef HITZ_BIONIC_H
#define HITZ_BIONIC_H
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>
#ifdef __cplusplus
extern "C" {
#endif
static inline int hitz_memfd(const char *name, unsigned flags) { return (int)syscall(__NR_memfd_create, name, flags); }
static inline void hitz_bzero(void *p, size_t n) { memset(p, 0, n); __asm__ volatile("" : : "r"(p) : "memory"); }
static inline int hitz_setaffinity(pthread_t t, size_t n, const cpu_set_t *s) { return sched_setaffinity(pthread_gettid_np(t), n, s); }
static inline int hitz_getaffinity(pthread_t t, size_t n, cpu_set_t *s) { return sched_getaffinity(pthread_gettid_np(t), n, s); }
/* exit() would take down the C++ library and the screen's own threads while they still run: our own clean-up, then out. */
void hitz_exit(int code) __attribute__((noreturn));
int hitz_atexit(void (*f)(void));
#ifndef __cplusplus
#define exit hitz_exit
#define atexit hitz_atexit
#endif
#define memfd_create hitz_memfd
#define explicit_bzero hitz_bzero
#define pthread_setaffinity_np hitz_setaffinity
#define pthread_getaffinity_np hitz_getaffinity
#define pthread_cancel(t) ((void)(t), 0)        /* a guest thread ended from outside is only marked ended, as on a PC until it waits */
#ifdef __cplusplus
}
#endif
#endif
