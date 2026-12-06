#include "j1939.h"
#include <string.h>

j1939_id_info_t j1939_decode_id(uint32_t can_id_29bit) {
    j1939_id_info_t info;
    memset(&info, 0, sizeof(info));

    uint32_t id = can_id_29bit & 0x1FFFFFFFU;
    info.priority = (uint8_t)((id >> 26) & 0x07U);
    info.source_addr = (uint8_t)(id & 0xFFU);

    uint8_t pf = (uint8_t)((id >> 16) & 0xFFU);
    uint8_t ps = (uint8_t)((id >> 8) & 0xFFU);

    if (pf < 240U) {
        info.is_pdu1 = true;
        info.dest_addr = ps;
        info.pgn = ((uint32_t)pf << 8);
    } else {
        info.is_pdu1 = false;
        info.dest_addr = 0xFFU;
        info.pgn = (((uint32_t)pf << 8) | (uint32_t)ps);
    }

    return info;
}

static j1939_sig_status_t decode_u8_signal(uint8_t raw,
                                           double scale,
                                           double offset,
                                           double *out_val) {
    if (raw == 0xFFU) {
        return J1939_SIG_NOT_AVAILABLE;
    }
    if (raw == 0xFEU) {
        return J1939_SIG_ERROR;
    }
    if (out_val) {
        *out_val = ((double)raw * scale) + offset;
    }
    return J1939_SIG_VALID;
}

static j1939_sig_status_t decode_u16_le_signal(uint8_t lo,
                                              uint8_t hi,
                                              double scale,
                                              double offset,
                                              double *out_val) {
    uint16_t raw = (uint16_t)lo | ((uint16_t)hi << 8);
    if (raw >= 0xFF00U) {
        return J1939_SIG_NOT_AVAILABLE;
    }
    if (raw >= 0xFE00U) {
        return J1939_SIG_ERROR;
    }
    if (out_val) {
        *out_val = ((double)raw * scale) + offset;
    }
    return J1939_SIG_VALID;
}

static void parse_dm1_dtcs(const uint8_t *data, size_t len, j1939_decoded_frame_t *out) {
    /* DM1 layout: Byte 0 = Lamp status, Byte 1 = Flash lamp status, Bytes 2.. = 4-byte DTCs */
    if (len < 6U) {
        return;
    }

    for (size_t offset = 2U; (offset + 3U) < len; offset += 4U) {
        uint32_t b0 = data[offset];
        uint32_t b1 = data[offset + 1U];
        uint32_t b2 = data[offset + 2U];
        uint32_t b3 = data[offset + 3U];

        /* Per J1939-73, 0xFF/0xFF/0xFF/0xFF or all-zero padding indicates no fault */
        if ((b0 == 0xFFU && b1 == 0xFFU && b2 == 0xFFU) ||
            (b0 == 0x00U && b1 == 0x00U && (b2 & 0xE0U) == 0x00U && (b2 & 0x1FU) == 0x00U)) {
            continue;
        }

        uint32_t spn = b0 | (b1 << 8) | ((b2 & 0xE0U) << 11);
        uint8_t fmi = (uint8_t)(b2 & 0x1FU);
        uint8_t oc = (uint8_t)(b3 & 0x7FU);

        if (out->dtc_count < J1939_MAX_DTCS) {
            out->dtcs[out->dtc_count].spn = spn;
            out->dtcs[out->dtc_count].fmi = fmi;
            out->dtcs[out->dtc_count].occurrence_count = oc;
            out->dtc_count++;
        } else {
            out->dtc_truncated = true;
        }
    }
}

bool j1939_decode_payload(const j1939_id_info_t *id_info,
                          const uint8_t *data,
                          size_t len,
                          j1939_decoded_frame_t *out) {
    if (!id_info || !data || !out) {
        return false;
    }

    memset(out, 0, sizeof(*out));
    out->id_info = *id_info;
    out->rpm_status = J1939_SIG_NOT_AVAILABLE;
    out->coolant_status = J1939_SIG_NOT_AVAILABLE;

    switch (id_info->pgn) {
        case J1939_PGN_EEC1:
            if (len < 8U) {
                return false;
            }
            out->rpm_status = decode_u16_le_signal(data[3], data[4], 0.125, 0.0, &out->engine_rpm);
            return true;

        case J1939_PGN_ENGINE_TEMP_1:
            if (len < 8U) {
                return false;
            }
            out->coolant_status = decode_u8_signal(data[0], 1.0, -40.0, &out->coolant_temp_c);
            return true;

        case J1939_PGN_DM1:
            parse_dm1_dtcs(data, len, out);
            return true;

        default:
            return true;
    }
}

bool j1939_decode_frame(uint32_t can_id_29bit,
                        const uint8_t *data,
                        size_t dlc,
                        j1939_decoded_frame_t *out) {
    if (!data || !out || dlc < 8U || dlc > 8U) {
        return false;
    }
    j1939_id_info_t info = j1939_decode_id(can_id_29bit);
    return j1939_decode_payload(&info, data, dlc, out);
}

void j1939_bam_init(j1939_bam_ctx_t *ctx) {
    if (ctx) {
        memset(ctx, 0, sizeof(*ctx));
    }
}

bool j1939_bam_feed(j1939_bam_ctx_t *ctx,
                    uint32_t can_id_29bit,
                    const uint8_t *data,
                    size_t dlc,
                    uint32_t *out_pgn,
                    uint8_t *out_sa,
                    uint8_t *out_msg,
                    size_t msg_cap,
                    size_t *out_len) {
    if (!ctx || !data || dlc != 8U || !out_pgn || !out_sa || !out_msg || !out_len) {
        return false;
    }

    j1939_id_info_t info = j1939_decode_id(can_id_29bit);

    if (info.pgn == J1939_PGN_TP_CM) {
        uint8_t ctrl = data[0];
        if (ctrl != J1939_BAM_CONTROL_BYTE) {
            return false;
        }

        uint16_t msg_size = (uint16_t)data[1] | ((uint16_t)data[2] << 8);
        uint8_t num_packets = data[3];
        uint32_t pgn = (uint32_t)data[5] | ((uint32_t)data[6] << 8) | ((uint32_t)data[7] << 16);

        if (msg_size == 0U || msg_size > J1939_MAX_BAM_PAYLOAD || num_packets == 0U) {
            j1939_bam_init(ctx);
            return false;
        }

        j1939_bam_init(ctx);
        ctx->active = true;
        ctx->source_addr = info.source_addr;
        ctx->target_pgn = pgn;
        ctx->total_bytes = msg_size;
        ctx->total_packets = num_packets;
        ctx->next_seq_num = 1U;
        return false;
    }

    if (info.pgn == J1939_PGN_TP_DT) {
        if (!ctx->active || info.source_addr != ctx->source_addr) {
            return false;
        }

        uint8_t seq = data[0];
        if (seq != ctx->next_seq_num || seq > ctx->total_packets) {
            /* Sequence mismatch: abort session cleanly */
            j1939_bam_init(ctx);
            return false;
        }

        for (size_t i = 1U; i < 8U && ctx->bytes_received < ctx->total_bytes; i++) {
            ctx->buf[ctx->bytes_received++] = data[i];
        }
        ctx->next_seq_num++;

        if (ctx->bytes_received >= ctx->total_bytes) {
            size_t copy_len = ctx->total_bytes;
            if (copy_len > msg_cap) {
                copy_len = msg_cap;
            }
            memcpy(out_msg, ctx->buf, copy_len);
            *out_len = copy_len;
            *out_pgn = ctx->target_pgn;
            *out_sa = ctx->source_addr;
            j1939_bam_init(ctx);
            return true;
        }
    }

    return false;
}
