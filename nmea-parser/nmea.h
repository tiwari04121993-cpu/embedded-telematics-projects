#ifndef NMEA_H
#define NMEA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NMEA_MAX_FIELDS 24U

typedef enum {
    NMEA_SENTENCE_UNKNOWN = 0,
    NMEA_SENTENCE_RMC     = 1,
    NMEA_SENTENCE_GGA     = 2
} nmea_sentence_type_t;

typedef enum {
    NMEA_OK                = 0,
    NMEA_ERR_NULL_ARG        = 1,
    NMEA_ERR_FORMAT          = 2,
    NMEA_ERR_CHECKSUM        = 3,
    NMEA_ERR_UNSUPPORTED_MSG = 4,
    NMEA_ERR_INVALID_FIELD   = 5
} nmea_parse_status_t;

typedef struct {
    nmea_sentence_type_t sentence_type;
    bool fix_valid;

    /* Coordinates in decimal degrees (-90..90, -180..180) */
    double lat_deg;
    double lon_deg;
    bool has_position;

    /* Motion & GNSS quality */
    double speed_knots;
    double speed_mps;
    double course_deg;
    uint8_t fix_quality;   /* GGA: 0=invalid, 1=GPS, 2=DGPS, etc. */
    uint8_t satellites;
    double hdop;
    double altitude_m;

    /* UTC time & date fields */
    uint8_t utc_hour;
    uint8_t utc_min;
    uint8_t utc_sec;
    uint16_t utc_msec;
    bool has_time;

    uint8_t utc_day;
    uint8_t utc_month;
    uint16_t utc_year;   /* Full year e.g. 2026 */
    bool has_date;
} nmea_fix_t;

void nmea_fix_init(nmea_fix_t *fix);

double nmea_coord_to_deg(double nmea_val, char hemisphere);

bool nmea_verify_checksum(const char *sentence, uint8_t *out_calc_csum);

nmea_parse_status_t nmea_parse_sentence(const char *sentence, nmea_fix_t *fix);

#endif
