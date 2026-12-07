#include "tqueue.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static tqueue_frame_t make_frame(uint32_t id, uint64_t ts, tqueue_prio_t prio, uint8_t val) {
    tqueue_frame_t f;
    memset(&f, 0, sizeof(f));
    f.msg_id = id;
    f.timestamp_ms = ts;
    f.prio = prio;
    f.len = 4U;
    f.payload[0] = val;
    f.payload[1] = (uint8_t)(val + 1U);
    f.payload[2] = (uint8_t)(val + 2U);
    f.payload[3] = (uint8_t)(val + 3U);
    return f;
}

int main(void) {
    tqueue_t q;

    /* Invalid capacities rejected (must be power of two >= 2 and <= TQUEUE_MAX_CAPACITY) */
    assert(!tqueue_init(&q, 1U, TQUEUE_DROP_OLDEST));
    assert(!tqueue_init(&q, 6U, TQUEUE_DROP_OLDEST));
    assert(!tqueue_init(&q, TQUEUE_MAX_CAPACITY * 2U, TQUEUE_DROP_OLDEST));

    /* Usable capacity for size 8 ring buffer is 7 frames */
    assert(tqueue_init(&q, 8U, TQUEUE_DROP_OLDEST));
    assert(tqueue_is_empty(&q));
    assert(tqueue_count(&q) == 0U);

    /* Wrap-around test */
    for (uint8_t cycle = 0U; cycle < 3U; cycle++) {
        for (uint8_t i = 0U; i < 5U; i++) {
            tqueue_frame_t f = make_frame(0x100U + i, 1000ULL + i, TQUEUE_PRIO_NORMAL, i);
            assert(tqueue_push(&q, &f));
        }
        tqueue_frame_t batch[5];
        size_t n = tqueue_drain_batch(&q, batch, 5U);
        assert(n == 5U);
        assert(batch[0].msg_id == 0x100U);
        assert(batch[4].msg_id == 0x104U);
        assert(tqueue_is_empty(&q));
    }

    /* TQUEUE_DROP_OLDEST evicts oldest frame when full */
    tqueue_reset(&q);
    for (uint8_t i = 0U; i < 9U; i++) {
        tqueue_frame_t f = make_frame(0x200U + i, 2000ULL + i, TQUEUE_PRIO_NORMAL, i);
        tqueue_push(&q, &f);
    }
    tqueue_stats_t st = tqueue_get_stats(&q);
    assert(st.dropped_count == 2U);
    assert(st.high_water_mark == 7U);

    tqueue_frame_t out;
    assert(tqueue_pop(&q, &out));
    assert(out.msg_id == 0x202U); /* First two (0x200, 0x201) were evicted */

    /* TQUEUE_DROP_NEWEST_LOW drops non-high frames when full, but accepts HIGH */
    assert(tqueue_init(&q, 8U, TQUEUE_DROP_NEWEST_LOW));
    for (uint8_t i = 0U; i < 7U; i++) {
        tqueue_frame_t f = make_frame(0x300U + i, 3000ULL + i, TQUEUE_PRIO_LOW, i);
        assert(tqueue_push(&q, &f));
    }
    assert(tqueue_is_full(&q));

    tqueue_frame_t low_drop = make_frame(0x3FFU, 3999ULL, TQUEUE_PRIO_LOW, 0xAAU);
    assert(!tqueue_push(&q, &low_drop));

    tqueue_frame_t high_keep = make_frame(0x3FEU, 4000ULL, TQUEUE_PRIO_HIGH, 0xBBU);
    assert(tqueue_push(&q, &high_keep));

    tqueue_frame_t drained[8];
    size_t count = tqueue_drain_batch(&q, drained, 8U);
    assert(count == 7U);
    assert(drained[0].msg_id == 0x301U);
    assert(drained[6].msg_id == 0x3FEU);
    assert(drained[6].prio == TQUEUE_PRIO_HIGH);

    printf("All telemetry-queue tests passed.\n");
    return 0;
}
