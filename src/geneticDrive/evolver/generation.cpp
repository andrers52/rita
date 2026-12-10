#include "evolver_internal.hh"

#include <assert.h>
#include <limits>
#include <vector>

#include <weighedRandomSelection.hh>

struct Evolver::GenerationPlanner
{
public:
  explicit GenerationPlanner(Evolver &evolver)
      : evolver(evolver)
  {
  }

  void applyCrossIndividualScores(int individualIndex)
  {
    interfaceManagerPtr currentManager =
        this->evolver.contextState->interfaceManagers[(size_t)individualIndex];
    for (int variableIndex = 0;; variableIndex++)
    {
      InterfaceVariable *currentVariable = currentManager->getElement(variableIndex);
      if (currentVariable == nullptr)
        break;

      currentVariable->setCrossIndividualScore(0.0);
      if (currentVariable->getValueType() == VALUE_CHAR ||
          currentVariable->isArray())
      {
        continue;
      }

      double currentValue = currentVariable->getValue();
      int lowerCount = 0;
      int equalCount = 0;
      int comparableCount = 0;

      for (auto manager : this->evolver.contextState->interfaceManagers)
      {
        InterfaceVariable *candidate = manager->getElement(variableIndex);
        if (candidate == nullptr ||
            candidate->getType() != currentVariable->getType() ||
            candidate->getValueType() == VALUE_CHAR ||
            candidate->isArray())
        {
          continue;
        }

        comparableCount++;
        double candidateValue = candidate->getValue();
        if (candidateValue < currentValue)
        {
          lowerCount++;
        }
        else if (candidateValue == currentValue)
        {
          equalCount++;
        }
      }

      if (comparableCount <= 1)
      {
        continue;
      }

      double rankMid =
          (double)lowerCount + ((double)(equalCount - 1) * 0.5);
      double percentile = rankMid / (double)(comparableCount - 1);
      double mappedScore = (percentile * 2.0) - 1.0;
      currentVariable->setCrossIndividualScore(mappedScore);
    }
  }

  double beginNextGeneration()
  {
    double maxCredit = -std::numeric_limits<double>::infinity();
    for (int i = 0; i < this->activePopulationSize(); ++i)
    {
      if (this->evolver.populationState->credit[(size_t)i] > maxCredit)
      {
        maxCredit = this->evolver.populationState->credit[(size_t)i];
      }
    }

    this->evolver.populationState->bestRunScoreLastGen =
        this->evolver.populationState->bestRunScoreCurrent;
    this->evolver.populationState->bestRunOutputLastGen =
        this->evolver.populationState->bestRunOutputCurrent;
    this->evolver.populationState->bestRunScoreCurrent =
        std::numeric_limits<double>::lowest();
    this->evolver.populationState->generation++;

    return maxCredit;
  }

  void rebuildPopulation()
  {
    this->sortTopParentsToBack();
    std::vector<std::unique_ptr<EvoEngine>> nextOffspring = this->buildOffspring();
    this->applyOffspring(std::move(nextOffspring));
  }

private:
  Evolver &evolver;

  int activePopulationSize() const
  {
    return this->evolver.populationState->activePopulationSize;
  }

  int eliteCount() const
  {
    int active = this->activePopulationSize();
    return active > 1 ? std::min(NUM_ELITE_INDIVIDUALS, active - 1) : 0;
  }

  int guidedMigrantsCount(int eliteCountValue) const
  {
    int active = this->activePopulationSize();
    int maxGuided = active - eliteCountValue - 1;
    if (maxGuided <= 0)
      return 0;
    return std::min(NUM_GUIDED_MIGRANTS, maxGuided);
  }

  void sortTopParentsToBack()
  {
    int active = this->activePopulationSize();
    int reproduceCount = std::min(NUM_INDIVIDUALS_TO_REPRODUCE, active);
    for (int newIndividualCount = 0;
         newIndividualCount < reproduceCount;
         newIndividualCount++)
    {
      for (int individualCount = 0;
           individualCount < active - 1;
           individualCount++)
      {
        if (this->evolver.populationState->credit[(size_t)individualCount] >
            this->evolver.populationState->credit[(size_t)individualCount + 1])
        {
          double auxCredit =
              this->evolver.populationState->credit[(size_t)individualCount + 1];

          std::swap(this->evolver.genePool[(size_t)individualCount + 1],
                    this->evolver.genePool[(size_t)individualCount]);
          this->evolver.populationState->credit[(size_t)individualCount + 1] =
              this->evolver.populationState->credit[(size_t)individualCount];
          this->evolver.populationState->credit[(size_t)individualCount] = auxCredit;
        }
      }
    }
  }

  std::vector<double> buildParentWeights(int parentPoolStart,
                                         int parentPoolSize) const
  {
    std::vector<double> parentWeights((size_t)parentPoolSize, 1.0);
    double minParentCredit = std::numeric_limits<double>::infinity();

    for (int poolIndex = 0; poolIndex < parentPoolSize; poolIndex++)
    {
      int absoluteIndex = parentPoolStart + poolIndex;
      if (this->evolver.populationState->credit[(size_t)absoluteIndex] < minParentCredit)
      {
        minParentCredit = this->evolver.populationState->credit[(size_t)absoluteIndex];
      }
    }

    for (int poolIndex = 0; poolIndex < parentPoolSize; poolIndex++)
    {
      int absoluteIndex = parentPoolStart + poolIndex;
      parentWeights[(size_t)poolIndex] =
          (this->evolver.populationState->credit[(size_t)absoluteIndex] -
           minParentCredit) +
          1e-9;
    }

    return parentWeights;
  }

  int pickParentWeighted(const std::vector<double> &parentWeights,
                         int parentPoolStart,
                         int parentPoolSize,
                         int excludedAbsoluteIndex) const
  {
    size_t selectedPoolIndex = WeighedRandomSelection::pickIndexUsingRand(
        parentWeights,
        [&](size_t poolIndex)
        {
          return (parentPoolStart + (int)poolIndex) == excludedAbsoluteIndex;
        });
    return parentPoolStart + (int)selectedPoolIndex;
  }

  std::vector<std::unique_ptr<EvoEngine>> buildOffspring()
  {
    int active = this->activePopulationSize();
    int elites = this->eliteCount();
    int guidedMigrants = this->guidedMigrantsCount(elites);
    int offspringCount = active - elites;
    int regularOffspringCount = offspringCount - guidedMigrants;
    int parentPoolSize = std::min(NUM_INDIVIDUALS_TO_REPRODUCE, active);
    int parentPoolStart = active - parentPoolSize;
    std::vector<double> parentWeights =
        this->buildParentWeights(parentPoolStart, parentPoolSize);

    std::vector<std::unique_ptr<EvoEngine>> nextOffspring;
    nextOffspring.reserve((size_t)offspringCount);

    for (int individualCount = 0;
         individualCount < regularOffspringCount;
         individualCount++)
    {
      int element1Pos =
          this->pickParentWeighted(parentWeights, parentPoolStart, parentPoolSize, -1);
      int element2Pos = this->pickParentWeighted(parentWeights,
                                                 parentPoolStart,
                                                 parentPoolSize,
                                                 element1Pos);

      std::unique_ptr<EvoEngine> nextChild(
          this->evolver.genePool[(size_t)element1Pos]->reproduce(
              this->evolver.genePool[(size_t)element2Pos].get()));

      if (!(rand() % MUTATION_POSSIBILITY))
      {
        nextChild->mutate();
      }

      nextOffspring.push_back(std::move(nextChild));
    }

    this->appendGuidedMigrants(&nextOffspring, guidedMigrants);
    return nextOffspring;
  }

  void appendGuidedMigrants(std::vector<std::unique_ptr<EvoEngine>> *nextOffspring,
                            int guidedMigrants)
  {
    if (guidedMigrants <= 0)
    {
      return;
    }

    interfaceManagerPtr seedManager =
        this->evolver.contextState->interfaceManagers.empty()
            ? this->evolver.contextState->interfaceManager
            : this->evolver.contextState->interfaceManagers[0];
    unsigned int inputCount = (unsigned int)seedManager->getNumElements(INPUT);
    unsigned int outputCount = (unsigned int)seedManager->getNumElements(OUTPUT);
    int bestIndividualPos = this->activePopulationSize() - 1;

    for (int individualCount = 0;
         individualCount < guidedMigrants;
         individualCount++)
    {
      std::unique_ptr<EvoEngine> randomNewIndividual =
          evolver_detail::createOwnedEngine(this->evolver.contextState->reasoningLevel,
                                            inputCount,
                                            outputCount,
                                            (FILE *)NULL,
                                            this->evolver.runtimeConfig);

      std::unique_ptr<EvoEngine> nextChild(
          this->evolver.genePool[(size_t)bestIndividualPos]->reproduce(
              randomNewIndividual.get()));

      if (!(rand() % MUTATION_POSSIBILITY))
      {
        nextChild->mutate();
      }

      nextOffspring->push_back(std::move(nextChild));
    }
  }

  void applyOffspring(std::vector<std::unique_ptr<EvoEngine>> nextOffspring)
  {
    const int offspringCount =
        this->activePopulationSize() - this->eliteCount();
    assert((int)nextOffspring.size() == offspringCount);
    for (int individualCount = 0;
         individualCount < offspringCount;
         individualCount++)
    {
      this->evolver.genePool[(size_t)individualCount] =
          std::move(nextOffspring[(size_t)individualCount]);
    }
  }
};

void Evolver::refreshCrossIndividualScores(int individualIndex)
{
  GenerationPlanner(*this).applyCrossIndividualScores(individualIndex);
}

double Evolver::nextGeneration()
{
  GenerationPlanner planner(*this);
  double maxCredit = planner.beginNextGeneration();
  this->createNewGeneration();
  this->restart();
  return maxCredit;
}

void Evolver::createNewGeneration()
{
  GenerationPlanner(*this).rebuildPopulation();
}
