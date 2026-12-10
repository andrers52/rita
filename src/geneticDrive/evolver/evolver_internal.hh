#pragma once

#include <stdio.h>
#include <string.h>

#include <array>
#include <memory>
#include <thread>

#include <evoEngineFactory.hh>
#include <evolver.hh>
#include <ritaConfig.hh>

namespace evolver_detail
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

inline bool copyCStringToFixedBuffer(const char *source,
                                     char *destination,
                                     size_t destinationSize)
{
  if (destinationSize == 0)
  {
    return false;
  }

  destination[0] = '\0';
  if (source == nullptr)
  {
    return true;
  }

  size_t sourceLength = strlen(source);
  if (sourceLength >= destinationSize)
  {
    return false;
  }

  memcpy(destination, source, sourceLength + 1);
  return true;
}

inline unsigned int resolveWorkerCount(const ritaEnvConfig &config)
{
  const unsigned int populationSize =
      config.populationSize > 0
          ? config.populationSize
          : (unsigned int)NUM_INDIVIDUALS_IN_POPULATION;
  unsigned int configured = config.execWorkers;
  if (configured > 0)
  {
    if (configured > populationSize)
    {
      configured = populationSize;
    }
    return configured;
  }

  unsigned int detected = std::thread::hardware_concurrency();
  if (detected == 0)
  {
    detected = 1;
  }

  if (detected > populationSize)
  {
    detected = populationSize;
  }

  return detected;
}

inline std::unique_ptr<EvoEngine> createOwnedEngine(unsigned int reasoningLevel,
                                                    unsigned int inputCount,
                                                    unsigned int outputCount,
                                                    FILE *poolFile,
                                                    const ritaEnvConfig &config)
{
  return std::unique_ptr<EvoEngine>(EvoEngineFactory::create(reasoningLevel,
                                                             inputCount,
                                                             outputCount,
                                                             poolFile,
                                                             config));
}
} // namespace evolver_detail

struct Evolver::WorkerRuntime
{
  std::vector<std::thread> workerPool;
  std::mutex workerMutex;
  std::condition_variable workerCv;
  std::condition_variable workersDoneCv;
  std::atomic<int> nextIndividual{0};
  int scheduledPopulationSize = 0;
  int workersDone = 0;
  // Monotonic dispatch id so each worker executes each batch exactly once.
  std::uint64_t workSequence = 0;
  bool stopWorkers = false;
  bool execTimingEnabled = false;
  unsigned int execTimingEvery = 100;
  unsigned int execTimingWindowRuns = 0;
  unsigned long long execTimingWindowExecNs = 0;
  unsigned long long execTimingWindowCrossNs = 0;
  unsigned long long execTimingWindowEvalNs = 0;
  unsigned long long execTimingWindowTotalNs = 0;
};

struct Evolver::ContextState
{
  evaluatorPtr evaluator = nullptr;
  interfaceManagerPtr interfaceManager = nullptr;
  int outputElements = 0;
  unsigned int reasoningLevel = 1;
  std::vector<interfaceManagerPtr> interfaceManagers;
  std::vector<evaluatorPtr> evaluators;
};

struct Evolver::PopulationState
{
  int activePopulationSize = NUM_INDIVIDUALS_IN_POPULATION;
  std::vector<double> lastOutput;
  std::vector<double> bestRunOutputCurrent;
  std::vector<double> bestRunOutputLastGen;
  std::vector<double> credit;
  double bestRunScoreCurrent = 0.0;
  double bestRunScoreLastGen = 0.0;
  double lastExecScore = 0.0;
  bool hasExecuted = false;
  int lastExecutedIndividual = -1;
  int generation = 0;
  int execNum = 0;
  int execIndividual = 0;
};

struct Evolver::PersistenceState
{
  std::array<char, 256> poolFileName = {};
};
