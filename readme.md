# Rita

Rita is an embedded evolutionary runtime plus a small rule language (`.rta`) for
"goal-first" adaptive behavior. The host application defines inputs/outputs,
runs full population steps, and feeds back credit so the population evolves its
mapping from inputs to outputs.

This repository includes:
- the core C/C++ runtime (`rita_lib`)
- two evolution engines (`FFNet` and `EvoProg`)
- C and Python bindings
- samples (C and Python)
- doctest-based unit tests

## Current highlights

Compared to earlier versions, the current codebase includes:
- runtime engine selection via env var and API override
- centralized typed runtime config (`ritaEnvConfig` / `RitaConfig`)
- explicit per-individual input/output contexts
- threaded full-population execution per `ritaEnvRun()` call
- manual generation boundaries (`ritaEnvNextGeneration`)
- EvoProg weighted buffer/mutation selection via env vars
- EvoProg debug snapshot and execution trace APIs (debug builds)
- richer language support: `real`/`int`/`bool`/`char`, arrays, `anon_context`,
  `contains()`, string/char literals, and fuzzy output scoring

## Build

### Prerequisites

- `make`
- a C++ compiler with C++20 support (`g++`/`clang++`)
- optional: `emcc` for wasm build
- optional: Python 3 + `pip` for Python samples

### Core targets

From the repository root:

```bash
make -C rita librita     # static/shared core libs
make -C rita tests       # build and run unit tests
make -C rita python      # copy python bindings to rita/rita_lib/python
make -C rita wasm        # build wasm artifacts (if emcc is available)
make -C rita/src static      # only the native static library, rebuilt only when a source changed
make -C rita/src web-static  # a static library for Emscripten hosts (emcc -pthread), in rita/rita_lib/wasm
```

The libraries are built optimized (`-O2`), with debug info and the debug-only checks kept. `make OPTIMIZE=0 ...`
builds without optimization for a debugger; coverage builds (`COVERAGE=1`, which `tests` uses) are never optimized.
Changing either rebuilds every object.

Artifacts are written under:
- `rita/rita_lib/static`
- `rita/rita_lib/shared`
- `rita/rita_lib/python`
- `rita/rita_lib/wasm` (when enabled)

## Run samples

### C sample (`simpleFunc`)

```bash
make -C rita librita
make -C rita/sample/simpleFunc
cd rita/sample/simpleFunc && ./simpleFunc
```

### C profiling sample (`simpleFuncTiming`)

```bash
make -C rita simpleFuncTiming
cd rita/sample/simpleFuncTiming && ./simpleFuncTiming
```

This sample enables execution timing via typed config and prints periodic
profiling lines to `stderr` with prefix `[RITA_EXEC_TIMING]`.

### Python arena sample (`agentArenaPython`)

```bash
make -C rita/sample/agentArenaPython run
```

The sample `Makefile` installs Python deps from
`rita/sample/agentArenaPython/requirements.txt`, builds Python bindings, and
runs `agentArena.py`.

## Host integration quickstart

### C API pattern

```c
#include <ritaEnv.h>

ritaEnvSetEvoEngine("EVOPROG");
ritaEnvPtr env = ritaEnvStartFromFile(1, "program.rta");

int population = ritaEnvGetPopulationSize(env);
for (int i = 0; i < population; ++i) {
  ritaEnvSetNumber(env, i, 0.0, "reward_input");
}

for (;;) {
  for (int i = 0; i < population; ++i) {
    ritaEnvSetNumber(env, i, /* next input for i */, "in");
  }

  ritaEnvRun(env);  /* executes all individuals once */

  for (int i = 0; i < population; ++i) {
    double out = ritaEnvGetNumber(env, i, "out");
    /* compute host-side reward and feed it back */
    ritaEnvSetNumber(env, i, /* reward for i */, "reward_input");
  }

  /* host decides generation boundary */
  // if (...) ritaEnvNextGeneration(env);
}

ritaEnvFinish(env);
```

### Python API pattern

```python
import rita

env = rita.ritaEnvStartFromFile(1, "program.rta")
population = rita.ritaEnvGetPopulationSize(env)

for i in range(population):
    rita.ritaEnvSetNumber(env, i, 1.0, "in")

rita.ritaEnvRun(env)  # executes all individuals once

for i in range(population):
    out = rita.ritaEnvGetNumber(env, i, "out")
```

### Python typed-config pattern

```python
import rita

cfg = rita.ritaEnvConfigInitDefaults()
cfg.populationSize = 24

env = rita.ritaEnvStartFromFileWithConfig(1, "program.rta", cfg)
population = rita.ritaEnvGetPopulationSize(env)
```

### C manual-config pattern

```c
#include <ritaEnv.h>

ritaEnvConfig cfg;
ritaEnvConfigInitDefaults(&cfg);     /* built-in defaults */
/* or: ritaEnvConfigLoadFromEnv(&cfg); */

cfg.engineSelection = RITA_ENGINE_EVOPROG;
cfg.execWorkers = 8;
cfg.populationSize = 24;
cfg.execTimingEnabled = true;
cfg.execTimingEvery = 50;
cfg.evoProgNumInstructions = 40;

ritaEnvPtr env = ritaEnvStartWithConfig(
    1,
    "program.rta",
    "",
    FILE_INPUT,
    &cfg);
```

## Rita language quick reference

The full description of the language is in the [language manual](docs/manual.md).

A Rita program has three sections:

```text
input
  state real
  tag char [8]
  anon_context real [4]
output
  action bool
rules
  state > 0.0 -> action >= 0.5 : 1
  contains(tag[0:3], "run") -> action >= 0.5 : 2
  dontcare -> increase(state) : 0.2
```

### Interface declarations

Supported declaration features:
- `<name> real`
- `<name> int`
- `<name> bool`
- `<name> char`
- arrays: `<name> <type> [N]`
- numeric ranges: `<name> real (min,max)` or `<name> int (min,max)`
- anonymous input context:
  - `anon_context real [N]`
  - `anon_context int [N]`
  - `anon_context bool [N]`
  - `anon_context char [N]`

Rules:
- `anon_context` is input-only
- ranges are allowed for `real` and `int`
- array size and indices must be non-negative integers

Numeric interface semantics:
- `real` is exposed unchanged as a double-precision value
- `int` is still stored internally as a double, but is rounded at the interface boundary
- `bool` is still stored internally as a double, but is coerced to `0.0` or `1.0` at the interface boundary using `value >= 0.5`
- output ranges are applied before the final `int` value is returned to the host
- `number` is still accepted as a compatibility alias for `real`
- `bool` may be used in comparisons, but arithmetic expressions and variance operators only accept `real` and `int`
- a comparison that involves `bool` requires both operands to be `bool`
- a bare `bool` clause is valid shorthand:
  - antecedent: `flag` means the clause matches when `flag` is true
  - consequent: `flag` means the clause receives credit when `flag` is true
  - negation works as expected: `!flag`
- bare `bool` clauses compose normally with other clauses through `&&` / `||`, for example:
  - `a && b > c -> out : 1`

### Rule format

```text
<antecedent_clause> -> <consequent_clause> : <credit>
```

Operators and clause features (current parser/runtime):
- comparisons: `==`, `>`, `<`, `>=`, `<=`
- logic: `!`, `&&`, `||`
- wildcard antecedent/consequent: `dontcare`
- variance consequents: `increase(x)`, `decrease(x)` (numeric scalar only: `real` or `int`)
- string/char support:
  - literals: `"text"`, `'A'`
  - equality via `==`
  - substring check via `contains(a, b)`
  - char-array slice/index: `name[i]`, `name[start:end]`

### Scoring semantics

- Antecedent uses binary logic to decide if a rule applies.
- Consequent uses fuzzy scoring to compute a credit factor.
- Rule contribution is:

```text
applied_credit = rule_credit * consequent_fuzzy_score
```

- Numeric comparison consequents return scores in `[0, 1]`.
- Variance consequents return scores in `[0, 1]` (reward-only).

### Range behavior

For ranged variables:
- input values are hard-clamped to `[min, max]`
- output values are monotonic soft-squashed into `[min, max]`

## Runtime execution model

Important runtime behavior:
- `ritaEnvRun()` executes exactly one full population step (all individuals).
- The execution phase is multi-threaded using a persistent worker pool.
- `ritaEnvGetCurrentIndividual()` is kept for compatibility and returns `0`
  in batch mode.
- `ritaEnvGetLastExecutedIndividual()` returns the last processed index from
  the most recent `ritaEnvRun()` (normally `population_size - 1`).
- Generations do not auto-advance; host must call `ritaEnvNextGeneration()`.
- `ritaEnvGetBestRunScore()` / `ritaEnvGetBestRunOutput()` refer to the last
  completed generation.

Typical host loop cadence is:
- run `MAX_EXEC_NUM` population steps
- call `ritaEnvNextGeneration()`

## Configuration (`ritalib`)

Core runtime env parsing is centralized in one typed config implementation:
- C++: `RitaConfig` (`rita/include/ritaConfig.hh`)
- C API struct: `ritaEnvConfig` (`rita/include/ritaConfig.h`)
- host startup APIs accept either env-derived or caller-provided config

### `.env` loading behavior

- `ritalib` reads `.env` from the current working directory on first
  `ritaEnvStart*()` call.
- format is `KEY=VALUE`; blank lines and `#` comments are ignored.
- existing process env vars win over `.env` (`setenv(..., overwrite=0)`).
- `.env` is loaded once per process.

### Core environment variables

#### Runtime execution

| Variable | Default | Values | Effect |
|---|---|---|---|
| `RITA_EXEC_WORKERS` | auto (`std::thread::hardware_concurrency()`, capped to population size, with fallback `1`) | positive integer (`> 0`) | Number of worker threads for population execution. Invalid/empty/`0` falls back to auto. Read during env-driven startup (`ritaEnvStart*()` without explicit config). |
| `RITA_POPULATION_SIZE` | `100` ceiling default | positive integer (`> 0`) | Active population size for env-driven startup. Invalid/empty/`0` falls back to the compile-time ceiling. |
| `RITA_EXEC_TIMING` | `0` | integer parsed as boolean (`0` = false, non-zero = true) | Enables phase timing logs for `Evolver::exec()` to `stderr`. |
| `RITA_EXEC_TIMING_EVERY` | `100` | positive integer (`> 0`) | Number of population steps per timing report when `RITA_EXEC_TIMING` is enabled. Invalid/empty/`0` falls back to `100`. |

#### Engine selection

| Variable | Default | Values | Effect |
|---|---|---|---|
| `EVO_ENGINE` | `FFNet` fallback | `EVOPROG`, `EVO_PROG` (case-insensitive) | Selects EvoProg. Any other value falls back to FFNet. |

#### EvoProg general

| Variable | Default | Values | Effect |
|---|---|---|---|
| `EVOPROG_NUM_INSTRUCTIONS` | `MIN_INITIAL_NUM_INSTRUCTIONS * reasoningLevel` (`20 * reasoningLevel`) | positive integer (`> 0`) | Overrides initial instruction count for each EvoProg individual. |
| `EVOPROG_DISABLE_AUX_BUFFERS` | `0` | integer parsed as boolean (`0` = false, non-zero = true) | When true, disables auxiliary read/write buffers in instruction wiring. |

#### EvoProg I/O buffer selection weights

| Variable | Default | Effect |
|---|---|---|
| `EVOPROG_WEIGHT_INPUT_READ` | `10` | Weight for reading from input buffer. |
| `EVOPROG_WEIGHT_MEM_READ` | `2` | Weight for reading from memory buffer (forced to `0` when aux buffers are disabled). |
| `EVOPROG_WEIGHT_BLACKBOARD_READ` | `1` | Weight for reading from blackboard buffer (forced to `0` when aux buffers are disabled). |
| `EVOPROG_WEIGHT_CONSTANTS_READ` | `2` | Weight for reading from constants buffer (forced to `0` when aux buffers are disabled). |
| `EVOPROG_WEIGHT_OUTPUT_WRITE` | `10` | Weight for writing to output buffer. |
| `EVOPROG_WEIGHT_MEM_WRITE` | `2` | Weight for writing to memory buffer (forced to `0` when aux buffers are disabled). |
| `EVOPROG_WEIGHT_BLACKBOARD_WRITE` | `1` | Weight for writing to blackboard buffer (forced to `0` when aux buffers are disabled). |

Within the selected `input` and `output` buffers, EvoProg also applies per-position weights derived from the parsed rules:

- input position importance = sum of `abs(rule_credit)` for every rule whose antecedent references that input
- output position importance = sum of `abs(rule_credit)` for every rule whose consequent references that output
- array variables contribute the same importance to each element position in that declared variable
- anonymous input context positions currently receive `0` rule-derived importance, so they still participate only through the buffer-level weights

This means instruction generation and mutation still first choose a buffer using the `EVOPROG_WEIGHT_*` settings above, but when the chosen buffer is the main declared `input` or `output` buffer, element positions referenced by higher-credit rules are selected more often than positions tied only to lower-credit rules.

#### EvoProg mutation selection weights

| Variable | Default | Effect |
|---|---|---|
| `EVOPROG_MUTATION_WEIGHT_ADD_INSTRUCTION` | `1` | Weight for add-instruction mutation. |
| `EVOPROG_MUTATION_WEIGHT_REMOVE_INSTRUCTION` | `1` | Weight for remove-instruction mutation. |
| `EVOPROG_MUTATION_WEIGHT_SUBSTITUTE_INSTRUCTION_BY_NEW_ONE` | `4` | Weight for replacing instruction with new instruction. |
| `EVOPROG_MUTATION_WEIGHT_MUTATE_INSTRUCTION` | `20` | Weight for mutating an instruction in place. |
| `EVOPROG_MUTATION_WEIGHT_REORDER_INSTRUCTION` | `16` | Weight for instruction reordering mutation. |
| `EVOPROG_MUTATION_WEIGHT_ADD_MEM` | `1` | Weight for adding memory slot. |
| `EVOPROG_MUTATION_WEIGHT_REMOVE_MEM` | `1` | Weight for removing memory slot. |

#### Debug-only (`#ifndef NDEBUG`)

| Variable | Default | Values | Effect |
|---|---|---|---|
| `EVOPROG_TRACE_MAX_EVENTS` | `50000` | positive integer (`> 0`) | Max trace ring-buffer events for `ritaEnvGetEvoProgTraceArray`. |

### Python wrapper environment variables

| Variable | Default | Effect |
|---|---|---|
| `RITA_LIB_PATH` | unset | Absolute/relative path to an exact dynamic library file. |
| `RITA_LIB_DIR` | unset | Directory searched for `librita.so` / `librita.dylib` / `librita.dll`. |

### Parsing/caching details

- boolean env parsing uses `strtol` (`0` false, non-zero true)
- numeric/weight parsing uses `strtoul`; invalid values fall back to defaults
- all core env vars above are parsed in one place when `ritaEnvStart*()` is
  called without explicit config
- changing env vars after startup does not reconfigure an existing `ritaEnv`
- `EVOPROG_NUM_INSTRUCTIONS` accepts only parsed values `> 0`
- `ritaEnvStartWithConfig(...)` and `ritaEnvStartFromFileWithConfig(...)` use
  caller-provided typed config as an alternative to env vars
- recommended advanced-host pattern:
  - `ritaEnvConfigInitDefaults(...)`
  - override only the fields you care about
  - start with `ritaEnvStartWithConfig(...)` or `ritaEnvStartFromFileWithConfig(...)`
- explicit `ritaEnvSetEvoEngine(...)` override still has highest precedence

Example timing line when enabled:

```text
[RITA_EXEC_TIMING] runs=100 workers=8 total=4.900ms exec=1.200ms (24.5%) cross=2.600ms (53.1%) eval=1.050ms (21.4%) other=0.050ms (1.0%)
```

### Sample-only environment variables

These are consumed by sample applications, not by core `ritalib`:

| Variable | Sample | Default | Purpose |
|---|---|---|---|
| `RITA_DELAYED_CREDIT_DEBUG` | `simpleFuncDelayedCredit` | off | Verbose delayed-credit logging. |
| `RITA_ASYNC_CREDIT_DEBUG` | `simpleFuncAsyncCredit` | off | Verbose async-credit logging. |
| `RITA_ASYNC_DELAY_MIN` | `simpleFuncAsyncCredit` | `1` | Minimum async delay (executions). |
| `RITA_ASYNC_DELAY_MAX` | `simpleFuncAsyncCredit` | `5` | Maximum async delay (executions). |
| `RITA_AGENT_ENERGY_ORBS` | `agentArenaPython` | `100` | Number of energy orbs. |
| `RITA_AGENT_SHOW_SENSORS` | `agentArenaPython` | on | Enable sensor overlays. |
| `RITA_AGENT_SENSOR_DRAW_MODE` | `agentArenaPython` | `full` | Sensor draw mode: `hit` or `full`. |
| `RITA_AGENT_SENSOR_SCOPE` | `agentArenaPython` | `all` | Sensor scope: `selected` or `all`. |
| `RITA_AGENT_ARENA_WIDTH` | `agentArenaPython` | display-fit width | Requested arena width. |
| `RITA_AGENT_ARENA_HEIGHT` | `agentArenaPython` | display-fit height | Requested arena height. |
| `RITA_AGENT_GRAPHICS` | `agentArenaPython` | on | Toggle rendering while simulation keeps running. |

## Runtime/API settings (non-env)

| Setting | Where set | Options | Effect |
|---|---|---|---|
| `reasoningLevel` | `ritaEnvStart(...)`, `ritaEnvStartWithConfig(...)`, `ritaEnvStartFromFile(...)`, `ritaEnvStartFromFileWithConfig(...)` | caller-provided `unsigned int` | Scales engine complexity (EvoProg baseline instruction count is multiplied by it). |
| `inputType` | `ritaEnvStart(...)`, `ritaEnvStartWithConfig(...)` | `FILE_INPUT`, `STRING_INPUT` | Select program source type. |
| engine override API | `ritaEnvSetEvoEngine(const char*)` | `EVOPROG`, `EVO_PROG`, `FFNET`, `FF_NET`, `nullptr` | Overrides env-based selection for the process. |
| typed config defaults | `ritaEnvConfigInitDefaults(ritaEnvConfig*)` | n/a | Initializes a typed config with Rita built-in defaults. |
| typed config env load | `ritaEnvConfigLoadFromEnv(ritaEnvConfig*)` | n/a | Loads all core runtime env vars into typed config in one pass. |
| startup with typed config | `ritaEnvStartWithConfig(...)`, `ritaEnvStartFromFileWithConfig(...)` | `ritaEnvConfig*` | Starts Rita using caller-provided config instead of direct env reads. |
| `populationSize` | `ritaEnvConfig` | positive integer (`> 0`, capped at compile-time ceiling) | Active number of individuals allocated and executed by the runtime. |

## Compile-time settings (require rebuild)

| Macro | Default | File |
|---|---|---|
| `NUM_INDIVIDUALS_IN_POPULATION` | `100` | `include/evolver.hh` |
| `NUM_INDIVIDUALS_TO_REPRODUCE` | `50` | `include/evolver.hh` |
| `NUM_ELITE_INDIVIDUALS` | `5` | `include/evolver.hh` |
| `NUM_GUIDED_MIGRANTS` | `5` | `include/evolver.hh` |
| `BLACKBOARD_SIZE` | `10` | `include/evolver.hh`, `include/evoProg.hh` |
| `PERSISTENT_DATA_SAVE_COUNT` | `1000000` | `include/evolver.hh` |
| `MAX_EXEC_NUM` | `11` | `include/definitions.hh` |
| `INITIAL_MEM_SIZE` | `20` | `include/evoProg.hh` |
| `MIN_INITIAL_NUM_INSTRUCTIONS` | `20` | `include/evoProg.hh` |
| `NET_LEARNING_VAR` | `0.5f` | `include/ffNet.hh` |

## EvoProg debug instrumentation

Debug-only helpers live in `ritaEnvEvoProgDebugHelper.[hh|cpp]`.

- `ritaEnvGetEvoProgSnapshotArray(...)` exports a dense snapshot with header,
  instruction metadata, and active buffers.
- `ritaEnvGetEvoProgTraceArray(...)` exports per-instruction execution events
  from a bounded ring buffer (with dropped-event counter).

Release builds omit these debug exports.

## Project layout

- `include/`: public headers and core type definitions
- `src/`: runtime, engines, parser/lexer, host interface
- `python/`: ctypes Python wrapper source
- `sample/`: C/Python host demos
- `tests/src/`: doctest runner

## Tests

Rita uses [doctest](https://github.com/doctest/doctest).

```bash
make -C rita tests
```

## License

Rita is released under the [MIT License](LICENSE). The bundled
`include/doctest.h` is third-party code under its own MIT license.

## Historic note

This project was once hosted at
https://savannah.nongnu.org/projects/rita.
