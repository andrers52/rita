#include <evoEngineFactory.hh>
#include <ritaConfig.hh>

#include <cctype>

#include <ffNet.hh>
#include <evoProg.hh>

namespace
{
  enum class SelectedEngine
  {
    NONE,
    EVOPROG,
    FFNET
  };

  SelectedEngine selectedEngine = SelectedEngine::NONE;
}

static bool equalsIgnoreCase(const char *lhs, const char *rhs)
{
  if (lhs == nullptr || rhs == nullptr)
    return false;

  while (*lhs != '\0' && *rhs != '\0')
  {
    if (std::toupper(static_cast<unsigned char>(*lhs)) !=
        std::toupper(static_cast<unsigned char>(*rhs)))
      return false;
    ++lhs;
    ++rhs;
  }

  return *lhs == '\0' && *rhs == '\0';
}

void EvoEngineFactory::selectEngine(const char *engineName)
{
  if (engineName == nullptr || *engineName == '\0')
  {
    selectedEngine = SelectedEngine::NONE;
    return;
  }

  if (equalsIgnoreCase(engineName, "EVOPROG") ||
      equalsIgnoreCase(engineName, "EVO_PROG"))
  {
    selectedEngine = SelectedEngine::EVOPROG;
    return;
  }

  if (equalsIgnoreCase(engineName, "FFNET") ||
      equalsIgnoreCase(engineName, "FF_NET"))
  {
    selectedEngine = SelectedEngine::FFNET;
    return;
  }

  selectedEngine = SelectedEngine::NONE;
}

EvoEngine *EvoEngineFactory::create(unsigned int reasoningLevel,
                                    unsigned int inputCount,
                                    unsigned int outputCount,
                                    FILE *poolFile)
{
  ritaEnvConfig config = RitaConfig::fromEnvironment();
  return EvoEngineFactory::create(reasoningLevel,
                                  inputCount,
                                  outputCount,
                                  poolFile,
                                  config);
}

EvoEngine *EvoEngineFactory::create(unsigned int reasoningLevel,
                                    unsigned int inputCount,
                                    unsigned int outputCount,
                                    FILE *poolFile,
                                    const ritaEnvConfig &config)
{
  if (selectedEngine == SelectedEngine::EVOPROG)
  {
    (void)poolFile;
    return new EvoProg(reasoningLevel, inputCount, outputCount, config);
  }

  if (selectedEngine == SelectedEngine::FFNET)
  {
    return new FFNet(reasoningLevel,
                     inputCount,
                     outputCount,
                     poolFile);
  }

  if (config.engineSelection == RITA_ENGINE_EVOPROG)
  {
    (void)poolFile;
    return new EvoProg(reasoningLevel, inputCount, outputCount, config);
  }

  if (config.engineSelection == RITA_ENGINE_FFNET)
  {
    return new FFNet(reasoningLevel,
                     inputCount,
                     outputCount,
                     poolFile);
  }

  (void)poolFile;
  return new EvoProg(reasoningLevel, inputCount, outputCount, config);
}
