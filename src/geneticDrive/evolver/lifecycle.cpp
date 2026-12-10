#include "evolver_internal.hh"

#include <assert.h>
#include <evoProg.hh>
#include <limits>
#include <utility>

struct Evolver::LifecycleState
{
  explicit LifecycleState(Evolver &evolver)
      : evolver(evolver)
  {
  }

  void resetExecutionState()
  {
    this->evolver.populationState->execNum = 0;
    this->evolver.populationState->execIndividual = 0;
    this->evolver.populationState->lastExecScore = 0.0;
    this->evolver.populationState->hasExecuted = false;
    this->evolver.populationState->lastExecutedIndividual = -1;
  }

  void resetPopulationCredit()
  {
    for (int individualCount = 0;
         individualCount < this->evolver.populationState->activePopulationSize;
         individualCount++)
    {
      this->evolver.populationState->credit[(size_t)individualCount] = 0;
    }
  }

  void restartVarianceTracking()
  {
    for (auto manager : this->evolver.contextState->interfaceManagers)
    {
      manager->restartVariance();
    }
  }

  void configureContexts(interfaceManagerPtr interfaceManager,
                         evaluatorPtr evaluator,
                         unsigned int reasoningLevel)
  {
    this->evolver.contextState = std::make_unique<Evolver::ContextState>();
    this->evolver.contextState->evaluator = evaluator;
    this->evolver.contextState->interfaceManager = interfaceManager;
    this->evolver.contextState->interfaceManagers.assign(
        (size_t)this->evolver.runtimeConfig.populationSize,
        this->evolver.contextState->interfaceManager);
    this->evolver.contextState->evaluators.assign(
        (size_t)this->evolver.runtimeConfig.populationSize,
        this->evolver.contextState->evaluator);
    this->evolver.contextState->reasoningLevel = reasoningLevel;
    this->evolver.contextState->outputElements =
        this->evolver.contextState->interfaceManager->getNumElements(OUTPUT);
  }

  void initializeOutputs()
  {
    this->evolver.populationState = std::make_unique<Evolver::PopulationState>();
    this->evolver.populationState->activePopulationSize =
        (int)this->evolver.runtimeConfig.populationSize;
    this->evolver.populationState->credit.assign(
        (size_t)this->evolver.populationState->activePopulationSize,
        0.0);
    this->evolver.populationState->lastOutput.assign(
        this->evolver.contextState->outputElements, 0.0);
    this->evolver.populationState->bestRunOutputCurrent.assign(
        this->evolver.contextState->outputElements, 0.0);
    this->evolver.populationState->bestRunOutputLastGen.assign(
        this->evolver.contextState->outputElements, 0.0);
    this->evolver.populationState->bestRunScoreCurrent = std::numeric_limits<double>::lowest();
    this->evolver.populationState->bestRunScoreLastGen = std::numeric_limits<double>::lowest();
    this->evolver.populationState->generation = 0;
  }

  void initializePersistence(char *poolFileName,
                             evolver_detail::UniqueFile *poolFile)
  {
    this->evolver.persistenceState = std::make_unique<Evolver::PersistenceState>();
    if (poolFileName == (char *)NULL)
    {
      return;
    }

    if (evolver_detail::copyCStringToFixedBuffer(poolFileName,
                                                 this->evolver.persistenceState->poolFileName.data(),
                                                 this->evolver.persistenceState->poolFileName.size()))
    {
      poolFile->reset(fopen(this->evolver.persistenceState->poolFileName.data(), "rb"));
      return;
    }

    fprintf(stderr,
            "Evolver: persistent data file path exceeds %zu bytes; "
            "persistence disabled.\n",
            this->evolver.persistenceState->poolFileName.size() - 1);
  }

  void initializePopulation(FILE *poolFile)
  {
    EvoProg::setDefaultInterfaceImportance(
        this->evolver.contextState->evaluator->buildInputImportanceVector(),
        this->evolver.contextState->evaluator->buildOutputImportanceVector());
    this->evolver.genePool.clear();
    this->evolver.genePool.reserve(
        (size_t)this->evolver.populationState->activePopulationSize);
    for (int individualCount = 0;
         individualCount < this->evolver.populationState->activePopulationSize;
         individualCount++)
    {
      this->evolver.genePool.push_back(
          evolver_detail::createOwnedEngine(
              this->evolver.contextState->reasoningLevel,
              (unsigned int)this->evolver.contextState->interfaceManager->getNumElements(INPUT),
              (unsigned int)this->evolver.contextState->interfaceManager->getNumElements(OUTPUT),
              poolFile,
              this->evolver.runtimeConfig));
    }
  }

private:
  Evolver &evolver;
};

evolverPtr Evolver::restart()
{
  LifecycleState lifecycle(*this);
  lifecycle.resetExecutionState();
  lifecycle.restartVarianceTracking();
  lifecycle.resetPopulationCredit();
  return this;
}

Evolver::Evolver(unsigned int reasoningLevel,
                 interfaceManagerPtr interfaceManager,
                 evaluatorPtr evaluator,
                 char *poolFileName)
    : Evolver(reasoningLevel,
              interfaceManager,
              evaluator,
              poolFileName,
              RitaConfig::fromEnvironment())
{
}

Evolver::Evolver(unsigned int reasoningLevel,
                 interfaceManagerPtr interfaceManager,
                 evaluatorPtr evaluator,
                 char *poolFileName,
                 const ritaEnvConfig &runtimeConfig)
{
  evolver_detail::UniqueFile poolFile(nullptr);
  LifecycleState lifecycle(*this);
  this->runtimeConfig = RitaConfig::sanitize(runtimeConfig);
  this->workerRuntime = std::make_unique<WorkerRuntime>();
  this->workerRuntime->execTimingEnabled = this->runtimeConfig.execTimingEnabled;
  this->workerRuntime->execTimingEvery = this->runtimeConfig.execTimingEvery;
  lifecycle.configureContexts(interfaceManager, evaluator, reasoningLevel);
  lifecycle.initializeOutputs();
  lifecycle.resetExecutionState();
  lifecycle.initializePersistence(poolFileName, &poolFile);
  lifecycle.resetPopulationCredit();
  lifecycle.initializePopulation(poolFile.get());

  this->startWorkerPool();
}

Evolver::~Evolver()
{
  this->stopWorkerPool();
}

void Evolver::setIndividualContexts(
    const std::vector<interfaceManagerPtr> &managers,
    const std::vector<evaluatorPtr> &evaluators)
{
  assert(managers.size() == (size_t)this->populationState->activePopulationSize);
  assert(evaluators.size() == (size_t)this->populationState->activePopulationSize);
  this->contextState->interfaceManagers = managers;
  this->contextState->evaluators = evaluators;

  this->contextState->interfaceManager = this->contextState->interfaceManagers[0];
  this->contextState->evaluator = this->contextState->evaluators[0];
}

interfaceManagerPtr Evolver::getLastExecutedInterfaceManager() const
{
  if (this->populationState->lastExecutedIndividual < 0)
  {
    return this->contextState->interfaceManagers[0];
  }
  return this->contextState->interfaceManagers[(size_t)this->populationState->lastExecutedIndividual];
}

EvoEngine *Evolver::getEngine(int index) const
{
  assert(index >= 0 && index < this->populationState->activePopulationSize);
  return this->genePool[(size_t)index].get();
}

void Evolver::replaceEngine(int index, std::unique_ptr<EvoEngine> engine)
{
  assert(index >= 0 && index < this->populationState->activePopulationSize);
  assert(engine != nullptr);
  this->genePool[(size_t)index] = std::move(engine);
}

const double *Evolver::getLastOutput() const
{
  return this->populationState->lastOutput.data();
}

const double *Evolver::getBestRunOutputLastGen() const
{
  return this->populationState->bestRunOutputLastGen.data();
}

double Evolver::getBestRunScoreLastGen() const
{
  return this->populationState->bestRunScoreLastGen;
}

double Evolver::getLastExecScore() const
{
  return this->populationState->lastExecScore;
}

int Evolver::getOutputElements() const
{
  return this->contextState->outputElements;
}

double Evolver::getCredit(int index) const
{
  assert(index >= 0 && index < this->populationState->activePopulationSize);
  return this->populationState->credit[(size_t)index];
}

void Evolver::setCredit(int index, double value)
{
  assert(index >= 0 && index < this->populationState->activePopulationSize);
  this->populationState->credit[(size_t)index] = value;
}

int Evolver::getExecCount() const
{
  return this->populationState->execNum;
}

bool Evolver::hasOutputReady() const
{
  return this->populationState->hasExecuted;
}

int Evolver::getGeneration() const
{
  return this->populationState->generation;
}

int Evolver::getCurrentIndividual() const
{
  return this->populationState->execIndividual;
}

int Evolver::getLastExecutedIndividual() const
{
  return this->populationState->lastExecutedIndividual;
}

int Evolver::getPopulationSize() const
{
  return this->populationState->activePopulationSize;
}

bool Evolver::hasPersistentPoolFile() const
{
  return this->persistenceState != nullptr &&
         this->persistenceState->poolFileName[0] != '\0';
}
