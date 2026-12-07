#ifndef TQUEUE_H
#define TQUEUE_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TQUEUE_MAX_CAPACITY 256U
#define TQUEUE_PAYLOAD_MAX  64U

typedef enum {
    TQUEUE_PRIO_LOW    = 0,
    TQUEUE_PRIO_NORMAL = 1,
    TQUEUE_PRIO_HIGH   = 2
} tqueue_prio_t;

typedef enum {
    TQUEUE_DROP_OLDEST     = 0,
    TQUEUE_DROP_NEWEST_LOW = 1
} tqueue_drop_policy_t;

typedef struct {
    uint32_t msg_id;
    uint64_t timestamp_ms;
    tqueue_prio_t prio;
    uint8_t len;
    uint8_t payload[TQUEUE_PAYLOAD_MAX];
} tqueue_frame_t;

typedef struct {
    size_t pushed_count;
    size_t popped_count;
    size_t dropped_count;
    size_t high_prio_dropped;
    size_t high_water_mark;
} tqueue_stats_t;

typedef struct {
    tqueue_frame_t slots[TQUEUE_MAX_CAPACITY];
    size_t capacity;
    size_t mask;
    tqueue_drop_policy_t policy;

    _Atomic size_t head;
    _Atomic size_t tail;

    tqueue_stats_t stats;
} tqueue_t;

bool tqueue_init(tqueue_t *q, size_t capacity, tqueue_drop_policy_t policy);

void tqueue_reset(tqueue_t *q);

size_t tqueue_count(const tqueue_t *q);

bool tqueue_is_empty(const tqueue_t *q);

bool tqueue_is_full(const tqueue_t *q);

bool tqueue_push(tqueue_t *q, const tqueue_frame_t *frame);

bool tqueue_pop(tqueue_t *q, tqueue_frame_t *out_frame);

size_t tqueue_drain_batch(tqueue_t *q, tqueue_frame_t *out_frames, size_t max_frames);

tqueue_stats_t tqueue_get_stats(const tqueue_t *q);

#endif 
