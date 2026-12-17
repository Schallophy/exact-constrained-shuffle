CC ?= cc
CFLAGS ?= -O3 -std=c11 -Wall -Wextra -pedantic

all: ecs ecs_test ecsbench bigint_test

ecs: main.c ecs.c ecs.h bigint.c bigint.h
	$(CC) $(CFLAGS) -o $@ main.c ecs.c bigint.c

ecs_test: ecs_test.c ecs.c ecs.h bigint.c bigint.h
	$(CC) $(CFLAGS) -o $@ ecs_test.c ecs.c bigint.c -lm

ecsbench: ecsbench.c ecs.c ecs.h bigint.c bigint.h
	$(CC) $(CFLAGS) -o $@ ecsbench.c ecs.c bigint.c

bigint_test: bigint_test.c bigint.c bigint.h
	$(CC) $(CFLAGS) -o $@ bigint_test.c bigint.c

clean:
	rm -f ecs ecs_test ecsbench bigint_test

.PHONY: all clean
