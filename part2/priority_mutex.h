#ifndef priority_mutex_h
#define priority_mutex_h

#include <pthread.h>
#include <stdbool.h>

#define PRIORITY_MAX_IN_WAIT 16 // most threads that can wait at once

typedef struct {
    pthread_t thread;
    int priority; // its priority when it started waiting
} priority_waiter_t;

typedef struct {
    pthread_mutex_t guard; // protects the fields below; held only briefly
    pthread_cond_t cond; // waiting threads sleep here
    bool locked; // is the mutex currently owned
    pthread_t owner; // which thread owns it
    int owner_base_prio; // owner's own priority
    int owner_cur_prio; // owner's current priority (will differ once boosting is added)
    priority_waiter_t waiters[PRIORITY_MAX_IN_WAIT];
    bool inherit; // false = plain mutex (no boosting)
    int num_waiters;
} pi_mutex_t;

void priority_mutex_init(pi_mutex_t *m, bool inherit);
int  priority_mutex_lock(pi_mutex_t *m);
int  priority_mutex_unlock(pi_mutex_t *m);
int thread_get_prio(pthread_t t, int *prio);
int thread_set_prio(pthread_t t, int prio);

#endif