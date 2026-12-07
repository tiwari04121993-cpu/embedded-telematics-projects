#include "nmea.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool approx_eq(double a, double b, double tol) {
    return isfinite(a) && isfinite(b) && fabs(a - b) <= tol;
}

static void make_nmea(const char *body_without_dollar_or_star, char *out, size_t cap) {
    uint8_t cs = 0U;
    for (const char *p = body_without_dollar_or_star; *p != '\0'; p++) {
        cs ^= (uint8_t)(*p);
    }
    snprintf(out, cap, "$%s*%02X\r\n", body_without_dollar_or_star, (unsigned int)cs);
}

int main(void) {
    char line[160];
    nmea_fix_t fix;

    /* Valid RMC fix in Bengaluru (~12.9716 N, 77.5946 E -> 1258.2960,N,07735.6760,E) */
    make_nmea("GNRMC,123519.500,A,1258.2960,N,07735.6760,E,19.44,084.4,071226,,,A",
              line, sizeof(line));
    assert(nmea_parse_sentence(line, &fix) == NMEA_OK);
    assert(fix.sentence_type == NMEA_SENTENCE_RMC);
    assert(fix.fix_valid);
    assert(fix.has_position);
    assert(approx_eq(fix.lat_deg, 12.9716, 1e-4));
    assert(approx_eq(fix.lon_deg, 77.5946, 1e-4));
    assert(approx_eq(fix.speed_knots, 19.44, 1e-3));
    assert(approx_eq(fix.speed_mps, 19.44 * 0.5144444444444444, 1e-3));
    assert(fix.has_time && fix.utc_hour == 12U && fix.utc_min == 35U &&
           fix.utc_sec == 19U && fix.utc_msec == 500U);
    assert(fix.has_date && fix.utc_day == 7U && fix.utc_month == 12U && fix.utc_year == 2026U);

    /* Valid GGA fix */
    make_nmea("GPGGA,123520,1258.2960,N,07735.6760,E,1,09,0.9,920.5,M,-80.0,M,,",
              line, sizeof(line));
    assert(nmea_parse_sentence(line, &fix) == NMEA_OK);
    assert(fix.sentence_type == NMEA_SENTENCE_GGA);
    assert(fix.fix_valid);
    assert(fix.fix_quality == 1U);
    assert(fix.satellites == 9U);
    assert(approx_eq(fix.hdop, 0.9, 1e-3));
    assert(approx_eq(fix.altitude_m, 920.5, 1e-3));

    /* Void (V) RMC sentence has fix_valid == false */
    make_nmea("GPRMC,123521,V,,,,,,,071226,,,N", line, sizeof(line));
    assert(nmea_parse_sentence(line, &fix) == NMEA_OK);
    assert(!fix.fix_valid);
    assert(!fix.has_position);

    /* Corrupted checksum detected */
    make_nmea("GNRMC,123519,A,1258.2960,N,07735.6760,E,10.0,0.0,071226,,,A",
              line, sizeof(line));
    char *star = strchr(line, '*');
    assert(star != NULL);
    star[1] = (star[1] == '0') ? '1' : '0';
    assert(nmea_parse_sentence(line, &fix) == NMEA_ERR_CHECKSUM);

    /* Southern / Western hemisphere signs */
    assert(approx_eq(nmea_coord_to_deg(3351.8000, 'S'), -33.8633333, 1e-5));
    assert(approx_eq(nmea_coord_to_deg(15112.6000, 'E'), 151.2100000, 1e-5));
    assert(approx_eq(nmea_coord_to_deg(4042.6142, 'N'), 40.7102367, 1e-5));
    assert(approx_eq(nmea_coord_to_deg(07400.4168, 'W'), -74.0069467, 1e-5));

    printf("All nmea-parser tests passed.\n");
    return 0;
}
