# telemetry-queue

Lock-free single-producer / single-consumer (SPSC) C11 ring buffer with priority-aware overflow policies and batch uplink drain for embedded telematics gateways.

## Features
- **Power-of-Two Ring Indexing:** Uses bitmask wrap-around (`mask = capacity - 1`) and C11 atomics (`memory_order_acquire` / `memory_order_release`) for non-blocking producer/consumer handoff.
- **Overflow Policies:** Supports `TQUEUE_DROP_OLDEST` and `TQUEUE_DROP_NEWEST_LOW` (rejecting lower-than-high priority frames when full while evicting oldest slots to admit `TQUEUE_PRIO_HIGH` frames).
- **Batch Drain & Diagnostics:** Drains up to `N` frames in a single call (`tqueue_drain_batch`) and tracks pushed, popped, dropped, high-priority dropped, and high-water-mark counts.

## Build and Test
```bash
gcc -Wall -Wextra -Werror -std=c11 -O2 -c tqueue.c -o tqueue.o
gcc -Wall -Wextra -Werror -std=c11 -O2 tqueue.o test_tqueue.c -o test_tqueue.exe
./test_tqueue.exe
