.DEFAULT_GOAL := all

CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
LDLIBS ?= -lncurses
VERSION ?= dev
export VERSION

objects := build/main.o build/terminal.o build/game.o build/cli.o

.PHONY: all clean FORCE
all: build/brick-breaker

# Make 3.81 can miss timestamp changes within one second.
built_version := $(shell cat build/.version 2>/dev/null)
ifneq ($(VERSION),$(built_version))
build/version.hpp build/cli.o build/brick-breaker: FORCE
endif

build/brick-breaker: $(objects)
	$(CXX) $(LDFLAGS) -o $@ $(objects) $(LDLIBS)
	@printf '%s\n' "$$VERSION" > build/.version

build/%.o: src/%.cpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -Ibuild -std=c++17 -MMD -MP -c $< -o $@

build/cli.o: build/installer.hpp build/version.hpp

build/installer.hpp: install.sh | build
	{ printf '%s\n' 'constexpr char brickBreakerInstaller[] = R"bbinstaller('; \
	  cat install.sh; printf '%s\n' ')bbinstaller";'; } > $@.tmp
	mv $@.tmp $@

build/version.hpp: | build
	@printf '%s\n' "$$VERSION" | LC_ALL=C grep -Eq '^(dev|v[0-9]+\.[0-9]+\.[0-9]+)$$' || \
	    { printf '%s\n' 'VERSION must be dev or vMAJOR.MINOR.PATCH' >&2; exit 1; }
	@printf 'constexpr char brickBreakerVersion[] = "%s";\n' "$$VERSION" > $@.tmp
	@if cmp -s $@.tmp $@; then rm -f $@.tmp; else mv $@.tmp $@; fi

build:
	mkdir -p $@

clean:
	rm -rf build

-include $(objects:.o=.d)
