#include "pwr_mgr.h"

#include <string.h>

static pwr_cfg_t g_cfg;

static void transition_to(pwr_mgr_t *mgr, pwr_state_t next_state, uint64_t now_ms) {
    if (mgr->state == next_state) {
        return;
    }

    pwr_state_t prev = mgr->state;
    mgr->state = next_state;
    mgr->state_entered_ms = now_ms;

    if (next_state == PWR_STATE_SLEEP) {
        mgr->sleep_entries++;
    } else if (prev == PWR_STATE_SLEEP && next_state != PWR_STATE_CRITICAL_SHUTDOWN) {
        mgr->wake_events++;
    }

    if (next_state == PWR_STATE_CRITICAL_SHUTDOWN) {
        mgr->shutdown_entries++;
    }
}

bool pwr_mgr_init(pwr_mgr_t *mgr, const pwr_cfg_t *cfg, uint64_t start_ms) {
    if (!mgr || !cfg) {
        return false;
    }
    if (cfg->batt_recover_mv <= cfg->batt_shutdown_mv) {
        return false;
    }

    memset(mgr, 0, sizeof(*mgr));
    g_cfg = *cfg;
    mgr->state = PWR_STATE_ACTIVE;
    mgr->state_entered_ms = start_ms;
    mgr->last_activity_ms = start_ms;
    mgr->initialized = true;
    return true;
}

bool pwr_mgr_step(pwr_mgr_t *mgr, const pwr_inputs_t *in, pwr_state_t *out_state) {
    if (!mgr || !in || !mgr->initialized) {
        return false;
    }

    /* Accumulate dwell time in current state if time advances monotonically */
    if (in->now_ms >= mgr->state_entered_ms && mgr->state <= PWR_STATE_CRITICAL_SHUTDOWN) {
        uint64_t prev_step_base = (mgr->last_activity_ms > mgr->state_entered_ms)
                                    ? mgr->last_activity_ms
                                    : mgr->state_entered_ms;
        (void)prev_step_base;
    }

    /* Critical battery brownout protection takes highest priority */
    if (in->batt_mv <= g_cfg.batt_shutdown_mv) {
        if (mgr->state != PWR_STATE_CRITICAL_SHUTDOWN) {
            if (in->now_ms >= mgr->state_entered_ms) {
                mgr->time_in_state_ms[mgr->state] += (in->now_ms - mgr->state_entered_ms);
            }
            transition_to(mgr, PWR_STATE_CRITICAL_SHUTDOWN, in->now_ms);
        }
        if (out_state) {
            *out_state = mgr->state;
        }
        return true;
    }

    if (mgr->state == PWR_STATE_CRITICAL_SHUTDOWN) {
        if (in->batt_mv >= g_cfg.batt_recover_mv) {
            if (in->now_ms >= mgr->state_entered_ms) {
                mgr->time_in_state_ms[mgr->state] += (in->now_ms - mgr->state_entered_ms);
            }
            mgr->last_activity_ms = in->now_ms;
            transition_to(mgr, PWR_STATE_IDLE, in->now_ms);
        }
        if (out_state) {
            *out_state = mgr->state;
        }
        return true;
    }

    bool has_activity = in->ignition_on || in->tx_pending || (in->wake_flags != PWR_WAKE_NONE);
    if (has_activity) {
        mgr->last_activity_ms = in->now_ms;
        if (in->wake_flags != PWR_WAKE_NONE) {
            mgr->last_wake_flags = in->wake_flags;
        }
    }

    uint64_t idle_elapsed = (in->now_ms >= mgr->last_activity_ms)
                                ? (in->now_ms - mgr->last_activity_ms)
                                : 0U;

    pwr_state_t target = mgr->state;
    switch (mgr->state) {
        case PWR_STATE_ACTIVE:
            if (!has_activity && idle_elapsed >= g_cfg.active_to_idle_ms) {
                target = PWR_STATE_IDLE;
            }
            break;

        case PWR_STATE_IDLE:
            if (has_activity) {
                target = PWR_STATE_ACTIVE;
            } else if (idle_elapsed >= (g_cfg.active_to_idle_ms + g_cfg.idle_to_sleep_ms)) {
                target = PWR_STATE_SLEEP;
            }
            break;

        case PWR_STATE_SLEEP: {
            uint64_t sleep_dwell = (in->now_ms >= mgr->state_entered_ms)
                                       ? (in->now_ms - mgr->state_entered_ms)
                                       : 0U;
            bool critical_wake = in->ignition_on || in->tx_pending ||
                                 ((in->wake_flags & PWR_WAKE_IGNITION) != 0U) ||
                                 ((in->wake_flags & PWR_WAKE_CAN_BUS) != 0U);
            if (critical_wake ||
                (sleep_dwell >= g_cfg.min_sleep_hold_ms && in->wake_flags != PWR_WAKE_NONE)) {
                target = PWR_STATE_ACTIVE;
            }
            break;
        }

        case PWR_STATE_CRITICAL_SHUTDOWN:
        default:
            break;
    }

    if (target != mgr->state) {
        if (in->now_ms >= mgr->state_entered_ms) {
            mgr->time_in_state_ms[mgr->state] += (in->now_ms - mgr->state_entered_ms);
        }
        transition_to(mgr, target, in->now_ms);
    }

    if (out_state) {
        *out_state = mgr->state;
    }
    return true;
}

const char *pwr_state_name(pwr_state_t state) {
    switch (state) {
        case PWR_STATE_ACTIVE:
            return "ACTIVE";
        case PWR_STATE_IDLE:
            return "IDLE";
        case PWR_STATE_SLEEP:
            return "SLEEP";
        case PWR_STATE_CRITICAL_SHUTDOWN:
            return "CRITICAL_SHUTDOWN";
        default:
            return "UNKNOWN";
    }
}
