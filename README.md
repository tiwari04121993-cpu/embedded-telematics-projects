# Embedded Telematics & Firmware Modules

Five deterministic C11 modules designed for vehicle and asset telematics gateways, built with zero dynamic allocation and tested under `-Wall -Wextra -Werror -std=c11 -O2`.

## Modules Overview

| Module | Purpose | Key Capabilities |
| :--- | :--- | :--- |
| `j1939-decoder/` | SAE J1939 CAN frame decoder & BAM reassembler | 29-bit CAN ID extraction, payload decoding, multi-packet TP.CM/TP.DT BAM reassembly, DTC parsing |
| `geofence-engine/` | Multi-zone geofence & motion state evaluator | Haversine distance (`6,371,000 m`), entry/exit hysteresis & sample debounce, stationary-state detection |
| `telemetry-queue/` | Lock-free SPSC telemetry ring & batch buffer | Power-of-two ring buffer with C11 atomics, `DROP_OLDEST` and `DROP_NEWEST_LOW` policies, batch drain |
| `nmea-parser/` | NMEA 0183 GNSS sentence parser | XOR checksum verification, `RMC` and `GGA` parsing, `ddmm.mmmm` / `dddmm.mmmm` to decimal degrees, fix validation |
| `power-state-mgr/` | Gateway power & sleep/wake state machine | `ACTIVE`, `IDLE`, `SLEEP`, and `CRITICAL_SHUTDOWN` states, wake sources & hold timers, battery voltage hysteresis |

## Quick Build & Test (MSYS2 UCRT64 / GCC)

Run each module's unit test suite and remove build artifacts afterward:

cd /d/my-projects-repo

gcc -Wall -Wextra -Werror -std=c11 -O2 -c j1939-decoder/j1939.c -o j1939-decoder/j1939.o && \
gcc -Wall -Wextra -Werror -std=c11 -O2 j1939-decoder/j1939.o j1939-decoder/test_j1939.c -o j1939-decoder/test_j1939.exe -lm && \
./j1939-decoder/test_j1939.exe && \
rm -f j1939-decoder/j1939.o j1939-decoder/test_j1939.exe

gcc -Wall -Wextra -Werror -std=c11 -O2 -c geofence-engine/geofence.c -o geofence-engine/geofence.o && \
gcc -Wall -Wextra -Werror -std=c11 -O2 geofence-engine/geofence.o geofence-engine/test_geofence.c -o geofence-engine/test_geofence.exe -lm && \
./geofence-engine/test_geofence.exe && \
rm -f geofence-engine/geofence.o geofence-engine/test_geofence.exe

gcc -Wall -Wextra -Werror -std=c11 -O2 -c telemetry-queue/tqueue.c -o telemetry-queue/tqueue.o && \
gcc -Wall -Wextra -Werror -std=c11 -O2 telemetry-queue/tqueue.o telemetry-queue/test_tqueue.c -o telemetry-queue/test_tqueue.exe && \
./telemetry-queue/test_tqueue.exe && \
rm -f telemetry-queue/tqueue.o telemetry-queue/test_tqueue.exe

gcc -Wall -Wextra -Werror -std=c11 -O2 -c nmea-parser/nmea.c -o nmea-parser/nmea.o && \
gcc -Wall -Wextra -Werror -std=c11 -O2 nmea-parser/nmea.o nmea-parser/test_nmea.c -o nmea-parser/test_nmea.exe -lm && \
./nmea-parser/test_nmea.exe && \
rm -f nmea-parser/nmea.o nmea-parser/test_nmea.exe

gcc -Wall -Wextra -Werror -std=c11 -O2 -c power-state-mgr/pwr_mgr.c -o power-state-mgr/pwr_mgr.o && \
gcc -Wall -Wextra -Werror -std=c11 -O2 power-state-mgr/pwr_mgr.o power-state-mgr/test_pwr_mgr.c -o power-state-mgr/test_pwr_mgr.exe && \
./power-state-mgr/test_pwr_mgr.exe && \
rm -f power-state-mgr/pwr_mgr.o power-state-mgr/test_pwr_mgr.exe
