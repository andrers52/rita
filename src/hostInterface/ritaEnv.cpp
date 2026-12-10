#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <memory>
#include <string>
#include <vector>

#include <clauseNode.hh>
#include <definitions.hh>
#include <evaluator.hh>
#include <evolver.hh>
#include <expressionNode.hh>
#include <ffNet.hh>
#include <interfaceVariable.hh>
#include <interfaceManager.hh>
#include <evoEngineFactory.hh>
#include <evoProg.hh>
#include <range.hh>
#include <ruleNode.hh>
#include <ritaConfig.hh>

#include <ritaEnv.h>

#ifndef NDEBUG
#include <evoProgDebugTrace.hh>
#endif

namespace
{
struct FileCloser
{
  void operator()(FILE *file) const
  {
    if (file != nullptr)
    {
      fclose(file);
    }
  }
};

using UniqueFile = std::unique_ptr<FILE, FileCloser>;
} // namespace

static interfaceManagerPtr getInterfaceManagerForIndividual(ritaEnvPtr self,
                                                            int individualIndex)
{
  assert(self != NULL && "ritaEnv: not initialized yet");
  const int populationSize = self->evolver->getPopulationSize();
  if (individualIndex < 0 ||
      individualIndex >= populationSize)
  {
    fprintf(stderr,
            "ritaEnv: individual index %d is out of range [0, %d).\n",
            individualIndex,
            populationSize);
    abort();
  }

  return self->interfaceManagers[(size_t)individualIndex].get();
}

static interfaceManagerPtr getCurrentInterfaceManager(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnv: not initialized yet");
  int individualIndex = self->evolver->getCurrentIndividual();
  return getInterfaceManagerForIndividual(self, individualIndex);
}

#ifndef NDEBUG
static bool envHasDeclaredInputs(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnv: not initialized yet");
  InterfaceManager *manager = self->interfaceManagers[0].get();
  if (manager == nullptr)
    return false;
  return manager->getNumElements(INPUT) > 0;
}

static void markIndividualInputStaged(ritaEnvPtr self, int individualIndex)
{
  assert(self != NULL && "ritaEnv: not initialized yet");
  self->debugInputStagedForRun[(size_t)individualIndex] = true;
}

static void assertPopulationInputsStaged(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnv: not initialized yet");
  if (!envHasDeclaredInputs(self))
    return;

  const int populationSize = self->evolver->getPopulationSize();
  for (int i = 0; i < populationSize; ++i)
  {
    if (!self->debugInputStagedForRun[(size_t)i])
    {
      fprintf(stderr,
              "ritaEnvRun debug assert: missing staged input for individual %d. "
              "Stage inputs for all individuals before calling ritaEnvRun().\n",
              i);
      assert(false && "ritaEnvRun: not all individuals received staged input");
    }
  }
}

static void resetPopulationInputStaging(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnv: not initialized yet");
  self->debugInputStagedForRun.assign(
      (size_t)self->evolver->getPopulationSize(),
      false);
}
#endif

/* support function */
void createPersistDataFileName(
    const char *ritaProgFileName,
    char *persistentDataFileName,
    size_t persistentDataFileNameSize);
static void loadEnvFile(const char *path);

/* ****************************************************************************
; function: ritaEnvStartFromFile
; Description: ritaEnv constructor
; Note: external method
; *****************************************************************************/
ritaEnvPtr ritaEnvStartFromFile(unsigned int reasoningLevel,
                                char *ritaProgFileName)
{

  return ritaEnvStartFromFileWithConfig(reasoningLevel,
                                        ritaProgFileName,
                                        nullptr);
}

/* ****************************************************************************
; function: ritaEnvStartFromFileWithConfig
; Description: ritaEnv constructor from file with explicit runtime config
; *****************************************************************************/
ritaEnvPtr ritaEnvStartFromFileWithConfig(unsigned int reasoningLevel,
                                          char *ritaProgFileName,
                                          const ritaEnvConfig *config)
{
  return ritaEnvStartWithConfig(reasoningLevel,
                                ritaProgFileName,
                                "",
                                FILE_INPUT,
                                config);
}

/* ****************************************************************************
; function: ritaEnvSetEvoEngine
; Description: engine selection (e.g. EVOPROG) before env start
; *****************************************************************************/
void ritaEnvSetEvoEngine(const char *engineName)
{
  EvoEngineFactory::selectEngine(engineName);
}

/* ****************************************************************************
; function: ritaEnvStart
; Description: ritaEnv constructor
; Note: internal method
; *****************************************************************************/
ritaEnvPtr ritaEnvStart(/* minimum 2 */
                        unsigned int reasoningLevel,
                        /* is reading from a file? */
                        char const *ritaProgFileName,
                        /* is reading from string? */
                        char const *ritaProgContents,
                        /* select file or string input */
                        inputT inputType)
{
  return ritaEnvStartWithConfig(reasoningLevel,
                                ritaProgFileName,
                                ritaProgContents,
                                inputType,
                                nullptr);
}

/* ****************************************************************************
; function: ritaEnvStartWithConfig
; Description: ritaEnv constructor with explicit runtime config
; Note: if config == NULL values are loaded from environment.
; *****************************************************************************/
ritaEnvPtr ritaEnvStartWithConfig(/* minimum 2 */
                                  unsigned int reasoningLevel,
                                  /* is reading from a file? */
                                  char const *ritaProgFileName,
                                  /* is reading from string? */
                                  char const *ritaProgContents,
                                  /* select file or string input */
                                  inputT inputType,
                                  const ritaEnvConfig *config)
{
  static bool envLoaded = false;
  if (!envLoaded)
  {
    loadEnvFile(".env");
    envLoaded = true;
  }

  char persistentDataFileName[256];

  std::unique_ptr<ritaEnv> self = std::make_unique<ritaEnv>();
  if (config == nullptr)
  {
    self->runtimeConfig = RitaConfig::fromEnvironment();
  }
  else
  {
    self->runtimeConfig = RitaConfig::sanitize(*config);
  }
  const int populationSize = (int)self->runtimeConfig.populationSize;
  self->interfaceManagers.resize((size_t)populationSize);
  self->evaluators.resize((size_t)populationSize);

  /* start per-individual interface managers + evaluators */
  for (int i = 0; i < populationSize; i++)
  {
    self->interfaceManagers[(size_t)i] = std::make_unique<InterfaceManager>();

    self->evaluators[(size_t)i] =
        std::make_unique<Evaluator>(self->interfaceManagers[(size_t)i].get(),
                                    ritaProgFileName,
                                    ritaProgContents,
                                    inputType);
  }

  self->interfaceManager = self->interfaceManagers[0].get();
  self->evaluator = self->evaluators[0].get();

  /* start evolver */
  createPersistDataFileName(
      ritaProgFileName,
      persistentDataFileName,
      sizeof(persistentDataFileName));
  self->evolver = std::make_unique<Evolver>(reasoningLevel,
                                            self->interfaceManager,
                                            self->evaluator,
                                            persistentDataFileName,
                                            self->runtimeConfig);

#ifndef NDEBUG
  evoProgDebugTraceSetMaxEvents(self->runtimeConfig.evoProgTraceMaxEvents);
#endif

  std::vector<interfaceManagerPtr> managers;
  std::vector<evaluatorPtr> evaluators;
  managers.reserve((size_t)populationSize);
  evaluators.reserve((size_t)populationSize);
  for (int i = 0; i < populationSize; i++)
  {
    managers.push_back(self->interfaceManagers[(size_t)i].get());
    evaluators.push_back(self->evaluators[(size_t)i].get());
  }
  self->evolver->setIndividualContexts(managers, evaluators);

#ifndef NDEBUG
  resetPopulationInputStaging(self.get());
#endif

  return self.release();
}

/* ****************************************************************************
; function: ritaEnvFinish
; Description: ritaEnv destructor
; *****************************************************************************/
void ritaEnvFinish(ritaEnvPtr self)
{
  if (!self)
    return;
  delete self;
}

/* ****************************************************************************
; function: ritaEnvRun
; Description: execute one full population step and return the last id
; *****************************************************************************/
int ritaEnvRun(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnvRun: not initialized");
#ifndef NDEBUG
  assertPopulationInputsStaged(self);
#endif
  self->evolver->exec();
#ifndef NDEBUG
  resetPopulationInputStaging(self);
#endif
  int executedIndividual = self->evolver->getLastExecutedIndividual();

  int currentIndividual = self->evolver->getCurrentIndividual();
  self->interfaceManager = self->interfaceManagers[(size_t)currentIndividual].get();
  self->evaluator = self->evaluators[(size_t)currentIndividual].get();

  return executedIndividual;
}

/* ****************************************************************************
; function: ritaEnvSetNumber
; Description: set numeric input values for one individual
; *****************************************************************************/
void ritaEnvSetNumber(ritaEnvPtr self,
                      int individualIndex,
                      double inputVariableValue,
                      const char *inputVariableName)
{
  getInterfaceManagerForIndividual(self, individualIndex)->setNumber(inputVariableValue, inputVariableName);
#ifndef NDEBUG
  markIndividualInputStaged(self, individualIndex);
#endif
}

/* ****************************************************************************
; function: ritaEnvSetChar
; Description: set char input values for one individual
; *****************************************************************************/
void ritaEnvSetChar(ritaEnvPtr self,
                    int individualIndex,
                    char inputVariableValue,
                    const char *inputVariableName)
{
  getInterfaceManagerForIndividual(self, individualIndex)->setChar(inputVariableValue, inputVariableName);
#ifndef NDEBUG
  markIndividualInputStaged(self, individualIndex);
#endif
}

/* ****************************************************************************
; function: ritaEnvSetNumberArray
; Description: set numeric array input values for one individual
; *****************************************************************************/
void ritaEnvSetNumberArray(ritaEnvPtr self,
                           int individualIndex,
                           const double *inputVariableValue,
                           unsigned int inputValueLength,
                           const char *inputVariableName)
{
  getInterfaceManagerForIndividual(self, individualIndex)->setNumberArray(inputVariableValue, inputValueLength, inputVariableName);
#ifndef NDEBUG
  markIndividualInputStaged(self, individualIndex);
#endif
}

/* ****************************************************************************
; function: ritaEnvSetCharArray
; Description: set char array input values for one individual
; *****************************************************************************/
void ritaEnvSetCharArray(ritaEnvPtr self,
                         int individualIndex,
                         const char *inputVariableValue,
                         unsigned int inputValueLength,
                         const char *inputVariableName)
{
  getInterfaceManagerForIndividual(self, individualIndex)->setCharArray(inputVariableValue, inputValueLength, inputVariableName);
#ifndef NDEBUG
  markIndividualInputStaged(self, individualIndex);
#endif
}

/* ****************************************************************************
; function: ritaEnvSetAnonNumberArray
; Description: set anonymous numeric data for one individual
; *****************************************************************************/
void ritaEnvSetAnonNumberArray(ritaEnvPtr self,
                               int individualIndex,
                               const double *inputVariableValue,
                               unsigned int inputValueLength)
{
  getInterfaceManagerForIndividual(self, individualIndex)->setAnonNumberArray(inputVariableValue, inputValueLength);
#ifndef NDEBUG
  markIndividualInputStaged(self, individualIndex);
#endif
}

/* ****************************************************************************
; function: ritaEnvSetAnonCharArray
; Description: set anonymous char data for one individual
; *****************************************************************************/
void ritaEnvSetAnonCharArray(ritaEnvPtr self,
                             int individualIndex,
                             const char *inputVariableValue,
                             unsigned int inputValueLength)
{
  getInterfaceManagerForIndividual(self, individualIndex)->setAnonCharArray(inputVariableValue, inputValueLength);
#ifndef NDEBUG
  markIndividualInputStaged(self, individualIndex);
#endif
}

/* ****************************************************************************
; function: ritaEnvGetNumber
; Description: get numeric output value for one individual
; *****************************************************************************/
double ritaEnvGetNumber(ritaEnvPtr self,
                        int individualIndex,
                        const char *outputVariableName)
{
  return getInterfaceManagerForIndividual(self, individualIndex)->getNumber(outputVariableName);
}

/* ****************************************************************************
; function: ritaEnvOutputReady
; Description: returns true after at least one execution
; *****************************************************************************/
bool ritaEnvOutputReady(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnvOutputReady: not initialized yet");
  return self->evolver->hasOutputReady();
}

/* ****************************************************************************
; function: ritaEnvGetChar
; Description: get char output value for one individual
; *****************************************************************************/
void ritaEnvGetChar(ritaEnvPtr self,
                    int individualIndex,
                    const char *outputVariableName,
                    char *outputVariableValue)
{
  getInterfaceManagerForIndividual(self, individualIndex)->getChar(outputVariableName, outputVariableValue);
}

/* ****************************************************************************
; function: ritaEnvGetNumberArray
; Description: get numeric array output values for one individual
; *****************************************************************************/
void ritaEnvGetNumberArray(ritaEnvPtr self,
                           int individualIndex,
                           const char *outputVariableName,
                           double *outputVariableValue,
                           unsigned int outputValueLength)
{
  getInterfaceManagerForIndividual(self, individualIndex)->getNumberArray(outputVariableName, outputVariableValue, outputValueLength);
}

/* ****************************************************************************
; function: ritaEnvGetCharArray
; Description: get char array output values for one individual
; *****************************************************************************/
void ritaEnvGetCharArray(ritaEnvPtr self,
                         int individualIndex,
                         const char *outputVariableName,
                         char *outputVariableValue,
                         unsigned int outputValueLength)
{
  getInterfaceManagerForIndividual(self, individualIndex)->getCharArray(outputVariableName, outputVariableValue, outputValueLength);
}

/* ****************************************************************************
; function: ritaEnvGetOutputSize
; Description: get number of output elements
; *****************************************************************************/
int ritaEnvGetOutputSize(ritaEnvPtr self)
{
  return getCurrentInterfaceManager(self)->getNumElements(OUTPUT);
}

/* ****************************************************************************
; function: ritaEnvGetPopulationSize
; Description: get population size
; *****************************************************************************/
int ritaEnvGetPopulationSize(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnvGetPopulationSize: not initialized yet");
  return self->evolver->getPopulationSize();
}

/* ****************************************************************************
; function: ritaEnvGetCurrentIndividual
; Description: get scheduler cursor (always 0 in batch execution mode)
; *****************************************************************************/
int ritaEnvGetCurrentIndividual(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnvGetCurrentIndividual: not initialized yet");
  return self->evolver->getCurrentIndividual();
}

/* ****************************************************************************
; function: ritaEnvGetLastExecutedIndividual
; Description: get last executed individual index
; *****************************************************************************/
int ritaEnvGetLastExecutedIndividual(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnvGetLastExecutedIndividual: not initialized yet");
  return self->evolver->getLastExecutedIndividual();
}

/* ****************************************************************************
; function: ritaEnvGetBestRunOutput
; Description: get best-run output from last generation
; *****************************************************************************/
const double *ritaEnvGetBestRunOutput(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnvGetBestRunOutput: not initialized yet");
  return self->evolver->getBestRunOutputLastGen();
}

/* ****************************************************************************
; function: ritaEnvGetBestRunScore
; Description: get best-run score from last generation
; *****************************************************************************/
double ritaEnvGetBestRunScore(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnvGetBestRunScore: not initialized yet");
  return self->evolver->getBestRunScoreLastGen();
}

/* ****************************************************************************
; function: ritaEnvGetLastRunScore
; Description: get last execution score
; *****************************************************************************/
double ritaEnvGetLastRunScore(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnvGetLastRunScore: not initialized yet");
  return self->evolver->getLastExecScore();
}

/* ****************************************************************************
; function: ritaEnvGetIndividualCredit
; Description: get accumulated credit for one individual in current generation
; *****************************************************************************/
double ritaEnvGetIndividualCredit(ritaEnvPtr self, int individualIndex)
{
  assert(self != NULL && "ritaEnvGetIndividualCredit: not initialized yet");
  if (individualIndex < 0 || individualIndex >= self->evolver->getPopulationSize())
  {
    fprintf(stderr,
            "ritaEnvGetIndividualCredit: individual index %d is out of range [0, %d).\n",
            individualIndex,
            self->evolver->getPopulationSize());
    abort();
  }
  assert(individualIndex >= 0 &&
         individualIndex < self->evolver->getPopulationSize() &&
         "ritaEnvGetIndividualCredit: individual index out of range");
  return self->evolver->getCredit(individualIndex);
}

/* ****************************************************************************
; function: ritaEnvNextGeneration
; Description: start next generation and return best score of the finished one
; *****************************************************************************/
double ritaEnvNextGeneration(ritaEnvPtr self)
{
  assert(self != NULL && "ritaEnvNextGeneration: not initialized yet");
  return self->evolver->nextGeneration();
}

namespace
{
EvoProg *exportImportProgramForIndividual(ritaEnvPtr self,
                                          int individualIndex)
{
  if (self == nullptr || self->evolver == nullptr ||
      individualIndex < 0 ||
      individualIndex >= self->evolver->getPopulationSize())
  {
    return nullptr;
  }
  return dynamic_cast<EvoProg *>(
      self->evolver->getEngine(individualIndex));
}
} // namespace

/* ****************************************************************************
; function: ritaEnvExportIndividual
; Description: write one individual's evolved program to a genome file
; *****************************************************************************/
int ritaEnvExportIndividual(ritaEnvPtr self,
                            int individualIndex,
                            const char *filePath)
{
  EvoProg *program =
      exportImportProgramForIndividual(self, individualIndex);
  if (program == nullptr || filePath == NULL)
  {
    return -1;
  }
  UniqueFile file(fopen(filePath, "w"));
  if (!file)
  {
    return -1;
  }
  return program->saveIndividual(file.get());
}

/* ****************************************************************************
; function: ritaEnvImportIndividual
; Description: replace one individual's program from a genome file
; *****************************************************************************/
int ritaEnvImportIndividual(ritaEnvPtr self,
                            int individualIndex,
                            const char *filePath)
{
  EvoProg *program =
      exportImportProgramForIndividual(self, individualIndex);
  if (program == nullptr || filePath == NULL)
  {
    return -1;
  }
  UniqueFile file(fopen(filePath, "r"));
  if (!file)
  {
    return -1;
  }
  return program->loadIndividual(file.get());
}

/* ****************************************************************************
; function: createPersistDataFileName
; Description: create file name for persistent data.
; Note: self name is a the same of the rita program, changing the extention to
;       'dat'.
; *****************************************************************************/
void createPersistDataFileName(
    const char *ritaProgFileName,
    char *persistentDataFileName,
    size_t persistentDataFileNameSize)
{
  if (persistentDataFileName == NULL || persistentDataFileNameSize == 0)
  {
    return;
  }

  persistentDataFileName[0] = '\0';
  if (ritaProgFileName == NULL || *ritaProgFileName == '\0')
  {
    return;
  }

  std::string fileName(ritaProgFileName);
  size_t extPos = fileName.find_last_of('.');
  if (extPos == std::string::npos)
  {
    fileName += ".dat";
  }
  else
  {
    fileName.replace(extPos + 1, std::string::npos, "dat");
  }

  if (fileName.size() >= persistentDataFileNameSize)
  {
    fprintf(stderr,
            "ritaEnv: persistent data file path exceeds %zu bytes; "
            "persistence disabled.\n",
            persistentDataFileNameSize - 1);
    return;
  }

  memcpy(persistentDataFileName,
         fileName.c_str(),
         fileName.size() + 1);
}

static void loadEnvFile(const char *path)
{
  UniqueFile envFile(fopen(path, "r"));
  if (!envFile)
  {
    return;
  }

  char line[512];
  while (fgets(line, sizeof(line), envFile.get()) != NULL)
  {
    char *cursor = line;
    while (*cursor == ' ' || *cursor == '\t')
      cursor++;

    if (*cursor == '\0' || *cursor == '\n' || *cursor == '#')
      continue;

    char *eq = strchr(cursor, '=');
    if (eq == NULL)
      continue;

    *eq = '\0';
    char *key = cursor;
    char *value = eq + 1;

    char *keyEnd = key + strlen(key);
    while (keyEnd > key && (keyEnd[-1] == ' ' || keyEnd[-1] == '\t'))
    {
      keyEnd--;
    }
    *keyEnd = '\0';

    while (*value == ' ' || *value == '\t')
      value++;

    char *valueEnd = value + strlen(value);
    while (valueEnd > value &&
           (valueEnd[-1] == '\n' || valueEnd[-1] == '\r' ||
            valueEnd[-1] == ' ' || valueEnd[-1] == '\t'))
    {
      valueEnd--;
    }
    *valueEnd = '\0';

    if (*key != '\0')
    {
      setenv(key, value, 0);
    }
  }

}
