CC ?= gcc
CFLAGS ?= -Wall -Wextra -Werror -std=c11 -O2

.PHONY: all geofence test clean

all: test

geofence: geofence.o

geofence.o: geofence.c geofence.h
	$(CC) $(CFLAGS) -c geofence.c -o geofence.o

test: geofence.o test_geofence.c
	$(CC) $(CFLAGS) geofence.o test_geofence.c -o test_geofence -lm
	./test_geofence

clean:
	rm -f geofence.o test_geofence test_geofence.exe
