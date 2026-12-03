#include "ringbuf.h"

void ringbuf_init(ringbuf_t *rb, uint8_t *storage, size_t capacity) {
    rb->buffer = storage;
    rb->write_ptr = 0;
    rb->read_ptr = 0;
    rb->full = false;

    rb->size = capacity;
}

bool ringbuf_push(ringbuf_t *rb, uint8_t byte) {   /* producer only */
    if (rb->full || rb->size == 0) {
        return false;
    }
    rb->buffer[rb->write_ptr] = byte;
    rb->write_ptr = (rb->write_ptr + 1) % rb->size;
    
    if (rb->write_ptr == rb->read_ptr) {
        rb->full = true;
    }
    return true;
}

bool ringbuf_pop(ringbuf_t *rb, uint8_t *out) {    /* consumer only */
    if (rb->size == 0) {
        return false;
    }
    if (!rb->full && rb->read_ptr == rb->write_ptr) {
        return false;
    }
    *out = rb->buffer[rb->read_ptr];
    if (rb->read_ptr == rb->write_ptr) {
        rb->full = false;
    }

    rb->read_ptr = (rb->read_ptr + 1) % rb->size;

    return true;
}

size_t ringbuf_get_used(const ringbuf_t *rb) {
    if (rb->size == 0) {
        return 0;
    }
    if (rb->write_ptr > rb->read_ptr) {
        return rb->write_ptr - rb->read_ptr;
    }
    if (rb->write_ptr < rb->read_ptr) {
        return rb->size - (rb->read_ptr - rb->write_ptr);
    }
    if (rb->write_ptr == rb->read_ptr) {
        if (rb->full) {
            return rb->size;
        } else {
            return 0;
        }
    }
    return 0;
}

size_t ringbuf_get_free(const ringbuf_t *rb) {
    return rb->size - ringbuf_get_used(rb);
}

