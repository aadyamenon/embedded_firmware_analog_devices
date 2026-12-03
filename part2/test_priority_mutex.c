#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE

#include "priority_mutex.h"

#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define PRIO_LOW 15
#define PRIO_MEDIUM 31
#define PRIO_HIGH 46
#define PRIO_MAIN 47

#define LOW_WORK_MS 200
#define MEDIUM_WORK_MS 2000
#define MAX_MEDIUM 64

static pi_mutex_t mtx;
static struct timespec t_start;

static double ms_since(const struct timespec *from, clockid_t clock) {
    struct timespec now;
    clock_gettime(clock, &now);
    return (now.tv_sec - from->tv_sec) * 1000.0 + (now.tv_nsec - from->tv_nsec) / 1e6;
}

static double now_ms(void) {
    return ms_since(&t_start, CLOCK_MONOTONIC);
}

static void cpu_work(int ms) {
    struct timespec start;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &start);
    while (ms_since(&start, CLOCK_THREAD_CPUTIME_ID) < ms) {
        // spin
    }
}

static void sleep_ms(int ms) {
    struct timespec ts = { .tv_sec = ms / 1000, .tv_nsec = (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static int thread_priority(void) {
    int policy;
    struct sched_param p;
    pthread_getschedparam(pthread_self(), &policy, &p);
    return p.sched_priority;
}

static void create_priority_thread(pthread_t *t, int priority, void *(*func)(void *), void *arg) {
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&attr, SCHED_FIFO);
    struct sched_param p = { .sched_priority = priority };
    pthread_attr_setschedparam(&attr, &p);
    int ret = pthread_create(t, &attr, func, arg);
    pthread_attr_destroy(&attr);
    if (ret != 0) {
        fprintf(stderr, "pthread_create (priority %d) failed: %s\n", priority, strerror(ret));
        exit(1);
    }
}

static double high_wait_ms;

static void *low_holder(void *arg) {
    (void)arg;
    priority_mutex_lock(&mtx);
    printf("%7.1f ms  LOW    locked mutex (priority %d)\n", now_ms(), thread_priority());
    cpu_work(LOW_WORK_MS);
    printf("%7.1f ms  LOW    done with work, unlocking (priority %d)\n", now_ms(), thread_priority());
    priority_mutex_unlock(&mtx);
    return NULL;
}

static void *medium_waster(void *arg) {
    (void)arg;
    cpu_work(MEDIUM_WORK_MS);
    return NULL;
}

static void *high_waiter(void *arg) {
    (void)arg;
    double asked = now_ms();
    printf("%7.1f ms  HIGH   wants mutex\n", asked);
    priority_mutex_lock(&mtx);
    high_wait_ms = now_ms() - asked;
    printf("%7.1f ms  HIGH   got mutex after waiting %.1f ms\n", now_ms(), high_wait_ms);
    priority_mutex_unlock(&mtx);
    return NULL;
}

static void scenario_inversion(int num_medium) {
    printf("\n=== Scenario 1: priority inversion (%d MEDIUM threads) ===\n", num_medium);
    clock_gettime(CLOCK_MONOTONIC, &t_start);

    pthread_t low, high;
    pthread_t medium[MAX_MEDIUM];

    create_priority_thread(&low, PRIO_LOW, low_holder, NULL);
    sleep_ms(20);

    printf("%7.1f ms  MAIN   starting %d MEDIUM threads\n", now_ms(), num_medium);
    for (int i = 0; i < num_medium; i++) {
        create_priority_thread(&medium[i], PRIO_MEDIUM, medium_waster, NULL);
    }
    sleep_ms(20);

    create_priority_thread(&high, PRIO_HIGH, high_waiter, NULL);

    pthread_join(high, NULL);
    pthread_join(low, NULL);
    for (int i = 0; i < num_medium; i++) {
        pthread_join(medium[i], NULL);
    }
    printf("%7.1f ms  MEDIUM threads finished\n", now_ms());
    printf("Results: High thread waited %.1f ms. Low thread only needed %d ms of CPU.\n", high_wait_ms, LOW_WORK_MS);
}

static const char *order[3];
static int order_len;

static void *ordered_locker(void *arg) {
    const char *name = arg;
    printf("%7.1f ms  %-6s wants mutex (priority %d)\n", now_ms(), name, thread_priority());
    priority_mutex_lock(&mtx);
    order[order_len++] = name;
    printf("%7.1f ms  %-6s got mutex\n", now_ms(), name);
    if (strcmp(name, "LOW") == 0) {
        cpu_work(LOW_WORK_MS);
    }
    priority_mutex_unlock(&mtx);
    return NULL;
}

static void scenario_give_ownership(void) {
    printf("\n=== Scenario 2: unlock hands off to the highest-priority waiter ===\n");
    clock_gettime(CLOCK_MONOTONIC, &t_start);
    order_len = 0;

    pthread_t low, medium, high;
    create_priority_thread(&low, PRIO_LOW, ordered_locker, "LOW");
    sleep_ms(20);
    create_priority_thread(&medium, PRIO_MEDIUM, ordered_locker, "MEDIUM");
    sleep_ms(20);
    create_priority_thread(&high, PRIO_HIGH, ordered_locker, "HIGH");

    pthread_join(low, NULL);
    pthread_join(medium, NULL);
    pthread_join(high, NULL);

    printf("RESULT: lock order = %s -> %s -> %s (expected LOW -> HIGH -> MEDIUM)\n",
           order[0], order[1], order[2]);
}

int main(int argc, char **argv) {

    bool inherit = !(argc > 1 && strcmp(argv[1], "--no-inherit") == 0);
    priority_mutex_init(&mtx, inherit);
    printf("Priority inheritance: %s\n", inherit ? "ON" : "OFF");

    struct sched_param p = { .sched_priority = PRIO_MAIN };
    int ret = pthread_setschedparam(pthread_self(), SCHED_FIFO, &p);
    if (ret != 0) {
        fprintf(stderr, "Could not set real-time priority: %s\n", strerror(ret));
        return 1;
    }

    long cpus = sysconf(_SC_NPROCESSORS_ONLN);
    int num_medium = cpus > 0 ? (int)cpus : 4;
    if (num_medium > MAX_MEDIUM) num_medium = MAX_MEDIUM;

    scenario_inversion(num_medium);
    scenario_give_ownership();
    return 0;
}