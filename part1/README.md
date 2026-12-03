Design Choices:

- When pushing to a full buffer, the push function returns false and rejects the
new data; data in the buffer isn't overwritten
- if overwriting was allowed, it would break the single writer idea: the push would need to move the read pointer, which belongs to pop
- each index has exactly one writer: push only writes **write_ptr** and pop only writes **read_ptr**, so no locks are needed
- when implementing a simple ring buffer, i initially used a **bool full** variable to keep track of whether the buffer was full, but i had to replace that due to race conditions: push and pop both wrote to it, so an interrupt in the middle of pop could leave the buffer looking empty when it was actually full
- instead, the indices count from 0 to 2 * capacity - 1 instead of 0 to capacity - 1, which tells full apart from empty. the array is still only capacity bytes; the buffer index being accessed is found using ptr % capacity
- push writes the byte first, then updates **write_ptr** with a release store. pop reads **write_ptr** with an acquire load, so if it sees the new index, it's guaranteed to see the byte too. pop follows the same process with **read_ptr**
- **ringbuf_init** has to run before the interrupt that uses the buffer is enabled, and it rejects capacity 0, NULL pointers, and capacities over SIZE_MAX / 2 (so 2 * capacity can't overflow); simplifies error checking

Build and run tests:

```bash
gcc -std=c11 -Wall -Wextra -pthread ringbuf.c testbuffer.c -o testbuffer

./testbuffer
```