#include "geofence.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define EARTH_RADIUS_M 6371000.0

static bool coords_valid(double lat_deg, double lon_deg) {
    if (!isfinite(lat_deg) || !isfinite(lon_deg)) {
        return false;
    }
    return (lat_deg >= -90.0 && lat_deg <= 90.0 &&
            lon_deg >= -180.0 && lon_deg <= 180.0);
}

static double deg_to_rad(double deg) {
    return deg * (M_PI / 180.0);
}

void geofence_init(geofence_engine_t *engine, const geofence_motion_cfg_t *motion_cfg) {
    if (!engine) {
        return;
    }
    memset(engine, 0, sizeof(*engine));
    engine->motion_state = GEOFENCE_MOTION_UNKNOWN;

    if (motion_cfg) {
        engine->motion_cfg = *motion_cfg;
    } else {
        engine->motion_cfg.stationary_window_ms = 60000ULL;
        engine->motion_cfg.stationary_max_speed_mps = 0.8;
        engine->motion_cfg.stationary_max_drift_m = 15.0;
    }
}

bool geofence_add_zone(geofence_engine_t *engine, const geofence_zone_cfg_t *cfg) {
    if (!engine || !cfg || engine->zone_count >= GEOFENCE_MAX_ZONES) {
        return false;
    }
    if (!coords_valid(cfg->center_lat_deg, cfg->center_lon_deg)) {
        return false;
    }
    if (!isfinite(cfg->radius_m) || cfg->radius_m <= 0.0) {
        return false;
    }
    if (!isfinite(cfg->hysteresis_m) || cfg->hysteresis_m < 0.0 ||
        cfg->hysteresis_m >= cfg->radius_m) {
        return false;
    }

    size_t idx = engine->zone_count++;
    engine->zones[idx] = *cfg;
    if (engine->zones[idx].debounce_samples == 0U) {
        engine->zones[idx].debounce_samples = 1U;
    }

    memset(&engine->runtime[idx], 0, sizeof(engine->runtime[idx]));
    engine->runtime[idx].zone_id = cfg->id;
    engine->runtime[idx].state = GEOFENCE_STATE_OUTSIDE;
    engine->runtime[idx].candidate_state = GEOFENCE_STATE_OUTSIDE;
    return true;
}

bool geofence_haversine_m(double lat1_deg,
                          double lon1_deg,
                          double lat2_deg,
                          double lon2_deg,
                          double *out_distance_m) {
    if (!out_distance_m || !coords_valid(lat1_deg, lon1_deg) ||
        !coords_valid(lat2_deg, lon2_deg)) {
        return false;
    }

    double dlat = deg_to_rad(lat2_deg - lat1_deg);
    double dlon = deg_to_rad(lon2_deg - lon1_deg);
    double rlat1 = deg_to_rad(lat1_deg);
    double rlat2 = deg_to_rad(lat2_deg);

    double sin_dlat = sin(dlat * 0.5);
    double sin_dlon = sin(dlon * 0.5);

    double a = sin_dlat * sin_dlat +
               cos(rlat1) * cos(rlat2) * sin_dlon * sin_dlon;
    if (a < 0.0) {
        a = 0.0;
    } else if (a > 1.0) {
        a = 1.0;
    }

    double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
    *out_distance_m = EARTH_RADIUS_M * c;
    return true;
}

static void update_motion_state(geofence_engine_t *engine, const geofence_fix_t *fix) {
    if (!engine->has_anchor) {
        engine->has_anchor = true;
        engine->anchor_lat_deg = fix->lat_deg;
        engine->anchor_lon_deg = fix->lon_deg;
        engine->anchor_timestamp_ms = fix->timestamp_ms;
        if (isfinite(fix->speed_mps) && fix->speed_mps >= 0.0 &&
            fix->speed_mps > engine->motion_cfg.stationary_max_speed_mps) {
            engine->motion_state = GEOFENCE_MOTION_MOVING;
        }
        return;
    }

    if (fix->timestamp_ms < engine->anchor_timestamp_ms) {
        /* Out-of-order timestamp: re-anchor cleanly */
        engine->anchor_lat_deg = fix->lat_deg;
        engine->anchor_lon_deg = fix->lon_deg;
        engine->anchor_timestamp_ms = fix->timestamp_ms;
        return;
    }

    double drift_m = 0.0;
    if (!geofence_haversine_m(engine->anchor_lat_deg, engine->anchor_lon_deg,
                              fix->lat_deg, fix->lon_deg, &drift_m)) {
        return;
    }

    bool speed_moving = isfinite(fix->speed_mps) && fix->speed_mps >= 0.0 &&
                        (fix->speed_mps > engine->motion_cfg.stationary_max_speed_mps);

    if (speed_moving || drift_m > engine->motion_cfg.stationary_max_drift_m) {
        engine->motion_state = GEOFENCE_MOTION_MOVING;
        engine->anchor_lat_deg = fix->lat_deg;
        engine->anchor_lon_deg = fix->lon_deg;
        engine->anchor_timestamp_ms = fix->timestamp_ms;
        return;
    }

    uint64_t elapsed_ms = fix->timestamp_ms - engine->anchor_timestamp_ms;
    if (elapsed_ms >= engine->motion_cfg.stationary_window_ms) {
        engine->motion_state = GEOFENCE_MOTION_STATIONARY;
    }
}

size_t geofence_update(geofence_engine_t *engine,
                       const geofence_fix_t *fix,
                       geofence_event_t *events_out,
                       size_t max_events) {
    if (!engine || !fix || !fix->valid ||
        !coords_valid(fix->lat_deg, fix->lon_deg)) {
        return 0U;
    }

    update_motion_state(engine, fix);

    size_t event_count = 0U;

    for (size_t i = 0U; i < engine->zone_count; i++) {
        const geofence_zone_cfg_t *cfg = &engine->zones[i];
        geofence_zone_runtime_t *rt = &engine->runtime[i];

        double dist_m = 0.0;
        if (!geofence_haversine_m(fix->lat_deg, fix->lon_deg,
                                  cfg->center_lat_deg, cfg->center_lon_deg,
                                  &dist_m)) {
            continue;
        }
        rt->last_distance_m = dist_m;

        double enter_radius_m = cfg->radius_m - cfg->hysteresis_m;
        double exit_radius_m  = cfg->radius_m + cfg->hysteresis_m;

        geofence_zone_state_t target_state = rt->state;
        if (rt->state == GEOFENCE_STATE_OUTSIDE) {
            if (dist_m <= enter_radius_m) {
                target_state = GEOFENCE_STATE_INSIDE;
            }
        } else {
            if (dist_m >= exit_radius_m) {
                target_state = GEOFENCE_STATE_OUTSIDE;
            }
        }

        if (!rt->initialized) {
            rt->initialized = true;
            rt->state = (dist_m <= cfg->radius_m) ? GEOFENCE_STATE_INSIDE
                                                  : GEOFENCE_STATE_OUTSIDE;
            rt->candidate_state = rt->state;
            rt->candidate_count = 0U;
            continue;
        }

        if (target_state == rt->state) {
            rt->candidate_state = rt->state;
            rt->candidate_count = 0U;
            continue;
        }

        if (rt->candidate_state == target_state) {
            rt->candidate_count++;
        } else {
            rt->candidate_state = target_state;
            rt->candidate_count = 1U;
        }

        if (rt->candidate_count >= cfg->debounce_samples) {
            geofence_zone_state_t prev_state = rt->state;
            rt->state = target_state;
            rt->candidate_count = 0U;

            if (events_out && event_count < max_events) {
                events_out[event_count].zone_id = cfg->id;
                events_out[event_count].state = rt->state;
                events_out[event_count].distance_m = dist_m;
                events_out[event_count].timestamp_ms = fix->timestamp_ms;
                if (prev_state == GEOFENCE_STATE_OUTSIDE &&
                    rt->state == GEOFENCE_STATE_INSIDE) {
                    events_out[event_count].event = GEOFENCE_EVENT_ENTER;
                } else if (prev_state == GEOFENCE_STATE_INSIDE &&
                           rt->state == GEOFENCE_STATE_OUTSIDE) {
                    events_out[event_count].event = GEOFENCE_EVENT_EXIT;
                } else {
                    events_out[event_count].event = GEOFENCE_EVENT_NONE;
                }
                event_count++;
            }
        }
    }

    return event_count;
}
