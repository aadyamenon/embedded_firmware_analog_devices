/*
 * Testing buffer
 * build + run:
 *   gcc -std=c11 -Wall -Wextra -pthread ringbuf.c testbuffer.c -o testbuffer
 *   ./testbuffer
 */

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include "ringbuf.h"

// simple buffer functionality testing

void test_simple_init(void) {
    uint8_t mem[4];
    ringbuf_t rb;

    assert(ringbuf_init(&rb, NULL, 4) == false); // fails bc no storage
    assert(ringbuf_init(&rb, mem, 0) == false); // fails because size 0
    assert(ringbuf_init(&rb, mem, 4) == true); // valid init

    printf("test_simple_init passed\n");
}

void test_simple_empty(void) {
    uint8_t mem[3];
    ringbuf_t rb;
    uint8_t value;

    ringbuf_init(&rb, mem, 3);

    assert(ringbuf_get_used(&rb) == 0);
    assert(ringbuf_get_free(&rb) == 3);
    assert(ringbuf_pop(&rb, &value) == false); // fails because there's nothing to pop

    printf("test_simple_empty passed\n");
}

void test_simple_full(void) {
    uint8_t mem[3];
    ringbuf_t rb;
    uint8_t pop_value;

    ringbuf_init(&rb, mem, 3);

    assert(ringbuf_push(&rb, 1) == true);
    assert(ringbuf_push(&rb, 2) == true);
    assert(ringbuf_push(&rb, 3) == true); // push 3 values onto buffer - now full
    assert(ringbuf_get_used(&rb) == 3);
    assert(ringbuf_push(&rb, 4) == false); // full so new data is rejected

    // the 3 bytes come out in order, and 40 never got in
    assert(ringbuf_pop(&rb, &pop_value) == true && pop_value == 1);
    assert(ringbuf_pop(&rb, &pop_value) == true && pop_value == 2);
    assert(ringbuf_pop(&rb, &pop_value) == true && pop_value == 3); // now empty
    assert(ringbuf_pop(&rb, &pop_value) == false); // no data to pop

    printf("test_simple_full passed\n");
}

void test_simple_ring_behavior(void) {
    uint8_t mem[7];
    ringbuf_t rb;
    uint8_t pop_value;

    ringbuf_init(&rb, mem, 7);

    for (int i = 0; i < 50; i++) { // repeatedly pop and push; should follow ring behavior
        assert(ringbuf_push(&rb, i) == true);
        assert(ringbuf_pop(&rb, &pop_value) == true);
        assert(pop_value == i);
    }
    assert(ringbuf_get_used(&rb) == 0);

    printf("test_simple_ring_behavior passed\n");
}

void test_simple_capacity_one(void) {
    uint8_t mem[1];
    ringbuf_t rb;
    uint8_t pop_value;

    ringbuf_init(&rb, mem, 1);

    assert(ringbuf_push(&rb, 9) == true);
    assert(ringbuf_push(&rb, 6) == false); // full
    assert(ringbuf_pop(&rb, &pop_value) == true && pop_value == 9);
    assert(ringbuf_pop(&rb, &pop_value) == false);

    printf("test_simple_capacity_one passed\n");
}


// multithread test : scsp behavior testing
// one thread pushes 0, 1, 2, ... and the other pops and checks the order

#define COUNT 100000

uint8_t mem[7];
ringbuf_t rb;

void *producer(void *arg) {
    (void) arg;
    for (int i = 0; i < COUNT; i++) {
        while (ringbuf_push(&rb, (uint8_t)i) == false) {
            // while the buffer is full, keep trying until it isn't
        }
    }
    return NULL;
}

void *consumer(void *arg) {
    (void) arg;
    uint8_t value;
    for (int i = 0; i < COUNT; i++) {
        while (ringbuf_pop(&rb, &value) == false) {
            // while the buffer is empty, keep trying until it isn't
        }
        assert(value == (uint8_t)i); // must come out in the same order
    }
    return NULL;
}

void test_two_threads(void) {
    pthread_t producer_thread;
    pthread_t consumer_thread;

    ringbuf_init(&rb, mem, 7);

    pthread_create(&producer_thread, NULL, producer, NULL);
    pthread_create(&consumer_thread, NULL, consumer, NULL);

    pthread_join(producer_thread, NULL); // wait for both threads to finish
    pthread_join(consumer_thread, NULL);

    assert(ringbuf_get_used(&rb) == 0);
    printf("test_two_threads passed\n");
}

int main(void) {

    test_simple_init();
    test_simple_empty();
    test_simple_full();
    test_simple_ring_behavior();
    test_simple_capacity_one();
    test_two_threads();

    printf("all tests passed\n");
    return 0;
}