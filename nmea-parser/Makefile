CC ?= gcc
CFLAGS ?= -Wall -Wextra -Werror -std=c11 -O2

.PHONY: all nmea test clean

all: test

nmea: nmea.o

nmea.o: nmea.c nmea.h
	$(CC) $(CFLAGS) -c nmea.c -o nmea.o

test: nmea.o test_nmea.c
	$(CC) $(CFLAGS) nmea.o test_nmea.c -o test_nmea -lm
	./test_nmea

clean:
	rm -f nmea.o test_nmea test_nmea.exe
