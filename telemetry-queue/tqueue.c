#include "tqueue.h"

#include <string.h>

static bool is_power_of_two(size_t n) {
    return (n >= 2U) && ((n & (n - 1U)) == 0U);
}

static size_t queue_used_slots(const tqueue_t *q) {
    size_t h = atomic_load_explicit(&q->head, memory_order_acquire);
    size_t t = atomic_load_explicit(&q->tail, memory_order_acquire);
    return (h - t) & q->mask;
}

static void update_high_water(tqueue_t *q) {
    size_t used = queue_used_slots(q);
    if (used > q->stats.high_water_mark) {
        q->stats.high_water_mark = used;
    }
}

bool tqueue_init(tqueue_t *q, size_t capacity, tqueue_drop_policy_t policy) {
    if (!q || !is_power_of_two(capacity) || capacity > TQUEUE_MAX_CAPACITY) {
        return false;
    }

    memset(q, 0, sizeof(*q));
    q->capacity = capacity;
    q->mask = capacity - 1U;
    q->policy = policy;
    atomic_init(&q->head, 0U);
    atomic_init(&q->tail, 0U);
    return true;
}

void tqueue_reset(tqueue_t *q) {
    if (!q) {
        return;
    }
    atomic_store_explicit(&q->head, 0U, memory_order_release);
    atomic_store_explicit(&q->tail, 0U, memory_order_release);
    memset(&q->stats, 0, sizeof(q->stats));
}

size_t tqueue_count(const tqueue_t *q) {
    if (!q || q->capacity == 0U) {
        return 0U;
    }
    return queue_used_slots(q);
}

bool tqueue_is_empty(const tqueue_t *q) {
    return tqueue_count(q) == 0U;
}

bool tqueue_is_full(const tqueue_t *q) {
    if (!q || q->capacity == 0U) {
        return true;
    }
    /* Reserve 1 slot so full vs empty is unambiguous in lock-free ring */
    return queue_used_slots(q) >= (q->capacity - 1U);
}

bool tqueue_push(tqueue_t *q, const tqueue_frame_t *frame) {
    if (!q || !frame || q->capacity == 0U || frame->len > TQUEUE_PAYLOAD_MAX) {
        return false;
    }

    if (tqueue_is_full(q)) {
        if (q->policy == TQUEUE_DROP_NEWEST_LOW && frame->prio < TQUEUE_PRIO_HIGH) {
            q->stats.dropped_count++;
            return false;
        }

        /* Evict oldest entry to make room */
        size_t t = atomic_load_explicit(&q->tail, memory_order_relaxed);
        tqueue_frame_t evicted = q->slots[t];
        atomic_store_explicit(&q->tail, (t + 1U) & q->mask, memory_order_release);
        q->stats.dropped_count++;
        if (evicted.prio == TQUEUE_PRIO_HIGH) {
            q->stats.high_prio_dropped++;
        }
    }

    size_t h = atomic_load_explicit(&q->head, memory_order_relaxed);
    q->slots[h] = *frame;
    atomic_store_explicit(&q->head, (h + 1U) & q->mask, memory_order_release);
    q->stats.pushed_count++;
    update_high_water(q);
    return true;
}

bool tqueue_pop(tqueue_t *q, tqueue_frame_t *out_frame) {
    if (!q || !out_frame || q->capacity == 0U) {
        return false;
    }

    size_t h = atomic_load_explicit(&q->head, memory_order_acquire);
    size_t t = atomic_load_explicit(&q->tail, memory_order_relaxed);
    if (h == t) {
        return false;
    }

    *out_frame = q->slots[t];
    atomic_store_explicit(&q->tail, (t + 1U) & q->mask, memory_order_release);
    q->stats.popped_count++;
    return true;
}

size_t tqueue_drain_batch(tqueue_t *q, tqueue_frame_t *out_frames, size_t max_frames) {
    if (!q || !out_frames || max_frames == 0U) {
        return 0U;
    }

    size_t drained = 0U;
    while (drained < max_frames && tqueue_pop(q, &out_frames[drained])) {
        drained++;
    }
    return drained;
}

tqueue_stats_t tqueue_get_stats(const tqueue_t *q) {
    tqueue_stats_t empty_stats;
    memset(&empty_stats, 0, sizeof(empty_stats));
    if (!q) {
        return empty_stats;
    }
    return q->stats;
}
