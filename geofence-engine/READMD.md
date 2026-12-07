# geofence-engine

Deterministic C11 geofence and stationary-state evaluation engine for embedded telematics hardware.

## Features
- **Haversine Distance (`geofence_haversine_m`):** Great-circle distance in meters using Earth radius `6,371,000 m` with finite-value and coordinate-range validation.
- **Hysteresis & Debounce (`geofence_update`):** Separates entry (`radius_m - hysteresis_m`) and exit (`radius_m + hysteresis_m`) thresholds and requires `debounce_samples` consecutive fixes before emitting `ENTER` or `EXIT` events.
- **Stationary Detection:** Tracks speed and positional drift over a time window (`stationary_window_ms`) to classify `MOVING` vs. `STATIONARY` state.

## Build and Test
```bash
gcc -Wall -Wextra -Werror -std=c11 -O2 -c geofence.c -o geofence.o
gcc -Wall -Wextra -Werror -std=c11 -O2 geofence.o test_geofence.c -o test_geofence.exe -lm
./test_geofence.exe
