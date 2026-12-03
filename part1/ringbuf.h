
#ifndef ring_buffer_h
#define ring_buffer_h

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t *buffer;
    size_t write_ptr;
    size_t read_ptr;
    bool full;
    size_t size;
} ringbuf_t;

void ringbuf_init(ringbuf_t *rb, uint8_t *storage, size_t capacity);
bool ringbuf_push(ringbuf_t *rb, uint8_t byte);   /* producer only */
bool ringbuf_pop(ringbuf_t *rb, uint8_t *out);    /* consumer only */
size_t ringbuf_get_used(const ringbuf_t *rb);
size_t ringbuf_get_free(const ringbuf_t *rb);

#endif