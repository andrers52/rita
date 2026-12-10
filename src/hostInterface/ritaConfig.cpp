#include <cctype>
#include <cstring>
#include <limits>
#include <type_traits>
#include <stdlib.h>

#include <ritaConfig.hh>
#include <evolver.hh>

namespace
{
bool equalsIgnoreCase(const char *lhs, const char *rhs)
{
  if (lhs == nullptr || rhs == nullptr)
  {
    return false;
  }

  while (*lhs != '\0' && *rhs != '\0')
  {
    if (std::toupper(static_cast<unsigned char>(*lhs)) !=
        std::toupper(static_cast<unsigned char>(*rhs)))
    {
      return false;
    }
    lhs++;
    rhs++;
  }

  return *lhs == '\0' && *rhs == '\0';
}

bool parseBoolFromEnv(const char *name, bool defaultValue)
{
  const char *rawValue = getenv(name);
  if (rawValue == nullptr || *rawValue == '\0')
  {
    return defaultValue;
  }

  char *end = nullptr;
  long parsed = strtol(rawValue, &end, 10);
  if (end == rawValue || (end != nullptr && *end != '\0'))
  {
    return defaultValue;
  }

  return parsed != 0;
}

unsigned int parseUnsignedFromEnv(const char *name, unsigned int defaultValue)
{
  const char *rawValue = getenv(name);
  if (rawValue == nullptr || *rawValue == '\0')
  {
    return defaultValue;
  }

  char *end = nullptr;
  unsigned long parsed = strtoul(rawValue, &end, 10);
  if (end == rawValue || (end != nullptr && *end != '\0'))
  {
    return defaultValue;
  }
  if (parsed > (unsigned long)std::numeric_limits<unsigned int>::max())
  {
    return defaultValue;
  }
  return (unsigned int)parsed;
}

ritaEngineSelectionT parseEngineFromEnv()
{
  const char *engineEnv = getenv("EVO_ENGINE");
  if (engineEnv == nullptr || *engineEnv == '\0')
  {
    return RITA_ENGINE_EVOPROG;
  }

  if (equalsIgnoreCase(engineEnv, "EVOPROG") ||
      equalsIgnoreCase(engineEnv, "EVO_PROG"))
  {
    return RITA_ENGINE_EVOPROG;
  }

  if (equalsIgnoreCase(engineEnv, "FFNET") ||
      equalsIgnoreCase(engineEnv, "FF_NET"))
  {
    return RITA_ENGINE_FFNET;
  }

  return RITA_ENGINE_EVOPROG;
}

using EngineSelectionStorage =
    typename std::underlying_type<ritaEngineSelectionT>::type;

EngineSelectionStorage readRawEngineSelection(const ritaEnvConfig &config)
{
  EngineSelectionStorage rawValue = 0;
  static_assert(sizeof(rawValue) == sizeof(config.engineSelection),
                "Unexpected engineSelection storage size");
  std::memcpy(&rawValue, &config.engineSelection, sizeof(config.engineSelection));
  return rawValue;
}

ritaEngineSelectionT sanitizeEngineSelection(const ritaEnvConfig &config)
{
  switch (readRawEngineSelection(config))
  {
  case static_cast<EngineSelectionStorage>(RITA_ENGINE_AUTO):
    return RITA_ENGINE_AUTO;
  case static_cast<EngineSelectionStorage>(RITA_ENGINE_FFNET):
    return RITA_ENGINE_FFNET;
  case static_cast<EngineSelectionStorage>(RITA_ENGINE_EVOPROG):
    return RITA_ENGINE_EVOPROG;
  default:
    return RITA_ENGINE_EVOPROG;
  }
}
} // namespace

ritaEnvConfig RitaConfig::defaults()
{
  ritaEnvConfig config = {};
  config.engineSelection = RITA_ENGINE_EVOPROG;
  config.execWorkers = 0;
  config.populationSize = NUM_INDIVIDUALS_IN_POPULATION;
  config.execTimingEnabled = false;
  config.execTimingEvery = 100;
  config.evoProgNumInstructions = 0;
  config.evoProgDisableAuxBuffers = false;

  config.evoProgIOWeights.inputRead = 10;
  config.evoProgIOWeights.memRead = 2;
  config.evoProgIOWeights.blackboardRead = 1;
  config.evoProgIOWeights.constantsRead = 2;
  config.evoProgIOWeights.outputWrite = 10;
  config.evoProgIOWeights.memWrite = 2;
  config.evoProgIOWeights.blackboardWrite = 1;

  config.evoProgMutationWeights.addInstruction = 1;
  config.evoProgMutationWeights.removeInstruction = 1;
  config.evoProgMutationWeights.substituteInstructionByNewOne = 4;
  config.evoProgMutationWeights.mutateInstruction = 20;
  config.evoProgMutationWeights.reorderInstruction = 16;
  config.evoProgMutationWeights.addMem = 1;
  config.evoProgMutationWeights.removeMem = 1;

  config.evoProgTraceMaxEvents = 50000;
  return config;
}

ritaEnvConfig RitaConfig::fromEnvironment()
{
  ritaEnvConfig config = RitaConfig::defaults();

  config.engineSelection = parseEngineFromEnv();
  config.execWorkers = parseUnsignedFromEnv("RITA_EXEC_WORKERS", config.execWorkers);
  config.populationSize =
      parseUnsignedFromEnv("RITA_POPULATION_SIZE", config.populationSize);
  config.execTimingEnabled =
      parseBoolFromEnv("RITA_EXEC_TIMING", config.execTimingEnabled);
  config.execTimingEvery =
      parseUnsignedFromEnv("RITA_EXEC_TIMING_EVERY", config.execTimingEvery);
  config.evoProgNumInstructions =
      parseUnsignedFromEnv("EVOPROG_NUM_INSTRUCTIONS", config.evoProgNumInstructions);
  config.evoProgDisableAuxBuffers =
      parseBoolFromEnv("EVOPROG_DISABLE_AUX_BUFFERS",
                       config.evoProgDisableAuxBuffers);

  config.evoProgIOWeights.inputRead =
      parseUnsignedFromEnv("EVOPROG_WEIGHT_INPUT_READ",
                           config.evoProgIOWeights.inputRead);
  config.evoProgIOWeights.memRead =
      parseUnsignedFromEnv("EVOPROG_WEIGHT_MEM_READ",
                           config.evoProgIOWeights.memRead);
  config.evoProgIOWeights.blackboardRead =
      parseUnsignedFromEnv("EVOPROG_WEIGHT_BLACKBOARD_READ",
                           config.evoProgIOWeights.blackboardRead);
  config.evoProgIOWeights.constantsRead =
      parseUnsignedFromEnv("EVOPROG_WEIGHT_CONSTANTS_READ",
                           config.evoProgIOWeights.constantsRead);
  config.evoProgIOWeights.outputWrite =
      parseUnsignedFromEnv("EVOPROG_WEIGHT_OUTPUT_WRITE",
                           config.evoProgIOWeights.outputWrite);
  config.evoProgIOWeights.memWrite =
      parseUnsignedFromEnv("EVOPROG_WEIGHT_MEM_WRITE",
                           config.evoProgIOWeights.memWrite);
  config.evoProgIOWeights.blackboardWrite =
      parseUnsignedFromEnv("EVOPROG_WEIGHT_BLACKBOARD_WRITE",
                           config.evoProgIOWeights.blackboardWrite);

  config.evoProgMutationWeights.addInstruction =
      parseUnsignedFromEnv("EVOPROG_MUTATION_WEIGHT_ADD_INSTRUCTION",
                           config.evoProgMutationWeights.addInstruction);
  config.evoProgMutationWeights.removeInstruction =
      parseUnsignedFromEnv("EVOPROG_MUTATION_WEIGHT_REMOVE_INSTRUCTION",
                           config.evoProgMutationWeights.removeInstruction);
  config.evoProgMutationWeights.substituteInstructionByNewOne =
      parseUnsignedFromEnv(
          "EVOPROG_MUTATION_WEIGHT_SUBSTITUTE_INSTRUCTION_BY_NEW_ONE",
          config.evoProgMutationWeights.substituteInstructionByNewOne);
  config.evoProgMutationWeights.mutateInstruction =
      parseUnsignedFromEnv("EVOPROG_MUTATION_WEIGHT_MUTATE_INSTRUCTION",
                           config.evoProgMutationWeights.mutateInstruction);
  config.evoProgMutationWeights.reorderInstruction =
      parseUnsignedFromEnv("EVOPROG_MUTATION_WEIGHT_REORDER_INSTRUCTION",
                           config.evoProgMutationWeights.reorderInstruction);
  config.evoProgMutationWeights.addMem =
      parseUnsignedFromEnv("EVOPROG_MUTATION_WEIGHT_ADD_MEM",
                           config.evoProgMutationWeights.addMem);
  config.evoProgMutationWeights.removeMem =
      parseUnsignedFromEnv("EVOPROG_MUTATION_WEIGHT_REMOVE_MEM",
                           config.evoProgMutationWeights.removeMem);

  config.evoProgTraceMaxEvents =
      parseUnsignedFromEnv("EVOPROG_TRACE_MAX_EVENTS",
                           config.evoProgTraceMaxEvents);

  return RitaConfig::sanitize(config);
}

ritaEnvConfig RitaConfig::sanitize(const ritaEnvConfig &rawConfig)
{
  ritaEnvConfig config = {};
  static_assert(std::is_trivially_copyable<ritaEnvConfig>::value,
                "ritaEnvConfig must stay trivially copyable");
  std::memcpy(&config, &rawConfig, sizeof(config));
  config.engineSelection = sanitizeEngineSelection(rawConfig);

  if (config.execTimingEvery == 0)
  {
    config.execTimingEvery = 100;
  }

  if (config.populationSize == 0)
  {
    config.populationSize = NUM_INDIVIDUALS_IN_POPULATION;
  }
  else if (config.populationSize > NUM_INDIVIDUALS_IN_POPULATION)
  {
    config.populationSize = NUM_INDIVIDUALS_IN_POPULATION;
  }

  if (config.evoProgTraceMaxEvents == 0)
  {
    config.evoProgTraceMaxEvents = 50000;
  }

  if (config.evoProgDisableAuxBuffers)
  {
    config.evoProgIOWeights.memRead = 0;
    config.evoProgIOWeights.blackboardRead = 0;
    config.evoProgIOWeights.constantsRead = 0;
    config.evoProgIOWeights.memWrite = 0;
    config.evoProgIOWeights.blackboardWrite = 0;
  }

  return config;
}

extern "C"
{
void ritaEnvConfigInitDefaults(ritaEnvConfig *config)
{
  if (config == nullptr)
  {
    return;
  }
  *config = RitaConfig::defaults();
}

void ritaEnvConfigLoadFromEnv(ritaEnvConfig *config)
{
  if (config == nullptr)
  {
    return;
  }
  *config = RitaConfig::fromEnvironment();
}
}
