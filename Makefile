CC      ?= cc
CFLAGS  ?= -std=c11 -Wall -Wextra -O2

taskflow: main.c
	$(CC) $(CFLAGS) -o taskflow main.c

test: taskflow
	sh tests/run_tests.sh

clean:
	rm -f taskflow

.PHONY: test clean
