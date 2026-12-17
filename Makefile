# Convenience targets; each language directory also documents its own build.
.PHONY: all test test-python test-go test-c test-cpp cross-check bench assets clean

all:
	$(MAKE) -C c
	$(MAKE) -C cpp
	cd go && go build -o ecs ./cmd/ecs && go build -o ecsbench ./cmd/ecsbench

test: test-python test-go test-c test-cpp cross-check

test-python:
	cd python && python3 test_ecs.py

test-go:
	cd go && go vet ./... && go test ./...

test-c:
	$(MAKE) -C c ecs_test bigint_test
	cd c && ./ecs_test && ./bigint_test

test-cpp:
	$(MAKE) -C cpp ecs_test bigint_test
	cd cpp && ./ecs_test && ./bigint_test

cross-check: all
	cd go && python3 difftest.py
	cd c && python3 difftest.py
	cd cpp && python3 difftest.py
	cd cpp && python3 crosscheck.py
	cd c && python3 crosscheck.py

bench: all
	python3 bench/run_all.py

assets:
	python3 scripts/make_assets.py

clean:
	$(MAKE) -C c clean
	$(MAKE) -C cpp clean
	rm -f go/ecs go/ecsbench
