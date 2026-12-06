# SAE J1939 Frame Decoder & BAM Reassembler (C)

A zero-allocation C11 decoder for 29-bit SAE J1939 CAN frames, signal validity states, active `DM1` DTCs, and multi-packet Broadcast Announce Message (`BAM`: `TP.CM` / `TP.DT`) reassembly.

## Design Highlights
- **PDU1 vs. PDU2 Addressing:** Distinguishes peer-to-peer (`PF < 240`, destination in `PS`) from broadcast/group frames (`PF >= 240`).
- **Signal Status Classification:** Separates valid decoded values from J1939 `Error` (`0xFE` / `0xFE00..0xFEFF`) and `Not Available` (`0xFF` / `0xFF00..0xFFFF`) sentinels.
- **Multi-Packet BAM Assembly:** Reassembles multi-frame `DM1` (and other multi-packet PGNs) into a bounded static buffer with sequence-number checks.

## Build & Test

```bash
make test
