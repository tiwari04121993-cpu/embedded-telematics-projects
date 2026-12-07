CC ?= gcc
CFLAGS ?= -Wall -Wextra -Werror -std=c11 -O2

.PHONY: all pwr test clean

all: test

pwr: pwr_mgr.o

pwr_mgr.o: pwr_mgr.c pwr_mgr.h
	$(CC) $(CFLAGS) -c pwr_mgr.c -o pwr_mgr.o

test: pwr_mgr.o test_pwr_mgr.c
	$(CC) $(CFLAGS) pwr_mgr.o test_pwr_mgr.c -o test_pwr_mgr
	./test_pwr_mgr

clean:
	rm -f pwr_mgr.o test_pwr_mgr test_pwr_mgr.exe
