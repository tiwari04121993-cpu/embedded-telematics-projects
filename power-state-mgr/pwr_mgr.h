#ifndef PWR_MGR_H
#define PWR_MGR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    PWR_STATE_ACTIVE            = 0,
    PWR_STATE_IDLE              = 1,
    PWR_STATE_SLEEP             = 2,
    PWR_STATE_CRITICAL_SHUTDOWN = 3
} pwr_state_t;

typedef enum {
    PWR_WAKE_NONE     = 0U,
    PWR_WAKE_IGNITION = (1U << 0),
    PWR_WAKE_CAN_BUS  = (1U << 1),
    PWR_WAKE_GNSS_IRQ = (1U << 2),
    PWR_WAKE_RTC_ALARM = (1U << 3),
    PWR_WAKE_MOTION   = (1U << 4)
} pwr_wake_src_t;

typedef struct {
    uint64_t active_to_idle_ms;      /* Inactivity window before entering IDLE */
    uint64_t idle_to_sleep_ms;       /* Inactivity window before entering SLEEP */
    uint64_t min_sleep_hold_ms;      /* Minimum dwell time in SLEEP before routine wake */
    uint32_t batt_shutdown_mv;       /* Enter CRITICAL_SHUTDOWN at or below this mV */
    uint32_t batt_recover_mv;        /* Exit CRITICAL_SHUTDOWN at or above this mV */
} pwr_cfg_t;

typedef struct {
    uint64_t now_ms;
    uint32_t batt_mv;
    bool ignition_on;
    bool tx_pending;
    uint32_t wake_flags;             /* Bitmask of pwr_wake_src_t */
} pwr_inputs_t;

typedef struct {
    pwr_state_t state;
    uint64_t state_entered_ms;
    uint64_t last_activity_ms;
    uint64_t time_in_state_ms[4];
    uint32_t sleep_entries;
    uint32_t wake_events;
    uint32_t shutdown_entries;
    uint32_t last_wake_flags;
    bool initialized;
} pwr_mgr_t;

bool pwr_mgr_init(pwr_mgr_t *mgr, const pwr_cfg_t *cfg, uint64_t start_ms);

bool pwr_mgr_step(pwr_mgr_t *mgr, const pwr_inputs_t *in, pwr_state_t *out_state);

const char *pwr_state_name(pwr_state_t state);

#endif
