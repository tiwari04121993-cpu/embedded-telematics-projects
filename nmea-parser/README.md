# nmea-parser

Deterministic C11 NMEA 0183 sentence parser (`RMC` and `GGA`) with XOR checksum verification, `ddmm.mmmm` / `dddmm.mmmm` coordinate conversion, and fix validity checks.

## Features
- **Checksum & Framing Validation:** Verifies leading `$`, `*HH` hex checksum, and trailing `\r\n` without dynamic memory allocation.
- **Coordinate & Unit Conversion:** Converts NMEA degrees-and-minutes (`ddmm.mmmm` / `dddmm.mmmm`) with hemisphere sign handling to signed decimal degrees and converts knots to `m/s`.
- **Fix Validity & Metadata:** Extracts UTC time/date, RMC status (`A`/`V`), GGA fix quality, satellite count, HDOP, and altitude.

## Build and Test
```bash
gcc -Wall -Wextra -Werror -std=c11 -O2 -c nmea.c -o nmea.o
gcc -Wall -Wextra -Werror -std=c11 -O2 nmea.o test_nmea.c -o test_nmea.exe -lm
./test_nmea.exe
