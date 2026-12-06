#ifndef J1939_H
#define J1939_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define J1939_PGN_TP_DT          0xEB00U /* 60352 - Transport Protocol Data Transfer */
#define J1939_PGN_TP_CM          0xEC00U /* 60416 - Transport Protocol Connection Mgmt */
#define J1939_PGN_EEC1           0xF004U /* 61444 - Electronic Engine Controller #1 */
#define J1939_PGN_DM1            0xFECAU /* 65226 - Active Diagnostic Trouble Codes */
#define J1939_PGN_ENGINE_TEMP_1  0xFEEEU /* 65262 - Engine Temperature 1 */

#define J1939_BAM_CONTROL_BYTE   0x20U   /* Broadcast Announce Message */
#define J1939_MAX_BAM_PAYLOAD    128U
#define J1939_MAX_DTCS           8U

typedef enum {
    J1939_SIG_VALID = 0,
    J1939_SIG_ERROR,
    J1939_SIG_NOT_AVAILABLE
} j1939_sig_status_t;

typedef struct {
    uint8_t priority;
    uint32_t pgn;
    uint8_t source_addr;
    uint8_t dest_addr; /* Valid when PF < 240 (PDU1); 0xFF for broadcast/PDU2 */
    bool is_pdu1;
} j1939_id_info_t;

typedef struct {
    uint32_t spn; /* 19-bit Suspect Parameter Number */
    uint8_t fmi;  /* 5-bit Failure Mode Identifier */
    uint8_t occurrence_count;
} j1939_dtc_t;

typedef struct {
    j1939_id_info_t id_info;

    j1939_sig_status_t rpm_status;
    double engine_rpm;

    j1939_sig_status_t coolant_status;
    double coolant_temp_c;

    size_t dtc_count;
    bool dtc_truncated;
    j1939_dtc_t dtcs[J1939_MAX_DTCS];
} j1939_decoded_frame_t;

typedef struct {
    bool active;
    uint8_t source_addr;
    uint32_t target_pgn;
    uint16_t total_bytes;
    uint8_t total_packets;
    uint8_t next_seq_num;
    size_t bytes_received;
    uint8_t buf[J1939_MAX_BAM_PAYLOAD];
} j1939_bam_ctx_t;

j1939_id_info_t j1939_decode_id(uint32_t can_id_29bit);

bool j1939_decode_payload(const j1939_id_info_t *id_info,
                          const uint8_t *data,
                          size_t len,
                          j1939_decoded_frame_t *out);

bool j1939_decode_frame(uint32_t can_id_29bit,
                        const uint8_t *data,
                        size_t dlc,
                        j1939_decoded_frame_t *out);

void j1939_bam_init(j1939_bam_ctx_t *ctx);

/* Feeds a CAN frame into BAM reassembly.
 * Returns true when a complete multi-packet message is assembled into `out_msg`,
 * setting `*out_pgn`, `*out_sa`, and `*out_len`. */
bool j1939_bam_feed(j1939_bam_ctx_t *ctx,
                    uint32_t can_id_29bit,
                    const uint8_t *data,
                    size_t dlc,
                    uint32_t *out_pgn,
                    uint8_t *out_sa,
                    uint8_t *out_msg,
                    size_t msg_cap,
                    size_t *out_len);

#endif /* J1939_H */
