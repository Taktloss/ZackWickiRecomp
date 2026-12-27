// Nur fuer Testlaeufe: zeigt dem Spiel per LD_PRELOAD eine schnellere Uhr und kuerzt seine Pausen entsprechend.
// ZEITRAFFER="AB BIS FAKTOR": bis Sekunde AB normal, bis Spielsekunde BIS mit FAKTOR, danach wieder normal.
// Am Spiel selbst aendert sich nichts. Schafft der Rechner den Faktor nicht, fallen Spielschritte aus.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

typedef int64_t ns;
#define SEC 1000000000LL
static ns from_ns, until_ns, base_mono, base_real;
static double factor = 1;
static int ready;
static int (*r_gettime)(clockid_t, struct timespec*);
static int (*r_sleep)(clockid_t, int, const struct timespec*, struct timespec*);
static int (*r_timedwait)(pthread_cond_t*, pthread_mutex_t*, const struct timespec*);
static int (*r_clockwait)(pthread_cond_t*, pthread_mutex_t*, clockid_t, const struct timespec*);
static int (*r_semwait)(sem_t*, const struct timespec*);

static ns to_ns(const struct timespec* t) { return t->tv_sec * SEC + t->tv_nsec; }
static struct timespec to_ts(ns n) { if (n < 0) n = 0; return (struct timespec){n / SEC, n % SEC}; }

// Zeit seit Start: echt -> Spiel und zurueck
static ns to_game(ns r) {
    if (r <= from_ns) return r;
    const ns fast = (ns)((until_ns - from_ns) / factor);
    return r - from_ns < fast ? from_ns + (ns)((r - from_ns) * factor) : until_ns + (r - from_ns - fast);
}
static ns to_host(ns g) {
    if (g <= from_ns) return g;
    if (g < until_ns) return from_ns + (ns)((g - from_ns) / factor);
    return from_ns + (ns)((until_ns - from_ns) / factor) + (g - until_ns);
}

static ns host_now(clockid_t c) { struct timespec t; r_gettime(c, &t); return to_ns(&t); }
static ns base(clockid_t c) {
    switch (c) {
    case CLOCK_REALTIME: case CLOCK_REALTIME_COARSE: return base_real;
    case CLOCK_MONOTONIC: case CLOCK_MONOTONIC_COARSE: return base_mono;
    default: return -1;
    }
}
static struct timespec deadline(clockid_t c, const struct timespec* t) {
    const ns b = base(c);
    return b < 0 ? *t : to_ts(b + to_host(to_ns(t) - b));
}

__attribute__((constructor)) static void start(void) {
    double a = 0, b = 0, f = 1;
    const char* s = getenv("ZEITRAFFER");
    unsetenv("LD_PRELOAD");
    if (!s || sscanf(s, "%lf %lf %lf", &a, &b, &f) != 3 || f < 1 || b < a) {
        fprintf(stderr, "zeitraffer: ZEITRAFFER fehlt oder ist ungueltig, Uhr bleibt normal\n");
        a = b = 0; f = 1;
    }
    from_ns = (ns)(a * SEC); until_ns = (ns)(b * SEC); factor = f;
    r_gettime = dlsym(RTLD_NEXT, "clock_gettime");
    r_sleep = dlsym(RTLD_NEXT, "clock_nanosleep");
    r_timedwait = dlvsym(RTLD_NEXT, "pthread_cond_timedwait", "GLIBC_2.3.2");
    if (!r_timedwait) r_timedwait = dlsym(RTLD_NEXT, "pthread_cond_timedwait");
    r_clockwait = dlsym(RTLD_NEXT, "pthread_cond_clockwait");
    r_semwait = dlsym(RTLD_NEXT, "sem_timedwait");
    base_mono = host_now(CLOCK_MONOTONIC);
    base_real = host_now(CLOCK_REALTIME);
    __atomic_store_n(&ready, 1, __ATOMIC_RELEASE);
}

int clock_gettime(clockid_t c, struct timespec* t) {
    if (!__atomic_load_n(&ready, __ATOMIC_ACQUIRE)) return (int)syscall(SYS_clock_gettime, c, t);
    const int e = r_gettime(c, t);
    const ns b = base(c);
    if (e == 0 && b >= 0) *t = to_ts(b + to_game(to_ns(t) - b));
    return e;
}
int gettimeofday(struct timeval* t, void* zone) {
    (void)zone;
    struct timespec s;
    clock_gettime(CLOCK_REALTIME, &s);
    t->tv_sec = s.tv_sec; t->tv_usec = s.tv_nsec / 1000;
    return 0;
}
int clock_nanosleep(clockid_t c, int flags, const struct timespec* t, struct timespec* rest) {
    if (!ready) return (int)syscall(SYS_clock_nanosleep, c, flags, t, rest) ? errno : 0;
    if (t->tv_nsec < 0 || t->tv_nsec >= SEC || t->tv_sec < 0) return EINVAL;
    if (flags & TIMER_ABSTIME) { const struct timespec d = deadline(c, t); return r_sleep(c, flags, &d, rest); }
    const ns now = to_game(host_now(CLOCK_MONOTONIC) - base_mono);
    const struct timespec d = to_ts(base_mono + to_host(now + to_ns(t)));
    const int e = r_sleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &d, NULL);
    if (e == EINTR && rest) *rest = to_ts(now + to_ns(t) - to_game(host_now(CLOCK_MONOTONIC) - base_mono));
    return e;
}
int nanosleep(const struct timespec* t, struct timespec* rest) {
    const int e = clock_nanosleep(CLOCK_MONOTONIC, 0, t, rest);
    if (e) { errno = e; return -1; }
    return 0;
}
int usleep(useconds_t us) { const struct timespec t = to_ts(us * 1000LL); return nanosleep(&t, NULL); }
unsigned sleep(unsigned s) { const struct timespec t = {s, 0}; struct timespec r = {0}; return nanosleep(&t, &r) ? r.tv_sec : 0; }

int pthread_cond_clockwait(pthread_cond_t* c, pthread_mutex_t* m, clockid_t k, const struct timespec* t) {
    const struct timespec d = deadline(k, t);
    return r_clockwait(c, m, k, &d);
}
int pthread_cond_timedwait(pthread_cond_t* c, pthread_mutex_t* m, const struct timespec* t) {
    // Welche Uhr gilt, steht nur im Attribut der Bedingung: Werte unter einer Milliarde Sekunden sind Laufzeit
    const struct timespec d = deadline(t->tv_sec < 1000000000 ? CLOCK_MONOTONIC : CLOCK_REALTIME, t);
    return r_timedwait(c, m, &d);
}
int sem_timedwait(sem_t* s, const struct timespec* t) {
    const struct timespec d = deadline(CLOCK_REALTIME, t);
    return r_semwait(s, &d);
}
