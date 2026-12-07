CC ?= gcc
CFLAGS ?= -Wall -Wextra -Werror -std=c11 -O2

.PHONY: all tqueue test clean

all: test

tqueue: tqueue.o

tqueue.o: tqueue.c tqueue.h
	$(CC) $(CFLAGS) -c tqueue.c -o tqueue.o

test: tqueue.o test_tqueue.c
	$(CC) $(CFLAGS) tqueue.o test_tqueue.c -o test_tqueue
	./test_tqueue

clean:
	rm -f tqueue.o test_tqueue test_tqueue.exe
