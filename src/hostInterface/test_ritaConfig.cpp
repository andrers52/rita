#include "doctest.h"

#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <type_traits>

#include <ritaConfig.hh>
#include <evolver.hh>

namespace
{
class ScopedEnvVar
{
public:
  explicit ScopedEnvVar(const char *key) : name(key)
  {
    const char *current = getenv(key);
    hadValue = current != nullptr;
    if (hadValue)
      value = current;
  }

  ~ScopedEnvVar()
  {
    if (hadValue)
      setenv(name.c_str(), value.c_str(), 1);
    else
      unsetenv(name.c_str());
  }

private:
  std::string name;
  bool hadValue = false;
  std::string value;
};
} // namespace

TEST_CASE("RitaConfig resolves EVO_ENGINE aliases from environment")
{
  ScopedEnvVar guard("EVO_ENGINE");

  setenv("EVO_ENGINE", "EVO_PROG", 1);
  CHECK(RitaConfig::fromEnvironment().engineSelection == RITA_ENGINE_EVOPROG);

  setenv("EVO_ENGINE", "ffnet", 1);
  CHECK(RitaConfig::fromEnvironment().engineSelection == RITA_ENGINE_FFNET);

  setenv("EVO_ENGINE", "unexpected", 1);
  CHECK(RitaConfig::fromEnvironment().engineSelection == RITA_ENGINE_EVOPROG);
}

TEST_CASE("RitaConfig falls back on invalid environment values")
{
  ScopedEnvVar timingGuard("RITA_EXEC_TIMING");
  ScopedEnvVar timingEveryGuard("RITA_EXEC_TIMING_EVERY");
  ScopedEnvVar workersGuard("RITA_EXEC_WORKERS");
  ScopedEnvVar populationGuard("RITA_POPULATION_SIZE");
  ScopedEnvVar traceGuard("EVOPROG_TRACE_MAX_EVENTS");

  setenv("RITA_EXEC_TIMING", "not-a-number", 1);
  setenv("RITA_EXEC_TIMING_EVERY", "0", 1);
  setenv("RITA_EXEC_WORKERS", "999999999999999999999999999999", 1);
  setenv("RITA_POPULATION_SIZE", "0", 1);
  setenv("EVOPROG_TRACE_MAX_EVENTS", "0", 1);

  ritaEnvConfig config = RitaConfig::fromEnvironment();

  CHECK(config.execTimingEnabled == false);
  CHECK(config.execTimingEvery == 100);
  CHECK(config.execWorkers == 0);
  CHECK(config.populationSize == NUM_INDIVIDUALS_IN_POPULATION);
  CHECK(config.evoProgTraceMaxEvents == 50000);
}

TEST_CASE("RitaConfig sanitize clamps invalid values and aux-buffer weights")
{
  ritaEnvConfig config = RitaConfig::defaults();
  using EngineSelectionStorage =
      typename std::underlying_type<ritaEngineSelectionT>::type;
  const EngineSelectionStorage invalidSelection = 999;

  std::memcpy(&config.engineSelection,
              &invalidSelection,
              sizeof(config.engineSelection));
  config.execTimingEvery = 0;
  config.populationSize = NUM_INDIVIDUALS_IN_POPULATION + 50;
  config.evoProgTraceMaxEvents = 0;
  config.evoProgDisableAuxBuffers = true;

  config.evoProgIOWeights.memRead = 9;
  config.evoProgIOWeights.blackboardRead = 8;
  config.evoProgIOWeights.constantsRead = 7;
  config.evoProgIOWeights.memWrite = 6;
  config.evoProgIOWeights.blackboardWrite = 5;

  const ritaEnvConfig sanitized = RitaConfig::sanitize(config);

  CHECK(sanitized.engineSelection == RITA_ENGINE_EVOPROG);
  CHECK(sanitized.execTimingEvery == 100);
  CHECK(sanitized.populationSize == NUM_INDIVIDUALS_IN_POPULATION);
  CHECK(sanitized.evoProgTraceMaxEvents == 50000);

  CHECK(sanitized.evoProgIOWeights.memRead == 0);
  CHECK(sanitized.evoProgIOWeights.blackboardRead == 0);
  CHECK(sanitized.evoProgIOWeights.constantsRead == 0);
  CHECK(sanitized.evoProgIOWeights.memWrite == 0);
  CHECK(sanitized.evoProgIOWeights.blackboardWrite == 0);
}
