#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <string.h>

static unsigned long n_calloc;
static unsigned long n_realloc;
static unsigned long n_pthread;
static unsigned long n_sem;
static char bootbuf[1 << 16];
static size_t bootpos;

static int fail_now(const char *kind, unsigned long *ctr)
{
    const char *k = getenv("RST_FAIL_KIND");
    const char *a = getenv("RST_FAIL_AT");
    if (k == NULL || a == NULL || strcmp(k, kind) != 0) {
        return 0;
    }
    return ++(*ctr) == strtoul(a, NULL, 10);
}

static int in_boot(const void *p)
{
    return (const char *)p >= bootbuf && (const char *)p < bootbuf + sizeof(bootbuf);
}

void *calloc(size_t nmemb, size_t size)
{
    static void *(*real)(size_t, size_t);
    static int resolving;
    if (real == NULL) {
        if (resolving) {
            size_t total = (nmemb * size + 15) & ~((size_t)15);
            void *p = bootbuf + bootpos;
            bootpos += total;
            return p;
        }
        resolving = 1;
        real = dlsym(RTLD_NEXT, "calloc");
        resolving = 0;
    }
    if (fail_now("calloc", &n_calloc)) {
        return NULL;
    }
    return real(nmemb, size);
}

void *realloc(void *ptr, size_t size)
{
    static void *(*real)(void *, size_t);
    if (real == NULL) {
        real = dlsym(RTLD_NEXT, "realloc");
    }
    if (fail_now("realloc", &n_realloc)) {
        return NULL;
    }
    if (in_boot(ptr)) {
        return real(NULL, size);
    }
    return real(ptr, size);
}

void free(void *ptr)
{
    static void (*real)(void *);
    if (real == NULL) {
        real = dlsym(RTLD_NEXT, "free");
    }
    if (in_boot(ptr)) {
        return;
    }
    real(ptr);
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *),
                   void *arg)
{
    static int (*real)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
    if (real == NULL) {
        real = dlsym(RTLD_NEXT, "pthread_create");
    }
    if (fail_now("pthread", &n_pthread)) {
        return EAGAIN;
    }
    return real(thread, attr, start, arg);
}

int sem_init(sem_t *sem, int pshared, unsigned int value)
{
    static int (*real)(sem_t *, int, unsigned int);
    if (real == NULL) {
        real = dlsym(RTLD_NEXT, "sem_init");
    }
    if (fail_now("sem", &n_sem)) {
        errno = EINVAL;
        return -1;
    }
    return real(sem, pshared, value);
}
