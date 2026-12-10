/* **************************** EVOLUTION ENGINE FACTORY ************************************* */

#pragma once

#include <evoEngine.hh>
#include <ritaConfig.h>

class EvoEngineFactory
{
public:
  static void selectEngine(const char *engineName);
  static EvoEngine *create(unsigned int reasoningLevel,
                           unsigned int inputCount,
                           unsigned int outputCount,
                           FILE *poolFile);
  static EvoEngine *create(unsigned int reasoningLevel,
                           unsigned int inputCount,
                           unsigned int outputCount,
                           FILE *poolFile,
                           const ritaEnvConfig &config);
};
