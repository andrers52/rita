.SUFFIXES: .C $(SUFFIXES)

CXX		= c++
STANDARD = -std=c++2a
COVERAGE ?= 1
COVERAGE_ENABLED := $(filter 1,$(COVERAGE))
BUILD_STATE_DIR ?= $(if $(TMPDIR),$(TMPDIR),/tmp)/rita_build_state
BUILD_MODE_FILE = $(BUILD_STATE_DIR)/tests.mode
BUILD_MODE = $(if $(COVERAGE_ENABLED),coverage,standard)-warn$(ENABLE_WARNINGS)-san$(SANITIZERS)

CXXINCLUDE	= -I../../include -I../include


CXXLIBS_Linux	= -L../../rita_lib/static -lrita -lm
# For coverage, link directly with static lib
CXXLIBS_Coverage = ../../rita_lib/static/librita.a -lm
CXXLIBS		= $(if $(COVERAGE_ENABLED),$(CXXLIBS_Coverage),$(LINK____LINK_STYLE___) $(CXXLIBS_Linux))

GCC_NO_BUG_FLAGS  = -fno-stack-protector
ENABLE_WARNINGS ?= 0
WARNING_FLAGS = $(if $(filter 1,$(ENABLE_WARNINGS)),-Wall -Wextra -Wpedantic,)
SANITIZERS ?=
SANITIZER_FLAGS = $(if $(SANITIZERS),-fsanitize=$(SANITIZERS),)
SANITIZER_LDFLAGS = $(if $(SANITIZERS),-fsanitize=$(SANITIZERS),)

CXXFLAGS	= $(STANDARD) -g $(GCC_NO_BUG_FLAGS) $(SANITIZER_FLAGS) $(WARNING_FLAGS) -MMD -MP

# Coverage flags
COVERAGE_FLAGS	= $(if $(COVERAGE_ENABLED),--coverage,)
COVERAGE_LDFLAGS = $(if $(COVERAGE_ENABLED),--coverage,)
COVERAGE_TARGET = coverage.info
COVERAGE_REPORT = coverage_report
LCOV_BRANCH_RC = --rc lcov_branch_coverage=1 --rc branch_coverage=1
COVERAGE_MIN_LINES ?= 80
COVERAGE_MIN_BRANCHES ?= 35

SRCS 	:= $(shell find . -name "*.cpp") $(shell find ../../src -name "test_*.cpp")
OBJS		= $(SRCS:.cpp=.o)
.cpp.o:
	$(CXX) -c $(CXXFLAGS) $(COVERAGE_FLAGS) $(CXXINCLUDE) $< -o $@
DEPS 	:= $(OBJS:.o=.d)

PREV_BUILD_MODE := $(shell mkdir -p "$(BUILD_STATE_DIR)" && cat "$(BUILD_MODE_FILE)" 2>/dev/null)
ifneq ($(PREV_BUILD_MODE),$(BUILD_MODE))
$(shell rm -f $(OBJS) $(DEPS))
$(shell mkdir -p "$(BUILD_STATE_DIR)" && printf "%s\n" "$(BUILD_MODE)" > "$(BUILD_MODE_FILE)")
endif

TARGET		= ritaTests

RITA_LIB	= ../../rita_lib/static/librita.a

.PHONY: librita
librita:
	$(MAKE) -C ../../src librita COVERAGE=$(COVERAGE) ENABLE_WARNINGS=$(ENABLE_WARNINGS) SANITIZERS=$(SANITIZERS)

$(TARGET):	$(OBJS) librita
	$(CXX) -o $@ $(OBJS) $(CXXLIBS) $(COVERAGE_LDFLAGS) $(SANITIZER_LDFLAGS)

.PHONY: tests test perf-test coverage coverage-check clean-coverage clean-gcda warn-test asan-test ubsan-test
tests test: $(TARGET)
	@status=0; \
	./$(TARGET) --test-case-exclude="*[perf]*" || status=$$?; \
	$(MAKE) clean-gcda; \
	exit $$status

perf-test: $(TARGET)
	@status=0; \
	./$(TARGET) --test-case="*[perf]*" || status=$$?; \
	$(MAKE) clean-gcda; \
	exit $$status

warn-test:
	$(MAKE) clean
	$(MAKE) ENABLE_WARNINGS=1 COVERAGE=0 test

asan-test:
	$(MAKE) clean
	$(MAKE) SANITIZERS=address,undefined COVERAGE=0 test

ubsan-test:
	$(MAKE) clean
	$(MAKE) SANITIZERS=undefined COVERAGE=0 test

coverage: COVERAGE := 1
coverage:
	$(MAKE) -C ../../src clean
	$(MAKE) clean
	$(MAKE) clean-coverage
	$(MAKE) COVERAGE=1 $(TARGET)
	./$(TARGET) --test-case-exclude="*[perf]*"
	lcov --capture --directory ../../src --directory . --output-file $(COVERAGE_TARGET) $(LCOV_BRANCH_RC) --ignore-errors inconsistent,deprecated,unsupported,format,category,path
	lcov --remove $(COVERAGE_TARGET) '/usr/*' '*/tests/*' '*/doctest.h' --output-file $(COVERAGE_TARGET) $(LCOV_BRANCH_RC) --ignore-errors inconsistent,deprecated,unsupported,format,category,path
	genhtml $(COVERAGE_TARGET) --output-directory $(COVERAGE_REPORT) --branch-coverage --legend --ignore-errors inconsistent,deprecated,unsupported,format,category,path
	$(MAKE) clean-gcda
	@echo ""
	@echo "Coverage report generated in $(COVERAGE_REPORT)/index.html"
	@echo "You can view it with: open $(COVERAGE_REPORT)/index.html"

coverage-check: coverage
	@summary="$$(lcov --summary $(COVERAGE_TARGET) $(LCOV_BRANCH_RC) --ignore-errors inconsistent,deprecated,unsupported,format,category,path,corrupt)"; \
	line_pct="$$(printf '%s\n' "$$summary" | awk '/lines[.]+:/ { gsub(/%/, "", $$2); print $$2; exit }')"; \
	branch_pct="$$(printf '%s\n' "$$summary" | awk '/branches[.]+:/ { gsub(/%/, "", $$2); print $$2; exit }')"; \
	if [ -z "$$line_pct" ]; then \
		echo "Unable to parse line coverage percentage from lcov summary."; \
		exit 1; \
	fi; \
	if [ -z "$$branch_pct" ]; then \
		echo "Branch coverage was not reported. Ensure lcov/genhtml supports branch capture."; \
		exit 1; \
	fi; \
	echo "Line coverage: $$line_pct% (minimum $(COVERAGE_MIN_LINES)%)"; \
	echo "Branch coverage: $$branch_pct% (minimum $(COVERAGE_MIN_BRANCHES)%)"; \
	awk -v value="$$line_pct" -v minimum="$(COVERAGE_MIN_LINES)" 'BEGIN { exit ((value + 0.0) >= (minimum + 0.0) ? 0 : 1) }' || { echo "Line coverage threshold not met."; exit 1; }; \
	awk -v value="$$branch_pct" -v minimum="$(COVERAGE_MIN_BRANCHES)" 'BEGIN { exit ((value + 0.0) >= (minimum + 0.0) ? 0 : 1) }' || { echo "Branch coverage threshold not met."; exit 1; }

clean-gcda:
	find ../../src -name "*.gcda" -delete
	find . -name "*.gcda" -delete
	find ../../src -name "*.gcno" -delete
	find . -name "*.gcno" -delete

clean-coverage:
	rm -f $(COVERAGE_TARGET)
	rm -rf $(COVERAGE_REPORT)
	$(MAKE) clean-gcda

.PHONY: help
help:
	@echo "Targets:"
	@echo "  all    - build $(TARGET)"
	@echo "  test   - build and run $(TARGET) excluding perf tests"
	@echo "  tests  - build and run $(TARGET) excluding perf tests"
	@echo "  perf-test - run perf-only tests"
	@echo "  warn-test - build and run tests with stronger warning flags"
	@echo "  asan-test - build and run tests with address+undefined sanitizers"
	@echo "  ubsan-test - build and run tests with undefined-behavior sanitizer"
	@echo "  coverage - build, run tests, and generate coverage report"
	@echo "  coverage-check - run coverage target and fail if thresholds are not met"
	@echo "  clean  - remove build artifacts"
	@echo "  clean-gcda - remove coverage artifacts (*.gcda, *.gcno)"
	@echo "  clean-coverage - remove coverage data"
	@echo "  clean-all - remove all build artifacts and coverage data"
	@echo "  depend - generate dependencies"

.PHONY: clean clean-all
clean:
	rm -f $(TARGET) $(OBJS) $(BUILD_MODE_FILE) *core *bak *~
	rm -f .build_mode .build_mode_standard .build_mode_coverage

clean-all: clean clean-coverage

.PHONY: depend
depend:
	makedepend $(CXXINCLUDE) $(SRCS)

-include $(DEPS)
