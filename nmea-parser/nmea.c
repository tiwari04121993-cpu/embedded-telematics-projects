#include "nmea.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define KNOTS_TO_MPS 0.5144444444444444

void nmea_fix_init(nmea_fix_t *fix) {
    if (!fix) {
        return;
    }
    memset(fix, 0, sizeof(*fix));
    fix->lat_deg = NAN;
    fix->lon_deg = NAN;
    fix->speed_knots = NAN;
    fix->speed_mps = NAN;
    fix->course_deg = NAN;
    fix->hdop = NAN;
    fix->altitude_m = NAN;
}

double nmea_coord_to_deg(double nmea_val, char hemisphere) {
    if (!isfinite(nmea_val) || nmea_val < 0.0) {
        return NAN;
    }

    /* NMEA format: dddmm.mmmm -> degrees = floor(val / 100), minutes = val - deg*100 */
    double deg_part = floor(nmea_val / 100.0);
    double min_part = nmea_val - (deg_part * 100.0);
    if (min_part < 0.0 || min_part >= 60.0) {
        return NAN;
    }

    double decimal = deg_part + (min_part / 60.0);
    char hemi = (char)toupper((unsigned char)hemisphere);
    if (hemi == 'S' || hemi == 'W') {
        decimal = -decimal;
    } else if (hemi != 'N' && hemi != 'E') {
        return NAN;
    }

    return decimal;
}

static int hex_val(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return 10 + (c - 'A');
    }
    if (c >= 'a' && c <= 'f') {
        return 10 + (c - 'a');
    }
    return -1;
}

bool nmea_verify_checksum(const char *sentence, uint8_t *out_calc_csum) {
    if (!sentence || sentence[0] != '$') {
        return false;
    }

    const char *star = strchr(sentence + 1, '*');
    if (!star) {
        return false;
    }

    int hi = hex_val(star[1]);
    int lo = hex_val(star[2]);
    if (hi < 0 || lo < 0) {
        return false;
    }

    /* Ensure no extra non-line-ending characters after 2-digit checksum */
    for (size_t i = 3U; star[i] != '\0'; i++) {
        if (star[i] != '\r' && star[i] != '\n') {
            return false;
        }
    }

    uint8_t calc = 0U;
    for (const char *p = sentence + 1; p < star; p++) {
        calc ^= (uint8_t)(*p);
    }

    if (out_calc_csum) {
        *out_calc_csum = calc;
    }

    uint8_t expected = (uint8_t)((hi << 4) | lo);
    return calc == expected;
}

static size_t split_fields(char *body, char *fields[], size_t max_fields) {
    size_t count = 0U;
    char *p = body;
    fields[count++] = p;

    while (*p != '\0' && count < max_fields) {
        if (*p == ',') {
            *p = '\0';
            fields[count++] = p + 1;
        }
        p++;
    }
    return count;
}

static bool parse_utc_time(const char *s,
                           uint8_t *hh,
                           uint8_t *mm,
                           uint8_t *ss,
                           uint16_t *ms) {
    if (!s || strlen(s) < 6U) {
        return false;
    }
    for (size_t i = 0U; i < 6U; i++) {
        if (!isdigit((unsigned char)s[i])) {
            return false;
        }
    }

    unsigned int h = (unsigned int)((s[0] - '0') * 10 + (s[1] - '0'));
    unsigned int m = (unsigned int)((s[2] - '0') * 10 + (s[3] - '0'));
    unsigned int sec = (unsigned int)((s[4] - '0') * 10 + (s[5] - '0'));
    if (h > 23U || m > 59U || sec > 59U) {
        return false;
    }

    unsigned int msec = 0U;
    const char *dot = strchr(s + 6, '.');
    if (dot) {
        dot++;
        unsigned int scale = 100U;
        for (size_t i = 0U; i < 3U && isdigit((unsigned char)dot[i]); i++) {
            msec += (unsigned int)(dot[i] - '0') * scale;
            scale /= 10U;
        }
    }

    *hh = (uint8_t)h;
    *mm = (uint8_t)m;
    *ss = (uint8_t)sec;
    *ms = (uint16_t)msec;
    return true;
}

static bool parse_utc_date(const char *s,
                           uint8_t *day,
                           uint8_t *month,
                           uint16_t *year) {
    if (!s || strlen(s) < 6U) {
        return false;
    }
    for (size_t i = 0U; i < 6U; i++) {
        if (!isdigit((unsigned char)s[i])) {
            return false;
        }
    }

    unsigned int d = (unsigned int)((s[0] - '0') * 10 + (s[1] - '0'));
    unsigned int mo = (unsigned int)((s[2] - '0') * 10 + (s[3] - '0'));
    unsigned int y = (unsigned int)((s[4] - '0') * 10 + (s[5] - '0'));
    if (d < 1U || d > 31U || mo < 1U || mo > 12U) {
        return false;
    }

    *day = (uint8_t)d;
    *month = (uint8_t)mo;
    *year = (uint16_t)(2000U + y);
    return true;
}

static bool parse_double_field(const char *s, double *out) {
    if (!s || s[0] == '\0' || !out) {
        return false;
    }
    char *end = NULL;
    double v = strtod(s, &end);
    if (end == s || *end != '\0' || !isfinite(v)) {
        return false;
    }
    *out = v;
    return true;
}

static nmea_parse_status_t parse_rmc(char *fields[], size_t nfields, nmea_fix_t *fix) {
    /* Standard RMC:
     * 0: talker+RMC, 1: time, 2: status (A/V), 3: lat, 4: N/S, 5: lon, 6: E/W,
     * 7: speed knots, 8: course deg, 9: date ddmmyy */
    if (nfields < 10U) {
        return NMEA_ERR_INVALID_FIELD;
    }

    fix->sentence_type = NMEA_SENTENCE_RMC;

    if (fields[1][0] != '\0') {
        if (parse_utc_time(fields[1], &fix->utc_hour, &fix->utc_min,
                           &fix->utc_sec, &fix->utc_msec)) {
            fix->has_time = true;
        }
    }

    if (fields[2][0] == 'A') {
        fix->fix_valid = true;
    } else if (fields[2][0] == 'V' || fields[2][0] == '\0') {
        fix->fix_valid = false;
    } else {
        return NMEA_ERR_INVALID_FIELD;
    }

    if (fields[3][0] != '\0' && fields[4][0] != '\0' &&
        fields[5][0] != '\0' && fields[6][0] != '\0') {
        double raw_lat = 0.0;
        double raw_lon = 0.0;
        if (!parse_double_field(fields[3], &raw_lat) ||
            !parse_double_field(fields[5], &raw_lon)) {
            return NMEA_ERR_INVALID_FIELD;
        }
        double lat = nmea_coord_to_deg(raw_lat, fields[4][0]);
        double lon = nmea_coord_to_deg(raw_lon, fields[6][0]);
        if (isfinite(lat) && isfinite(lon) &&
            fabs(lat) <= 90.0 && fabs(lon) <= 180.0) {
            fix->lat_deg = lat;
            fix->lon_deg = lon;
            fix->has_position = true;
        }
    }

    if (fields[7][0] != '\0') {
        double kts = 0.0;
        if (!parse_double_field(fields[7], &kts) || kts < 0.0) {
            return NMEA_ERR_INVALID_FIELD;
        }
        fix->speed_knots = kts;
        fix->speed_mps = kts * KNOTS_TO_MPS;
    }

    if (fields[8][0] != '\0') {
        double cog = 0.0;
        if (!parse_double_field(fields[8], &cog)) {
            return NMEA_ERR_INVALID_FIELD;
        }
        fix->course_deg = cog;
    }

    if (fields[9][0] != '\0') {
        if (parse_utc_date(fields[9], &fix->utc_day, &fix->utc_month, &fix->utc_year)) {
            fix->has_date = true;
        }
    }

    return NMEA_OK;
}

static nmea_parse_status_t parse_gga(char *fields[], size_t nfields, nmea_fix_t *fix) {
    /* Standard GGA:
     * 0: talker+GGA, 1: time, 2: lat, 3: N/S, 4: lon, 5: E/W,
     * 6: quality, 7: num sats, 8: HDOP, 9: altitude m */
    if (nfields < 10U) {
        return NMEA_ERR_INVALID_FIELD;
    }

    fix->sentence_type = NMEA_SENTENCE_GGA;

    if (fields[1][0] != '\0') {
        if (parse_utc_time(fields[1], &fix->utc_hour, &fix->utc_min,
                           &fix->utc_sec, &fix->utc_msec)) {
            fix->has_time = true;
        }
    }

    if (fields[2][0] != '\0' && fields[3][0] != '\0' &&
        fields[4][0] != '\0' && fields[5][0] != '\0') {
        double raw_lat = 0.0;
        double raw_lon = 0.0;
        if (!parse_double_field(fields[2], &raw_lat) ||
            !parse_double_field(fields[4], &raw_lon)) {
            return NMEA_ERR_INVALID_FIELD;
        }
        double lat = nmea_coord_to_deg(raw_lat, fields[3][0]);
        double lon = nmea_coord_to_deg(raw_lon, fields[5][0]);
        if (isfinite(lat) && isfinite(lon) &&
            fabs(lat) <= 90.0 && fabs(lon) <= 180.0) {
            fix->lat_deg = lat;
            fix->lon_deg = lon;
            fix->has_position = true;
        }
    }

    if (fields[6][0] != '\0') {
        if (!isdigit((unsigned char)fields[6][0]) || fields[6][1] != '\0') {
            return NMEA_ERR_INVALID_FIELD;
        }
        fix->fix_quality = (uint8_t)(fields[6][0] - '0');
        fix->fix_valid = (fix->fix_quality > 0U) && fix->has_position;
    }

    if (fields[7][0] != '\0') {
        char *end = NULL;
        long sats = strtol(fields[7], &end, 10);
        if (end == fields[7] || *end != '\0' || sats < 0 || sats > 255) {
            return NMEA_ERR_INVALID_FIELD;
        }
        fix->satellites = (uint8_t)sats;
    }

    if (fields[8][0] != '\0') {
        double hdop = 0.0;
        if (!parse_double_field(fields[8], &hdop) || hdop < 0.0) {
            return NMEA_ERR_INVALID_FIELD;
        }
        fix->hdop = hdop;
    }

    if (fields[9][0] != '\0') {
        double alt = 0.0;
        if (!parse_double_field(fields[9], &alt)) {
            return NMEA_ERR_INVALID_FIELD;
        }
        fix->altitude_m = alt;
    }

    return NMEA_OK;
}

nmea_parse_status_t nmea_parse_sentence(const char *sentence, nmea_fix_t *fix) {
    if (!sentence || !fix) {
        return NMEA_ERR_NULL_ARG;
    }

    nmea_fix_init(fix);

    if (sentence[0] != '$') {
        return NMEA_ERR_FORMAT;
    }

    if (!nmea_verify_checksum(sentence, NULL)) {
        return NMEA_ERR_CHECKSUM;
    }

    const char *star = strchr(sentence + 1, '*');
    size_t body_len = (size_t)(star - (sentence + 1));
    if (body_len == 0U || body_len >= 128U) {
        return NMEA_ERR_FORMAT;
    }

    char buf[128];
    memcpy(buf, sentence + 1, body_len);
    buf[body_len] = '\0';

    char *fields[NMEA_MAX_FIELDS];
    size_t nfields = split_fields(buf, fields, NMEA_MAX_FIELDS);
    if (nfields == 0U || strlen(fields[0]) < 5U) {
        return NMEA_ERR_FORMAT;
    }

    const char *msg_id = fields[0] + strlen(fields[0]) - 3U;
    if (strcmp(msg_id, "RMC") == 0) {
        return parse_rmc(fields, nfields, fix);
    }
    if (strcmp(msg_id, "GGA") == 0) {
        return parse_gga(fields, nfields, fix);
    }

    fix->sentence_type = NMEA_SENTENCE_UNKNOWN;
    return NMEA_ERR_UNSUPPORTED_MSG;
}
