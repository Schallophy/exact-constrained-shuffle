CXX ?= c++
CXXFLAGS ?= -O2 -std=c++20 -Wall -Wextra

all: ecs ecs_test ecsbench bigint_test

ecs: main.cpp ecs.cpp ecs.hpp bigint.hpp
	$(CXX) $(CXXFLAGS) -o $@ main.cpp ecs.cpp

ecs_test: ecs_test.cpp ecs.cpp ecs.hpp bigint.hpp
	$(CXX) $(CXXFLAGS) -o $@ ecs_test.cpp ecs.cpp

ecsbench: ecsbench.cpp ecs.cpp ecs.hpp bigint.hpp
	$(CXX) $(CXXFLAGS) -o $@ ecsbench.cpp ecs.cpp

bigint_test: bigint_test.cpp bigint.hpp
	$(CXX) $(CXXFLAGS) -o $@ bigint_test.cpp

clean:
	rm -f ecs ecs_test ecsbench bigint_test

.PHONY: all clean
