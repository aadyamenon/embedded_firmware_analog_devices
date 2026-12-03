
#ifndef ring_buffer_h
#define ring_buffer_h

#include <stdint.h>
#include <stdbool.h>
#include <stdatomic.h>

typedef struct {
    uint8_t *buffer;
    atomic_size_t write_ptr;
    atomic_size_t read_ptr;
    size_t size;
} ringbuf_t;

bool ringbuf_init(ringbuf_t *rb, uint8_t *storage, size_t capacity);
bool ringbuf_push(ringbuf_t *rb, uint8_t byte);   /* producer only */
bool ringbuf_pop(ringbuf_t *rb, uint8_t *out);    /* consumer only */
size_t ringbuf_get_used(const ringbuf_t *rb);
size_t ringbuf_get_free(const ringbuf_t *rb);

#endif