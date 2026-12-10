#include "doctest.h"

#ifndef NDEBUG
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include <ritaEnv.h>
#include <ritaEnvEvoProgDebugHelper.hh>

namespace
{
class ScopedEnvVar {
 public:
  explicit ScopedEnvVar(const char *name)
      : envName(name != nullptr ? name : "") {
    const char *current = getenv(this->envName.c_str());
    if (current != nullptr) {
      this->hadPreviousValue = true;
      this->previousValue = current;
    }
  }

  ~ScopedEnvVar() {
    if (this->hadPreviousValue) {
      setenv(this->envName.c_str(), this->previousValue.c_str(), 1);
      return;
    }
    unsetenv(this->envName.c_str());
  }

  void set(const char *value) { setenv(this->envName.c_str(), value, 1); }

 private:
  std::string envName;
  bool hadPreviousValue = false;
  std::string previousValue;
};
} // namespace

TEST_CASE("ritaEnv exposes EvoProg snapshot and trace buffers") {
  setenv("EVOPROG_NUM_INSTRUCTIONS", "5", 1);
  setenv("EVOPROG_TRACE_MAX_EVENTS", "10", 1);
  ritaEnvSetEvoEngine("EVOPROG");

  const char *program =
      "input x real\n"
      "output y real\n"
      "rules x == 1 -> y == 1 : 1";

  ritaEnvPtr env = ritaEnvStart(1,
                               "debug.rita",
                               program,
                               STRING_INPUT);
  REQUIRE(env != nullptr);

  std::vector<double> snapshot(5000, 0.0);
  int snapshotSize = ritaEnvGetEvoProgSnapshotArray(
      env,
      snapshot.data(),
      static_cast<unsigned int>(snapshot.size()));

  CHECK(snapshotSize > 0);
  CHECK(snapshot[0] == doctest::Approx(1.0));
  CHECK(snapshot[1] == doctest::Approx(100.0));
  CHECK(snapshot[2] == doctest::Approx(0.0));

  std::vector<double> trace(64, 0.0);
  int traceSize = ritaEnvGetEvoProgTraceArray(
      env,
      trace.data(),
      static_cast<unsigned int>(trace.size()));
  CHECK(traceSize >= 4);
  CHECK(trace[0] == doctest::Approx(1.0));

  ritaEnvFinish(env);
  ritaEnvSetEvoEngine(nullptr);
}

TEST_CASE("ritaEnv debug helpers reflect configured population size") {
  ScopedEnvVar instructions("EVOPROG_NUM_INSTRUCTIONS");
  ScopedEnvVar population("RITA_POPULATION_SIZE");
  instructions.set("5");
  population.set("7");
  ritaEnvSetEvoEngine("EVOPROG");

  const char *program =
      "input x real\n"
      "output y real\n"
      "rules dontcare -> y == y : 0";

  ritaEnvPtr env = ritaEnvStart(1,
                                "debug_population.rita",
                                program,
                                STRING_INPUT);
  REQUIRE(env != nullptr);
  REQUIRE(ritaEnvGetPopulationSize(env) == 7);

  std::vector<double> snapshot(5000, 0.0);
  int snapshotSize = ritaEnvGetEvoProgSnapshotArray(
      env,
      snapshot.data(),
      static_cast<unsigned int>(snapshot.size()));

  REQUIRE(snapshotSize > 10);
  CHECK(snapshot[0] == doctest::Approx(1.0));
  CHECK(snapshot[1] == doctest::Approx(7.0));
  CHECK(snapshot[9] == doctest::Approx(5.0));

  ritaEnvFinish(env);
  ritaEnvSetEvoEngine(nullptr);
}

TEST_CASE("ritaEnv threaded trace stays structurally valid") {
  ScopedEnvVar traceCapacity("EVOPROG_TRACE_MAX_EVENTS");
  ScopedEnvVar workers("RITA_EXEC_WORKERS");
  traceCapacity.set("200000");
  workers.set("8");
  ritaEnvSetEvoEngine("EVOPROG");

  const char *program =
      "input x real\n"
      "output y real\n"
      "rules dontcare -> y == y : 0";

  ritaEnvPtr env = ritaEnvStart(1,
                                "debug_threaded.rita",
                                program,
                                STRING_INPUT);
  REQUIRE(env != nullptr);

  int population = ritaEnvGetPopulationSize(env);
  REQUIRE(population == NUM_INDIVIDUALS_IN_POPULATION);

  // Drain previous global trace content so checks below observe this test run.
  // Trace capacity defaults to 50k events, each using 12 fields + 4 header.
  // Use a large enough buffer to flush everything in one read.
  std::vector<double> discard(700000, 0.0);
  while (true) {
    int discarded = ritaEnvGetEvoProgTraceArray(
        env,
        discard.data(),
        static_cast<unsigned int>(discard.size()));
    REQUIRE(discarded >= 4);
    if ((int)discard[1] == 0) {
      break;
    }
  }

  const int steps = 15;
  for (int step = 0; step < steps; ++step) {
    for (int individual = 0; individual < population; ++individual) {
      ritaEnvSetNumber(env,
                       individual,
                       (double)(step * 1000 + individual),
                       "x");
    }
    int lastExecuted = ritaEnvRun(env);
    CHECK(lastExecuted == (population - 1));
  }

  std::vector<double> trace(700000, 0.0);
  int traceSize = ritaEnvGetEvoProgTraceArray(
      env,
      trace.data(),
      static_cast<unsigned int>(trace.size()));
  REQUIRE(traceSize >= 4);

  CHECK(trace[0] == doctest::Approx(1.0));
  const int events = (int)trace[1];
  const int fieldsPerEvent = (int)trace[2];
  REQUIRE(events > 0);
  REQUIRE(fieldsPerEvent == 12);
  REQUIRE(traceSize >= (4 + (events * fieldsPerEvent)));

  int cursor = 4;
  for (int eventIndex = 0; eventIndex < events; ++eventIndex) {
    const int individual = (int)trace[(size_t)cursor];
    CHECK(individual >= 0);
    CHECK(individual < population);

    for (int field = 0; field < fieldsPerEvent; ++field) {
      CHECK(std::isfinite(trace[(size_t)(cursor + field)]));
    }
    cursor += fieldsPerEvent;
  }

  ritaEnvFinish(env);
  ritaEnvSetEvoEngine(nullptr);
}
#endif
