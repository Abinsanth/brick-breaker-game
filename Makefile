.DEFAULT_GOAL := all

CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
LDLIBS ?= -lncurses

objects := build/main.o build/terminal.o build/game.o

.PHONY: all clean
all: build/brick-breaker

build/brick-breaker: $(objects)
	$(CXX) $(LDFLAGS) -o $@ $(objects) $(LDLIBS)

build/%.o: src/%.cpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -MMD -MP -c $< -o $@

build:
	mkdir -p $@

clean:
	rm -rf build

-include $(objects:.o=.d)
