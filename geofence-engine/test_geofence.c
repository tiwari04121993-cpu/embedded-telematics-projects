#include "geofence.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static bool approx_eq(double a, double b, double tol) {
    return fabs(a - b) <= tol;
}

int main(void) {
    double dist = 0.0;

    /* Same coordinate -> 0m */
    assert(geofence_haversine_m(12.9716, 77.5946, 12.9716, 77.5946, &dist));
    assert(approx_eq(dist, 0.0, 1e-6));

    /* ~111.19 km per degree of latitude near equator */
    assert(geofence_haversine_m(0.0, 0.0, 1.0, 0.0, &dist));
    assert(approx_eq(dist, 111194.9, 50.0));

    /* Invalid coordinates rejected */
    assert(!geofence_haversine_m(95.0, 77.0, 12.9, 77.5, &dist));
    assert(!geofence_haversine_m(NAN, 77.0, 12.9, 77.5, &dist));

    /* Engine setup: 500m zone, 50m hysteresis (enter <= 450m, exit >= 550m), 2-sample debounce */
    geofence_engine_t eng;
    geofence_motion_cfg_t mcfg = {
        .stationary_window_ms = 10000ULL,
        .stationary_max_speed_mps = 0.5,
        .stationary_max_drift_m = 10.0
    };
    geofence_init(&eng, &mcfg);

    geofence_zone_cfg_t zcfg = {
        .id = 101U,
        .center_lat_deg = 12.9716,
        .center_lon_deg = 77.5946,
        .radius_m = 500.0,
        .hysteresis_m = 50.0,
        .debounce_samples = 2U
    };
    assert(geofence_add_zone(&eng, &zcfg));

    geofence_event_t ev[4];

    /* Initial fix outside (~1.11km north -> ~0.01 deg lat) */
    geofence_fix_t f1 = {
        .lat_deg = 12.9816,
        .lon_deg = 77.5946,
        .speed_mps = 12.0,
        .timestamp_ms = 1000ULL,
        .valid = true
    };
    assert(geofence_update(&eng, &f1, ev, 4U) == 0U);
    assert(eng.runtime[0].state == GEOFENCE_STATE_OUTSIDE);
    assert(eng.motion_state == GEOFENCE_MOTION_MOVING);

    /* Move well inside (~0.002 deg lat ~ 222m <= 450m): sample 1 debounces, sample 2 triggers ENTER */
    geofence_fix_t f2 = {
        .lat_deg = 12.9736,
        .lon_deg = 77.5946,
        .speed_mps = 5.0,
        .timestamp_ms = 2000ULL,
        .valid = true
    };
    assert(geofence_update(&eng, &f2, ev, 4U) == 0U);
    assert(eng.runtime[0].state == GEOFENCE_STATE_OUTSIDE);

    geofence_fix_t f3 = {
        .lat_deg = 12.9736,
        .lon_deg = 77.5946,
        .speed_mps = 0.1,
        .timestamp_ms = 3000ULL,
        .valid = true
    };
    assert(geofence_update(&eng, &f3, ev, 4U) == 1U);
    assert(ev[0].zone_id == 101U);
    assert(ev[0].event == GEOFENCE_EVENT_ENTER);
    assert(ev[0].state == GEOFENCE_STATE_INSIDE);

    /* Stationary detection after 10s with low speed and negligible drift */
    geofence_fix_t f4 = {
        .lat_deg = 12.9736,
        .lon_deg = 77.5946,
        .speed_mps = 0.0,
        .timestamp_ms = 13500ULL,
        .valid = true
    };
    assert(geofence_update(&eng, &f4, ev, 4U) == 0U);
    assert(eng.motion_state == GEOFENCE_MOTION_STATIONARY);

    /* Move outside (~0.01 deg lat ~ 1112m >= 550m) for 2 samples -> EXIT */
    geofence_fix_t f5 = {
        .lat_deg = 12.9816,
        .lon_deg = 77.5946,
        .speed_mps = 10.0,
        .timestamp_ms = 14500ULL,
        .valid = true
    };
    assert(geofence_update(&eng, &f5, ev, 4U) == 0U);

    geofence_fix_t f6 = {
        .lat_deg = 12.9816,
        .lon_deg = 77.5946,
        .speed_mps = 10.0,
        .timestamp_ms = 15500ULL,
        .valid = true
    };
    assert(geofence_update(&eng, &f6, ev, 4U) == 1U);
    assert(ev[0].event == GEOFENCE_EVENT_EXIT);
    assert(ev[0].state == GEOFENCE_STATE_OUTSIDE);

    printf("All geofence-engine tests passed.\n");
    return 0;
}
