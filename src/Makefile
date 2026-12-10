.SUFFIXES: .C $(SUFFIXES)

STATIC_LIB		= ../rita_lib/static/librita.a
SHARED_LIB    = ../rita_lib/shared/librita.so
WASM_DIR      = ../rita_lib/wasm
WASM_JS       = $(WASM_DIR)/librita.mjs
WASM_WASM     = $(WASM_DIR)/librita.wasm
WASM_EM_CACHE = $(WASM_DIR)/.emcache
PYTHON_DIR    = ../rita_lib/python
PYTHON_LIB    = $(PYTHON_DIR)/librita.so
PYTHON_MODULE = $(PYTHON_DIR)/rita.py
PYTHON_PROTOCOL = $(PYTHON_DIR)/rita_protocol.py

CXX		= g++
EMCC    = emcc
CXXINCLUDE	= -I../include

CXXLIBS		= -lstdc++


## GENERAL COMPILER FLAGS
STANDARD	    = -std=c++2a
POSITION_INDEPENDENT = -fPIC

# OPTIMIZATION
# Optimized by default (-O2), with debug info and the debug-only guards (no NDEBUG) kept: an -O0 build made a host
# wait seconds for ritaEnvStart (the lexer runs once per individual). `make OPTIMIZE=0` builds without optimization
# for a debugger; coverage builds are never optimized. A change of either rebuilds every object (see BUILD_MODE).
OPTIMIZE ?= 1
OPTIMIZATION_FLAGS = $(if $(or $(filter 0,$(OPTIMIZE)),$(filter 1,$(COVERAGE))),-O0,-O2)
DEBUG           = -g
#ADDRESS_SANITIZER = -fsanitize=address
ENABLE_WARNINGS ?= 0
WARNING_FLAGS = $(if $(filter 1,$(ENABLE_WARNINGS)),-Wall -Wextra -Wpedantic,)
SANITIZERS ?=
SANITIZER_FLAGS = $(if $(SANITIZERS),-fsanitize=$(SANITIZERS),)
SANITIZER_LDFLAGS = $(if $(SANITIZERS),-fsanitize=$(SANITIZERS),)

# ENGINE SELECTION
# Runtime via EVO_ENGINE env var (default: FFNet). Both engines are compiled.

# Coverage flags (disabled by default, enable via make COVERAGE=1)
COVERAGE_ENABLED := $(filter 1,$(COVERAGE))
COVERAGE_FLAGS = $(if $(COVERAGE_ENABLED),--coverage,)
CXXFLAGS	= $(ADDRESS_SANITIZER) $(SANITIZER_FLAGS) $(WARNING_FLAGS) $(DEBUG) $(OPTIMIZATION_FLAGS) $(STANDARD) $(POSITION_INDEPENDENT) $(COVERAGE_FLAGS) -MMD -MP
BUILD_STATE_DIR ?= $(if $(TMPDIR),$(TMPDIR),/tmp)/rita_build_state
BUILD_MODE_FILE = $(BUILD_STATE_DIR)/src.mode
BUILD_MODE = $(if $(COVERAGE_ENABLED),coverage,standard)-warn$(ENABLE_WARNINGS)-san$(SANITIZERS)$(OPTIMIZATION_FLAGS)

SRCS 	:= $(shell find . -name "*.cpp" ! -name "test_*.cpp")
WASM_DEPS := $(SRCS) $(MAKEFILE_LIST)

WASM_INSTRUMENTATION_EXPORTS :=
ifeq ($(findstring -DNDEBUG,$(CXXFLAGS)),)
WASM_INSTRUMENTATION_EXPORTS = ,"_ritaEnvGetEvoProgSnapshotArray","_ritaEnvGetEvoProgTraceArray"
endif
WASM_EXPORTED_FUNCTIONS = '["_ritaEnvStart","_ritaEnvStartWithConfig","_ritaEnvStartFromFile","_ritaEnvStartFromFileWithConfig","_ritaEnvConfigInitDefaults","_ritaEnvConfigLoadFromEnv","_ritaEnvSetEvoEngine","_ritaEnvFinish","_ritaEnvRun","_ritaEnvSetNumber","_ritaEnvSetChar","_ritaEnvSetNumberArray","_ritaEnvSetCharArray","_ritaEnvSetAnonNumberArray","_ritaEnvSetAnonCharArray","_ritaEnvGetNumber","_ritaEnvGetChar","_ritaEnvGetNumberArray","_ritaEnvGetCharArray","_ritaEnvGetOutputSize","_ritaEnvGetPopulationSize","_ritaEnvGetCurrentIndividual","_ritaEnvGetLastExecutedIndividual","_ritaEnvGetBestRunOutput","_ritaEnvGetBestRunScore","_ritaEnvGetLastRunScore","_ritaEnvOutputReady","_ritaEnvNextGeneration"$(WASM_INSTRUMENTATION_EXPORTS),"_malloc","_free"]'
WASM_RUNTIME_METHODS = '["ccall","cwrap","HEAP32","HEAPF64","HEAPU8"]'
WASM_FLAGS = -O3 $(STANDARD) $(CXXINCLUDE) -s EXPORT_ES6=1 -s MODULARIZE=1 -s EXPORT_NAME="Rita" -s ENVIRONMENT=web -s ALLOW_MEMORY_GROWTH=1 -s EXPORTED_FUNCTIONS=$(WASM_EXPORTED_FUNCTIONS) -s EXPORTED_RUNTIME_METHODS=$(WASM_RUNTIME_METHODS) -s FORCE_FILESYSTEM=1
WASM_AVAILABLE := $(shell command -v $(EMCC) >/dev/null 2>&1 && echo yes || echo no)
WASM_SKIP = $(WASM_DIR)/.wasm_skip

OBJS		= $(SRCS:.cpp=.o)
.cpp.o:
	$(CXX) -c $(CXXFLAGS) $(CXXINCLUDE) $< -o $@
DEPS 	:= $(OBJS:.o=.d)

PREV_BUILD_MODE := $(shell mkdir -p "$(BUILD_STATE_DIR)" && cat "$(BUILD_MODE_FILE)" 2>/dev/null)
ifneq ($(PREV_BUILD_MODE),$(BUILD_MODE))
$(shell rm -f $(OBJS) $(DEPS))
$(shell mkdir -p "$(BUILD_STATE_DIR)" && printf "%s\n" "$(BUILD_MODE)" > "$(BUILD_MODE_FILE)")
endif

.PHONY: all librita static web-static python
all:	$(SHARED_LIB) $(STATIC_LIB) wasm python

# For coverage, only build static library
ifeq ($(COVERAGE),1)
librita: $(STATIC_LIB)
else
librita: $(SHARED_LIB) $(STATIC_LIB)
endif

# Native static library only, incremental: an up-to-date archive is left alone, so anything that links it is not
# relinked by a build that changed nothing. The archive depends on the objects alone; the objects depend on their
# sources and headers through the .d files, and a switch of build mode deletes them, which makes them newer than the
# archive. Nothing here needs the archive to be rewritten on every run.
static: $(STATIC_LIB)

$(STATIC_LIB): $(OBJS)
	mkdir -p $(dir $@)
	rm -f $@
	ar rcs $@ $(filter %.o,$^)

$(SHARED_LIB):	$(OBJS)
	$(CXX) $(OBJS) -shared -o $(SHARED_LIB) $(CXXLIBS) $(SANITIZER_LDFLAGS) $(if $(COVERAGE_ENABLED),-lgcov,)

ifneq ($(WASM_AVAILABLE),yes)
wasm: $(WASM_SKIP)

$(WASM_SKIP):
	@echo "emcc not found. Skipping wasm build."
	@mkdir -p $(WASM_DIR)
	@touch $(WASM_SKIP)
else
wasm: $(WASM_JS) $(WASM_WASM)

$(WASM_JS): $(WASM_DEPS)
	mkdir -p $(WASM_DIR)
	FROZEN_CACHE=0 $(EMCC) $(SRCS) $(WASM_FLAGS) -o $(WASM_JS)

$(WASM_WASM): $(WASM_JS)
endif

# Browser static library, linkable by the engine's Emscripten build. The sources are compiled with the flags that build
# uses (-pthread and -sNO_DISABLE_EXCEPTION_CATCHING, C++20), into objects of their own so they never mix with the native
# .o files, and archived with emar. Incremental like the native archive. NDEBUG is set: the browser build is a release.
WEB_STATIC_LIB   = $(WASM_DIR)/librita_web.a
WEB_OBJ_DIR      = $(WASM_DIR)/obj
WEB_OBJS         = $(patsubst ./%.cpp,$(WEB_OBJ_DIR)/%.o,$(SRCS))
WEB_STATIC_FLAGS = -O3 -DNDEBUG $(STANDARD) $(CXXINCLUDE) -pthread -sNO_DISABLE_EXCEPTION_CATCHING -MMD -MP
EMAR             = emar
WEB_STATIC_AVAILABLE := $(shell command -v $(EMCC) >/dev/null 2>&1 && echo yes || echo no)

ifneq ($(WEB_STATIC_AVAILABLE),yes)
web-static:
	@echo "emcc not found. Skipping web static library build."
else
web-static: $(WEB_STATIC_LIB)

$(WEB_OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(EMCC) -c $(WEB_STATIC_FLAGS) $< -o $@

$(WEB_STATIC_LIB): $(WEB_OBJS)
	@mkdir -p $(dir $@)
	rm -f $@
	$(EMAR) rcs $@ $(WEB_OBJS)

-include $(WEB_OBJS:.o=.d)
endif

python: $(SHARED_LIB) ../python/rita.py ../python/rita_protocol.py
	mkdir -p $(PYTHON_DIR)
	cp $(SHARED_LIB) $(PYTHON_LIB)
	cp ../python/rita.py $(PYTHON_MODULE)
	cp ../python/rita_protocol.py $(PYTHON_PROTOCOL)

.PHONY: clean
clean:
	rm -f $(STATIC_LIB) $(SHARED_LIB) $(OBJS) $(WASM_JS) $(WASM_WASM) $(WASM_SKIP) $(BUILD_MODE_FILE) *core *bak *~
	rm -f .build_mode .build_mode_standard .build_mode_coverage
	rm -rf $(WASM_EM_CACHE) $(WEB_OBJ_DIR) $(WEB_STATIC_LIB)
	rm -f $(PYTHON_LIB) $(PYTHON_MODULE) $(PYTHON_PROTOCOL)

.PHONY: depend
depend:
	makedepend $(CXXINCLUDE) $(SRCS)

-include $(DEPS)

# DO NOT DELETE

./geneticDrive/evolver.o: ../include/definitions.hh ../include/ffNet.hh
./geneticDrive/evolver.o: ../include/range.hh ../include/interfaceVariable.hh
./geneticDrive/evolver.o: ../include/langDefs.hh
./geneticDrive/evolver.o: ../include/interfaceManager.hh
./geneticDrive/evolver.o: ../include/expressionNode.hh
./geneticDrive/evolver.o: ../include/clauseNode.hh ../include/ruleNode.hh
./geneticDrive/evolver.o: ../include/evaluator.hh ../include/evolver.hh
./geneticDrive/evaluator.o: ../include/clauseNode.hh
./geneticDrive/evaluator.o: ../include/definitions.hh
./geneticDrive/evaluator.o: ../include/expressionNode.hh
./geneticDrive/evaluator.o: ../include/interfaceVariable.hh
./geneticDrive/evaluator.o: ../include/langDefs.hh ../include/range.hh
./geneticDrive/evaluator.o: ../include/evaluator.hh
./geneticDrive/evaluator.o: ../include/interfaceManager.hh
./geneticDrive/evaluator.o: ../include/ruleNode.hh ../include/lexer.hh
./geneticDrive/evaluator.o: ../include/parser.hh
./geneticDrive/engine/ffNet/ffNet.o: ../include/definitions.hh
./geneticDrive/engine/ffNet/ffNet.o: ../include/ffNet.hh
./geneticDrive/engine/evoProg/evoProg.o: ../include/definitions.hh
./geneticDrive/engine/evoProg/evoProg.o: ../include/instruction.hh
./geneticDrive/engine/evoProg/evoProg.o: ../include/evoProg.hh
./geneticDrive/engine/evoProg/instruction.o: ../include/definitions.hh
./geneticDrive/engine/evoProg/instruction.o: ../include/instruction.hh
./language/expressionNode.o: ../include/definitions.hh ../include/range.hh
./language/expressionNode.o: ../include/interfaceVariable.hh
./language/expressionNode.o: ../include/langDefs.hh
./language/expressionNode.o: ../include/interfaceManager.hh
./language/expressionNode.o: ../include/expressionNode.hh
./language/expressionNode.o: ../include/clauseNode.hh
./language/range.o: ../include/definitions.hh ../include/range.hh
./language/ruleNode.o: ../include/definitions.hh ../include/range.hh
./language/ruleNode.o: ../include/interfaceVariable.hh ../include/langDefs.hh
./language/ruleNode.o: ../include/interfaceManager.hh
./language/ruleNode.o: ../include/expressionNode.hh ../include/clauseNode.hh
./language/ruleNode.o: ../include/ruleNode.hh
./language/lexer.o: ../include/lexer.hh
./language/clauseNode.o: ../include/definitions.hh ../include/range.hh
./language/clauseNode.o: ../include/interfaceVariable.hh
./language/clauseNode.o: ../include/langDefs.hh
./language/clauseNode.o: ../include/interfaceManager.hh
./language/clauseNode.o: ../include/expressionNode.hh
./language/clauseNode.o: ../include/clauseNode.hh
./language/parser.o: ../include/clauseNode.hh ../include/definitions.hh
./language/parser.o: ../include/expressionNode.hh
./language/parser.o: ../include/interfaceVariable.hh ../include/langDefs.hh
./language/parser.o: ../include/range.hh
./language/parser.o: ../include/evaluator.hh ../include/interfaceManager.hh
./language/parser.o: ../include/ruleNode.hh ../include/lexer.hh
./language/parser.o: ../include/parser.hh
./hostInterface/interfaceManager.o: ../include/definitions.hh
./hostInterface/interfaceManager.o: ../include/range.hh
./hostInterface/interfaceManager.o: ../include/interfaceVariable.hh
./hostInterface/interfaceManager.o: ../include/langDefs.hh
./hostInterface/interfaceManager.o: ../include/interfaceManager.hh
./hostInterface/ritaEnv.o: ../include/clauseNode.hh ../include/definitions.hh
./hostInterface/ritaEnv.o: ../include/expressionNode.hh
./hostInterface/ritaEnv.o: ../include/interfaceVariable.hh
./hostInterface/ritaEnv.o: ../include/langDefs.hh ../include/range.hh
./hostInterface/ritaEnv.o: ../include/evaluator.hh
./hostInterface/ritaEnv.o: ../include/interfaceManager.hh
./hostInterface/ritaEnv.o: ../include/ruleNode.hh ../include/evolver.hh
./hostInterface/ritaEnv.o: ../include/ffNet.hh ../include/ritaEnv.h
./hostInterface/interfaceVariable.o: ../include/definitions.hh
./hostInterface/interfaceVariable.o: ../include/range.hh
./hostInterface/interfaceVariable.o: ../include/interfaceVariable.hh
./hostInterface/interfaceVariable.o: ../include/langDefs.hh
