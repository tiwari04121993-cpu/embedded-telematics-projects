#include "j1939.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool approx_eq(double a, double b, double eps) {
    return fabs(a - b) < eps;
}

static void test_pdu1_pdu2_and_signals(void) {
    j1939_decoded_frame_t dec;

    /* Invalid DLC rejected */
    uint8_t short_frame[4] = {0};
    assert(!j1939_decode_frame(0x0CF00400U, short_frame, 4U, &dec));

    /* EEC1 valid RPM: 0x1900 = 6400 -> 800.0 RPM, PDU2 broadcast */
    uint8_t eec1_ok[8] = {0x00, 0x00, 0x00, 0x00, 0x19, 0xFF, 0xFF, 0xFF};
    assert(j1939_decode_frame(0x0CF00400U, eec1_ok, 8U, &dec));
    assert(dec.id_info.priority == 3U);
    assert(dec.id_info.pgn == J1939_PGN_EEC1);
    assert(!dec.id_info.is_pdu1);
    assert(dec.rpm_status == J1939_SIG_VALID);
    assert(approx_eq(dec.engine_rpm, 800.0, 1e-3));

    /* EEC1 Error indicator (0xFE00) vs Not Available (0xFFFF) */
    uint8_t eec1_err[8] = {0x00, 0x00, 0x00, 0x00, 0xFE, 0xFF, 0xFF, 0xFF};
    assert(j1939_decode_frame(0x0CF00400U, eec1_err, 8U, &dec));
    assert(dec.rpm_status == J1939_SIG_ERROR);

    uint8_t eec1_na[8] = {0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    assert(j1939_decode_frame(0x0CF00400U, eec1_na, 8U, &dec));
    assert(dec.rpm_status == J1939_SIG_NOT_AVAILABLE);

    /* Coolant temp: raw 130 -> 90.0 C */
    uint8_t et1_ok[8] = {130U, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    assert(j1939_decode_frame(0x18FEEE00U, et1_ok, 8U, &dec));
    assert(dec.coolant_status == J1939_SIG_VALID);
    assert(approx_eq(dec.coolant_temp_c, 90.0, 1e-3));
}

static void test_multi_dtc_bam_reassembly(void) {
    /* Build a 10-byte DM1 payload: 2 lamp bytes + two 4-byte DTCs.
     * DTC 1: SPN = 110 (0x0006E), FMI = 3, OC = 2
     * DTC 2: SPN = 520192 (0x7F000 -> b0=0x00, b1=0xF0, b2_hi=0xE0), FMI = 7, OC = 5 */
    uint8_t dm1_payload[10] = {
        0x00, 0xFF,
        0x6E, 0x00, 0x03, 0x02,
        0x00, 0xF0, 0xE7, 0x05
    };

    /* TP.CM BAM: control=0x20, size=10 (0x000A), packets=2, PGN=0x00FECA (DM1) */
    uint8_t tp_cm[8] = {0x20, 0x0A, 0x00, 0x02, 0xFF, 0xCA, 0xFE, 0x00};
    /* TP.DT packet 1: seq=1, bytes 0..6 of dm1_payload */
    uint8_t tp_dt1[8] = {0x01, 0x00, 0xFF, 0x6E, 0x00, 0x03, 0x02, 0x00};
    /* TP.DT packet 2: seq=2, bytes 7..9 of dm1_payload + padding */
    uint8_t tp_dt2[8] = {0x02, 0xF0, 0xE7, 0x05, 0xFF, 0xFF, 0xFF, 0xFF};

    j1939_bam_ctx_t bam;
    j1939_bam_init(&bam);

    uint32_t out_pgn = 0;
    uint8_t out_sa = 0;
    uint8_t out_msg[J1939_MAX_BAM_PAYLOAD] = {0};
    size_t out_len = 0;

    /* TP.CM from SA 0x0B -> PGN 0xECFF (PDU1 PF=0xEC, PS=0xFF) */
    assert(!j1939_bam_feed(&bam, 0x18ECFF0BU, tp_cm, 8U, &out_pgn, &out_sa, out_msg, sizeof(out_msg), &out_len));
    /* TP.DT 1 from SA 0x0B -> PGN 0xEBFF */
    assert(!j1939_bam_feed(&bam, 0x18EBFF0BU, tp_dt1, 8U, &out_pgn, &out_sa, out_msg, sizeof(out_msg), &out_len));
    /* TP.DT 2 completes reassembly */
    assert(j1939_bam_feed(&bam, 0x18EBFF0BU, tp_dt2, 8U, &out_pgn, &out_sa, out_msg, sizeof(out_msg), &out_len));

    assert(out_pgn == J1939_PGN_DM1);
    assert(out_sa == 0x0BU);
    assert(out_len == 10U);
    assert(memcmp(out_msg, dm1_payload, 10U) == 0);

    j1939_id_info_t info = j1939_decode_id(0x18FECA0BU);
    j1939_decoded_frame_t dec;
    assert(j1939_decode_payload(&info, out_msg, out_len, &dec));
    assert(dec.dtc_count == 2U);
    assert(dec.dtcs[0].spn == 110U);
    assert(dec.dtcs[0].fmi == 3U);
    assert(dec.dtcs[0].occurrence_count == 2U);

    assert(dec.dtcs[1].spn == 520192U);
    assert(dec.dtcs[1].fmi == 7U);
    assert(dec.dtcs[1].occurrence_count == 5U);
}

int main(void) {
    test_pdu1_pdu2_and_signals();
    test_multi_dtc_bam_reassembly();
    printf("All senior-level J1939 tests passed.\n");
    return 0;
}
