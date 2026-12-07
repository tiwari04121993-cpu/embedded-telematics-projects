#include "pwr_mgr.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    pwr_mgr_t mgr;
    pwr_cfg_t cfg = {
        .active_to_idle_ms = 5000ULL,
        .idle_to_sleep_ms  = 10000ULL,
        .min_sleep_hold_ms = 2000ULL,
        .batt_shutdown_mv  = 11200U,
        .batt_recover_mv   = 12100U
    };

    assert(pwr_mgr_init(&mgr, &cfg, 1000ULL));
    assert(mgr.state == PWR_STATE_ACTIVE);

    pwr_state_t st = PWR_STATE_ACTIVE;

    /* Active while ignition is on */
    pwr_inputs_t in = {
        .now_ms = 3000ULL,
        .batt_mv = 12600U,
        .ignition_on = true,
        .tx_pending = false,
        .wake_flags = PWR_WAKE_NONE
    };
    assert(pwr_mgr_step(&mgr, &in, &st) && st == PWR_STATE_ACTIVE);

    /* Ignition off: after 5s inactive -> IDLE */
    in.ignition_on = false;
    in.now_ms = 8000ULL;
    assert(pwr_mgr_step(&mgr, &in, &st) && st == PWR_STATE_IDLE);

    /* After another 10s inactive (total 15s since t=3000) -> SLEEP */
    in.now_ms = 18000ULL;
    assert(pwr_mgr_step(&mgr, &in, &st) && st == PWR_STATE_SLEEP);
    assert(mgr.sleep_entries == 1U);

    /* RTC wake before min_sleep_hold_ms (2000ms) is ignored */
    in.now_ms = 19000ULL;
    in.wake_flags = PWR_WAKE_RTC_ALARM;
    assert(pwr_mgr_step(&mgr, &in, &st) && st == PWR_STATE_SLEEP);

    /* RTC wake after min_sleep_hold_ms wakes to ACTIVE */
    in.now_ms = 20500ULL;
    in.wake_flags = PWR_WAKE_RTC_ALARM;
    assert(pwr_mgr_step(&mgr, &in, &st) && st == PWR_STATE_ACTIVE);
    assert(mgr.wake_events == 1U);
    assert(mgr.last_wake_flags == PWR_WAKE_RTC_ALARM);

    /* Battery voltage drop to 11.1V triggers CRITICAL_SHUTDOWN */
    in.now_ms = 21000ULL;
    in.wake_flags = PWR_WAKE_NONE;
    in.batt_mv = 11100U;
    assert(pwr_mgr_step(&mgr, &in, &st) && st == PWR_STATE_CRITICAL_SHUTDOWN);
    assert(mgr.shutdown_entries == 1U);

    /* Partial recovery to 11.8V stays in CRITICAL_SHUTDOWN (below 12.1V) */
    in.now_ms = 22000ULL;
    in.batt_mv = 11800U;
    assert(pwr_mgr_step(&mgr, &in, &st) && st == PWR_STATE_CRITICAL_SHUTDOWN);

    /* Recovery to 12.2V exits CRITICAL_SHUTDOWN into IDLE */
    in.now_ms = 23000ULL;
    in.batt_mv = 12200U;
    assert(pwr_mgr_step(&mgr, &in, &st) && st == PWR_STATE_IDLE);

    printf("All power-state-mgr tests passed.\n");
    return 0;
}
