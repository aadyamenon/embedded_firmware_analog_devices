#include "priority_mutex.h"
#include <errno.h>
#include <stdio.h>
#include <sched.h>

int thread_get_prio(pthread_t t, int *prio) {
    int policy;
    struct sched_param p;
    int ret = pthread_getschedparam(t, &policy, &p);
    if (ret == 0) *prio = p.sched_priority;
    return ret;
}

int thread_set_prio(pthread_t t, int prio) {
    struct sched_param p = { .sched_priority = prio };
    return pthread_setschedparam(t, SCHED_FIFO, &p);
}

static int highest_waiter(const pi_mutex_t *m) {
    int best = 0;
    for (int i = 1; i < m->num_waiters; i++) {
        if (m->waiters[i].priority > m->waiters[best].priority) {
            best = i;
        } 
    }
    return best;
}

static void remove_waiter(pi_mutex_t *m, int index) {
    for (int i = index; i < m->num_waiters - 1; i++) {
        m->waiters[i] = m->waiters[i + 1];
    }
    m->num_waiters--;
}

void priority_mutex_init(pi_mutex_t *m, bool inherit) {
    pthread_mutex_init(&m->guard, NULL);
    pthread_cond_init(&m->cond, NULL);
    m->locked = false;
    m->owner_base_prio = 0;
    m->owner_cur_prio = 0;
    m->num_waiters = 0;
    m->inherit = inherit;
}

int priority_mutex_lock(pi_mutex_t *m) {
    pthread_t self = pthread_self();
    int my_prio = 0;
    thread_get_prio(self, &my_prio);

    pthread_mutex_lock(&m->guard);

    // if the mutex is currently free, take it
    if (!m->locked) {
        m->locked = true;
        m->owner = self;
        m->owner_base_prio = my_prio;
        m->owner_cur_prio = my_prio;
        pthread_mutex_unlock(&m->guard);
        return 0;
    }

    // if mutex is taken, join waiting list
    if (m->num_waiters == PRIORITY_MAX_IN_WAIT) {
        pthread_mutex_unlock(&m->guard);
        return EAGAIN;
    }
    m->waiters[m->num_waiters].thread = self;
    m->waiters[m->num_waiters].priority = my_prio;
    m->num_waiters++;

    // priority inheritance: if the owner is running below this thread, raise it to this thread's priority, so medium-priority threads can't delay it
    if (m->inherit && my_prio > m->owner_cur_prio) {
        printf("    [pi] boost owner: priority %d -> %d\n", m->owner_cur_prio, my_prio);
        thread_set_prio(m->owner, my_prio);
        m->owner_cur_prio = my_prio;
    }

    // sleep until unlock() makes it the owner.
    while (!pthread_equal(m->owner, self)) {
        pthread_cond_wait(&m->cond, &m->guard);
    }

    pthread_mutex_unlock(&m->guard);
    return 0;
}

int priority_mutex_unlock(pi_mutex_t *m) {
    pthread_t self = pthread_self();

    pthread_mutex_lock(&m->guard);

    if (!m->locked || !pthread_equal(m->owner, self)) {
        pthread_mutex_unlock(&m->guard);
        return EPERM;
    }
    // save the thread's priorities now; handoff below overwrites these fields with the NEW owner's values, so read them first
    bool was_boosted = m->owner_cur_prio != m->owner_base_prio;
    int boosted_prio = m->owner_cur_prio;
    int base_prio = m->owner_base_prio;

    if (m->num_waiters == 0) {
        m->locked = false;
    } else {
        // gives mutex directly to the highest-priority waiter
        int i = highest_waiter(m);
        priority_waiter_t next = m->waiters[i];
        remove_waiter(m, i);

        m->owner = next.thread; // stays locked; ownership moves
        m->owner_base_prio = next.priority;
        m->owner_cur_prio = next.priority;

        printf(" [pi] hand off to waiter with priority %d\n", next.priority);
        pthread_cond_broadcast(&m->cond);
    }

    pthread_mutex_unlock(&m->guard);
    // undo boost at the end, after releasing the guard
    if (was_boosted) {
        printf("    [pi] restore previous owner: priority %d -> %d\n", boosted_prio, base_prio);
        thread_set_prio(self, base_prio);
    }
    return 0;
}