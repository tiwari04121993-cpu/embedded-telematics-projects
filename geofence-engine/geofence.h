#ifndef GEOFENCE_H
#define GEOFENCE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GEOFENCE_MAX_ZONES 16U

typedef enum {
    GEOFENCE_STATE_OUTSIDE = 0,
    GEOFENCE_STATE_INSIDE  = 1
} geofence_zone_state_t;

typedef enum {
    GEOFENCE_EVENT_NONE  = 0,
    GEOFENCE_EVENT_ENTER = 1,
    GEOFENCE_EVENT_EXIT  = 2
} geofence_event_type_t;

typedef enum {
    GEOFENCE_MOTION_UNKNOWN    = 0,
    GEOFENCE_MOTION_MOVING     = 1,
    GEOFENCE_MOTION_STATIONARY = 2
} geofence_motion_state_t;

typedef struct {
    uint32_t id;
    double center_lat_deg;
    double center_lon_deg;
    double radius_m;
    double hysteresis_m;
    uint32_t debounce_samples;
} geofence_zone_cfg_t;

typedef struct {
    double lat_deg;
    double lon_deg;
    double speed_mps;       /* Negative if unavailable */
    uint64_t timestamp_ms;
    bool valid;
} geofence_fix_t;

typedef struct {
    uint32_t zone_id;
    geofence_event_type_t event;
    geofence_zone_state_t state;
    double distance_m;
    uint64_t timestamp_ms;
} geofence_event_t;

typedef struct {
    uint32_t zone_id;
    geofence_zone_state_t state;
    geofence_zone_state_t candidate_state;
    uint32_t candidate_count;
    double last_distance_m;
    bool initialized;
} geofence_zone_runtime_t;

typedef struct {
    uint64_t stationary_window_ms;
    double stationary_max_speed_mps;
    double stationary_max_drift_m;
} geofence_motion_cfg_t;

typedef struct {
    geofence_zone_cfg_t zones[GEOFENCE_MAX_ZONES];
    geofence_zone_runtime_t runtime[GEOFENCE_MAX_ZONES];
    size_t zone_count;

    geofence_motion_cfg_t motion_cfg;
    geofence_motion_state_t motion_state;
    bool has_anchor;
    double anchor_lat_deg;
    double anchor_lon_deg;
    uint64_t anchor_timestamp_ms;
} geofence_engine_t;

void geofence_init(geofence_engine_t *engine, const geofence_motion_cfg_t *motion_cfg);

bool geofence_add_zone(geofence_engine_t *engine, const geofence_zone_cfg_t *cfg);

bool geofence_haversine_m(double lat1_deg,
                          double lon1_deg,
                          double lat2_deg,
                          double lon2_deg,
                          double *out_distance_m);

size_t geofence_update(geofence_engine_t *engine,
                       const geofence_fix_t *fix,
                       geofence_event_t *events_out,
                       size_t max_events);

#endif
