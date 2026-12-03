#include "ringbuf.h"

bool ringbuf_init(ringbuf_t *rb, uint8_t *storage, size_t capacity) {
    if (rb == NULL || storage == NULL || capacity == 0 || capacity > SIZE_MAX / 2) {
        return false;
    }
    rb->buffer = storage;
    atomic_init(&rb->write_ptr, 0);// pointers now go until capacity * 2 and wrap around using modding
    atomic_init(&rb->read_ptr, 0);
    rb->size = capacity;
    return true;
}

bool ringbuf_push(ringbuf_t *rb, uint8_t byte) {   /* producer only */

    if (ringbuf_get_used(rb) == rb->size) { // checks for full
        return false;
    }

    size_t write = atomic_load_explicit(&rb->write_ptr, memory_order_relaxed); // relaxed since this is the only function that writes to it

    rb->buffer[write % rb->size] = byte;
    write = (write + 1 == 2 * rb->size) ? 0 : write + 1;
    atomic_store_explicit(&rb->write_ptr, write, memory_order_release); // release

    return true;
}

bool ringbuf_pop(ringbuf_t *rb, uint8_t *out) {    /* consumer only */

    if (ringbuf_get_used(rb) == 0) { // checks for empty
        return false;
    }

    size_t read = atomic_load_explicit(&rb->read_ptr, memory_order_relaxed); // relaxed since this is the only function that writes to it
    *out = rb->buffer[read % rb->size];
    read = (read + 1 == 2 * rb->size) ? 0 : read + 1;
    atomic_store_explicit(&rb->read_ptr, read, memory_order_release); // release

    return true;
}

size_t ringbuf_get_used(const ringbuf_t *rb) {

    size_t read = atomic_load_explicit(&rb->read_ptr, memory_order_acquire);
    size_t write = atomic_load_explicit(&rb->write_ptr, memory_order_acquire);

    if (write >= read) { 
        return write - read;
    } 
    
    return 2 * rb->size - (read - write);

}

size_t ringbuf_get_free(const ringbuf_t *rb) {
    return rb->size - ringbuf_get_used(rb);
}

