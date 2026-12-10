/* **************************** EVOLVER ************************************* */

#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include <evoEngine.hh>
#include <evaluator.hh>
#include <interfaceManager.hh>
#include <ritaConfig.h>

/* machines reproduction possibilities */
#define MUTATION_POSSIBILITY 1 /* ONE CHANCE IN X */

/* number of alternates to verify at each step */
#define NUM_INDIVIDUALS_IN_POPULATION 100
#define NUM_INDIVIDUALS_TO_REPRODUCE 50
// Number of unchanged survivors kept from the current best individuals.
#define NUM_ELITE_INDIVIDUALS 1
// Guided migrants per generation: best individual crossed with new random ones.
#define NUM_GUIDED_MIGRANTS 1

#if (NUM_ELITE_INDIVIDUALS <= 0)
#error "NUM_ELITE_INDIVIDUALS must be positive."
#endif

#if (NUM_INDIVIDUALS_TO_REPRODUCE < NUM_ELITE_INDIVIDUALS)
#error "NUM_INDIVIDUALS_TO_REPRODUCE must include elite individuals."
#endif

#if ((NUM_ELITE_INDIVIDUALS + NUM_GUIDED_MIGRANTS) >= NUM_INDIVIDUALS_IN_POPULATION)
#error "Elites and guided migrants leave no room for regular offspring."
#endif

#ifndef BLACKBOARD_SIZE
#define BLACKBOARD_SIZE 10
#endif

/* select evolution engine (only one!) */
// #define EVO_ENGINE evoNetPtr
/*#define EVO_ENGINE evoProgPtr*/

/* number of evolver executions for each save */
#define PERSISTENT_DATA_SAVE_COUNT 1000000

/* ****************************************************************************
; Object: evolver
; Description: self object manages the evolution of the micro machines
;              throught a genetic algoritm
;
; working rules: Each evolution step test two machines and changes the worst
;                of them by the result of their reproduction. Returning the
;                result of the best of them.
;**************************************************************************** */

class Evolver;

typedef Evolver *evolverPtr;

class Evolver
{
public:
  /* ********************** FUNCTIONS ******************** */
  evolverPtr restart();

public:
  Evolver(unsigned int reasoningLevel,
          interfaceManagerPtr interfaceManager,
          evaluatorPtr evaluator,
          char *poolFileName);
  Evolver(unsigned int reasoningLevel,
          interfaceManagerPtr interfaceManager,
          evaluatorPtr evaluator,
          char *poolFileName,
          const ritaEnvConfig &runtimeConfig);
  ~Evolver();
  /* Executes one full population step (all individuals). */
  void exec();
  void setIndividualContexts(const std::vector<interfaceManagerPtr> &managers,
                             const std::vector<evaluatorPtr> &evaluators);
  void createNewGeneration();
  double nextGeneration();
  void managePersistentData();
  void refreshCrossIndividualScores(int individualIndex);

  const double *getLastOutput() const;
  const double *getBestRunOutputLastGen() const;
  double getBestRunScoreLastGen() const;
  double getLastExecScore() const;
  double getCredit(int index) const;
  void setCredit(int index, double value);
  int getOutputElements() const;
  bool hasOutputReady() const;
  int getExecCount() const;
  int getGeneration() const;
  int getCurrentIndividual() const;
  int getLastExecutedIndividual() const;
  bool hasPersistentPoolFile() const;
  double *getBlackboardData() { return this->blackboard.data(); }
  const double *getBlackboardData() const { return this->blackboard.data(); }
  interfaceManagerPtr getLastExecutedInterfaceManager() const;
  int getPopulationSize() const;
  EvoEngine *getEngine(int index) const;
  void replaceEngine(int index, std::unique_ptr<EvoEngine> engine);

private:
  struct ExecutionPass;
  struct GenerationPlanner;
  struct LifecycleState;
  struct ContextState;
  struct PopulationState;
  struct PersistenceState;
  struct WorkerRuntime;
  unsigned int workerCount = 1;
  /* persistent (between generations) data interface between individuals */
  std::array<double, BLACKBOARD_SIZE> blackboard = {};
  /* gene pool we're trying to evolve */
  std::vector<std::unique_ptr<EvoEngine>> genePool;
  void startWorkerPool();
  void stopWorkerPool();
  void workerLoop();
  void runPopulationStepParallel(int populationSize);
  void recordExecTiming(unsigned long long execPhaseNs,
                        unsigned long long crossPhaseNs,
                        unsigned long long evalPhaseNs,
                        unsigned long long totalPhaseNs);

  std::unique_ptr<ContextState> contextState;
  std::unique_ptr<PopulationState> populationState;
  std::unique_ptr<PersistenceState> persistenceState;
  std::unique_ptr<WorkerRuntime> workerRuntime;
  ritaEnvConfig runtimeConfig = {};
};
