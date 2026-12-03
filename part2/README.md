**Part 2:** Implemented a mutex that raises the owner's priority to match a higher-priority waiter, restores it on unlock, and hands the mutex to the highest-priority waiter. It's built from a plain pthread_mutex_t and pthread_cond_t, and does not use PTHREAD_PRIO_INHERIT.

#### Build and run

```bash
gcc -std=c11 -Wall -Wextra -pthread priority_mutex.c test_priority_mutex.c -o test_pi
```
```bash
./test_pi # priority inheritance ON
./test_pi --no-inherit # priority inheritance OFF
```

Tested on macOS (Apple clang, Apple Silicon, 8 cores). Uses `SCHED_FIFO` thread priorities, which macOS allows without special permissions (range 15–47).

#### Files

| File | Content |
| --- | --- |
| priority_mutex.h / priority_mutex.c | The mutex |
| test_priority_mutex.c | Low / medium / high test scenarios |
| output_inherit_on.txt, output_inherit_off.txt | Example outputs with inheritance on and off |


#### Priority inversion

Priority inversion is the idea that when multiple threads are running, a higher priority thread can get stuck waiting on a low priority thread that has the mutex due to a medium priority thread taking the CPU away from the low priority thread. Since the medium priority thread doesn't use the mutex but outranks the low priority thread, the low priority thread must wait until the medium priority thread finishes its task, effectively making the high priority thread wait on the medium priority thread as well. This is an issue because now a high priority thread must wait for a medium priority thread to finish, which breaks the priority order and can lead to missed deadlines. With priority inheritance, once the high priority thread starts waiting for the low priority thread to handoff the mutex, the low priority thread is temporarily raised to (inherits) the waiting thread's priority, which, in this case, is high priority. Now, a medium priority thread cannot hold up the high priority thread. On unlock, the owner thread would return to its own priority and the lock goes to the highest priority waiter.

#### How it works

**State:** The mutex struct itself records whether it's locked, the owner, the owner's own priority, its current (possibly increased) priority, and a fixed-size array of waiters and their priorities. An internal guard mutex protects these fields.

**Lock:** If the mutex is free, the caller takes it. Otherwise the caller adds itself to the waiter list, and if its priority is higher than the owner's current priority, it raises the owner to its own priority with pthread_setschedparam. It then sleeps on the condition variable until it's made the owner.

**Unlock:** The owner picks the highest-priority waiter (any ties go to whoever waited first), makes it the new owner directly (prevents other waiters from taking it first), and wakes the waiters.

**Restoring priority last:** The old owner lowers itself back to its base priority after releasing the guard. It can only do this after handing the mutex off to prevent priority inversion from occurring again. If it lowered its priority while still holding the guard, a medium priority thread could take the CPU from it, and the high priority thread it just woke up would be stuck waiting for the guard until the medium priority thread finished.

Lines starting with [pi] in the output are logged by the mutex: boosts, handoffs and restores.

#### Testing

**Scenario 1: priority inversion:** LOW (priority 15) locks the mutex and needs 200 ms of CPU time. One MEDIUM thread (priority 31) per CPU core then busy-loops for 2000 ms without touching the mutex. HIGH (priority 46) then requests the mutex.

**Scenario 2: handoff order:** LOW holds the mutex; MEDIUM requests it first, then HIGH. Expected lock order: LOW → HIGH → MEDIUM.

| | HIGH's wait in scenario 1 | Lock order in scenario 2 |
| --- | --- | --- |
| Inheritance OFF | 904.2 ms | LOW → HIGH → MEDIUM |
| Inheritance ON | 179.3 ms | LOW → HIGH → MEDIUM |

Without inheritance, HIGH's wait varied between about 0.6 s and 1.2 s across runs, because macOS still gives LOW some CPU time even while MEDIUM is running. With inheritance it was consistently about 175–180 ms. On a strict real-time scheduler, HIGH would wait for all of MEDIUM's 2 s run.

The test starts one MEDIUM thread per CPU core because macOS can't pin threads to a single core, and it measures work in CPU time so LOW's work actually takes longer when it's preempted."

#### Design Choices

- At most 16 threads can wait at once 
- A waiter's priority is recorded when it starts waiting; later priority changes aren't tracked