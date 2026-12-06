CC ?= gcc
CFLAGS ?= -Wall -Wextra -Werror -std=c11 -O2
LDLIBS ?= -lm

OBJS := j1939.o
TARGET := j1939
TEST_BIN := test_j1939

all: $(TARGET) $(TEST_BIN)

# Builds the complete project (object/static library + test binary)
j1939: $(OBJS) $(TEST_BIN)

libj1939.a: $(OBJS)
	ar rcs $@ $^

$(TEST_BIN): $(OBJS) test_j1939.c j1939.h
	$(CC) $(CFLAGS) $(OBJS) test_j1939.c -o $@ $(LDLIBS)

%.o: %.c j1939.h
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	rm -f $(OBJS) libj1939.a $(TEST_BIN)

.PHONY: all j1939 test clean