# power-state-mgr

Deterministic C11 power-management state machine for telematics gateways with inactivity timers, sleep dwell protection, wake sources, and battery brownout hysteresis.

## Features
- **Power Modes:** `ACTIVE`, `IDLE`, `SLEEP`, and `CRITICAL_SHUTDOWN`.
- **Inactivity & Dwell Timers:** Transitions from `ACTIVE` to `IDLE` and `SLEEP` based on elapsed quiet time while enforcing `min_sleep_hold_ms` on non-critical wakes.
- **Battery Voltage Hysteresis:** Cuts down at `batt_shutdown_mv` and requires recovery to `batt_recover_mv` before leaving `CRITICAL_SHUTDOWN`.

## Build and Test
```bash
gcc -Wall -Wextra -Werror -std=c11 -O2 -c pwr_mgr.c -o pwr_mgr.o
gcc -Wall -Wextra -Werror -std=c11 -O2 pwr_mgr.o test_pwr_mgr.c -o test_pwr_mgr.exe
./test_pwr_mgr.exe
