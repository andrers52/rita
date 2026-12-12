# set parallel execution with available processors
NPROC := $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
MAKEFLAGS += -j$(NPROC)

TARGETS 	= librita simpleFunc simpleFuncTiming simpleFuncDelayedCredit simpleFuncAsyncCredit learnMultiply scheduler ritaTests wasm python agentArenaPython #simpleFuncPython

TARGET : $(TARGETS)

# The Python packages the samples use go in a virtual environment inside the repository: no sudo, nothing outside it.
VENV ?= $(CURDIR)/.venv

.PHONY: setup
setup:
	@command -v g++ >/dev/null 2>&1 || { echo "setup: g++ is missing; install a C++ compiler with your system's package manager."; exit 1; }
	@command -v python3 >/dev/null 2>&1 || { echo "setup: python3 is missing; install it with your system's package manager."; exit 1; }
	@test -x $(VENV)/bin/python || python3 -m venv $(VENV) || { echo "setup: python3 cannot make a virtual environment; install its venv module (on Debian and Ubuntu, the python3-venv package)."; exit 1; }
	$(VENV)/bin/python -m pip install -r sample/agentArenaPython/requirements.txt
	@command -v emcc >/dev/null 2>&1 || echo "setup: emcc not found; the wasm targets will be skipped (install Emscripten to build them)."
	@echo "setup: done."

all: $(TARGETS)

librita:
	@(cd src ; make librita)

wasm:
	@(cd src ; make wasm)

python:
	@(cd src ; make python)

simpleFunc: librita
	@(cd sample/simpleFunc ; make)

simpleFuncTiming: librita
	@(cd sample/simpleFuncTiming ; make)

simpleFuncDelayedCredit: librita
	@(cd sample/simpleFuncDelayedCredit ; make)

simpleFuncAsyncCredit: librita
	@(cd sample/simpleFuncAsyncCredit ; make)

ritaTests:
	@(cd tests/src ; $(MAKE) COVERAGE=0)

.PHONY: test tests perf-test coverage coverage-check python warn-test asan-test ubsan-test
test tests:
	@(cd tests/src ; $(MAKE) COVERAGE=0 test)

perf-test:
	@(cd tests/src ; $(MAKE) COVERAGE=0 perf-test)

warn-test:
	@(cd tests/src ; $(MAKE) warn-test)

asan-test:
	@(cd tests/src ; $(MAKE) asan-test)

ubsan-test:
	@(cd tests/src ; $(MAKE) ubsan-test)

coverage:
	@(cd tests/src ; make coverage)

coverage-check:
	@(cd tests/src ; make coverage-check)

scheduler: librita
	@(cd sample/scheduler ; make)

# simpleFuncPython:
# 	@(cd sample/simpleFuncPython ; make)

agentArenaPython:
	@(cd sample/agentArenaPython ; make)

learnMultiply: librita
	@(cd sample/learnMultiply ; make)

# scheduler:
# 	@(cd sample/scheduler ; make)

.PHONY: clean
clean :
	@(cd src ; make clean)
	@(cd sample/simpleFunc ; make clean)
	@(cd sample/simpleFuncTiming ; make clean)
	@(cd sample/simpleFuncDelayedCredit ; make clean)
	@(cd sample/simpleFuncAsyncCredit ; make clean)
	@(cd sample/simpleFuncPython ; make clean)
	@(cd sample/agentArenaPython ; make clean)
	@(cd sample/scheduler ; make clean)
	@(cd tests/src ; make clean)
#	@(cd sample/simpleFuncPython ; make clean)
	@(cd sample/learnMultiply ; make clean)
#	@(cd sample/scheduler ; make clean)
	rm -f *core *bak *~ .DS_Store

.PHONY: help
help:
	@echo "Targets:"
	@echo "  setup      - check the compilers and install the samples' Python packages in .venv (run once, first)"
	@echo "  all        - build all targets"
	@echo "  librita    - build the core library"
	@echo "  wasm       - build wasm artifacts"
	@echo "  python     - build python artifacts in rita_lib/python"
	@echo "  ritaTests  - build tests (no run)"
	@echo "  simpleFuncTiming - build timing profiling sample"
	@echo "  test       - build and run tests"
	@echo "  tests      - build and run tests"
	@echo "  perf-test  - run performance-focused tests"
	@echo "  warn-test  - build and run tests with stronger warning flags"
	@echo "  asan-test  - build and run tests with address+undefined sanitizers"
	@echo "  ubsan-test - build and run tests with undefined-behavior sanitizer"
	@echo "  coverage   - generate HTML coverage report with branch data"
	@echo "  coverage-check - enforce coverage thresholds"
	@echo "  clean      - remove build artifacts"
