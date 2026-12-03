# Embedded Firmware Challenge
Aadya Menon

| Part | Description |
| --- | --- |
| [Part 1] | Lock-free, ISR-safe single-producer single-consumer ring buffer with no dynamic allocation |
| [Part 2] | Mutex with priority inheritance, with low/medium/high priority tests |

Each folder has its own README with build instructions, design notes, and example output.

## Requirements

- A C11 compiler
- POSIX threads (macOS or Linux)
- Developed and tested on macOS (Apple Silicon)

## Quick start

Wrote tests to check ring buffer:
```sh
cd part1
gcc -std=c11 -Wall -Wextra -pthread ringbuf.c testbuffer.c -o testbuffer
./testbuffer

cd ../part2
gcc -std=c11 -Wall -Wextra -pthread priority_mutex.c test_priority_mutex.c -o test_pi
./test_pi
```


