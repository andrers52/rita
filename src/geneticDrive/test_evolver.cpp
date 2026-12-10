#include "doctest.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include <definitions.hh>
#include <clauseNode.hh>
#include <evolver.hh>
#include <evaluator.hh>
#include <evoEngineFactory.hh>
#include <expressionNode.hh>
#include <interfaceManager.hh>
#include <interfaceVariable.hh>
#include <ruleNode.hh>

namespace
{
InterfaceVariable *setupInterfaceManager(InterfaceManager &manager)
{
  auto *inVar = new InterfaceVariable("in", VALUE_NUMBER, INPUT, nullptr);
  auto *outVar = new InterfaceVariable("out", VALUE_NUMBER, OUTPUT, nullptr);
  CHECK(manager.addElement(inVar));
  CHECK(manager.addElement(outVar));
  return outVar;
}

RuleNode *buildNeutralRule(InterfaceVariable *outVar)
{
  auto *inputClause = (new ClauseNode())->startDontCare();
  auto *lhs = (new ExpressionNode())->startInterfaceVariable(outVar);
  auto *rhs = (new ExpressionNode())->startInterfaceVariable(outVar);
  auto *outputClause = (new ClauseNode())->startComparison(lhs, rhs, OPERATOR_EQUAL);
  return new RuleNode(inputClause, outputClause, 0.0);
}

class TrackingStubEngine : public EvoEngine
{
public:
  struct SpawnRecord
  {
    int selfId;
    int mateId;
  };

  TrackingStubEngine(int id,
                     std::vector<SpawnRecord> *spawnRecords,
                     std::vector<int> *mutatedChildren)
      : output(1, 0.0),
        id(id),
        spawnRecords(spawnRecords),
        mutatedChildren(mutatedChildren)
  {
  }

  void exec(EvoEngine *self, double *inputData) override
  {
    (void)self;
    if (inputData != nullptr)
      output[0] = inputData[0];
  }

  double *getOutput() override { return output.data(); }

  EvoEngine *reproduce(EvoEngine *mate) override
  {
    auto *mateStub = dynamic_cast<TrackingStubEngine *>(mate);
    const int childId = nextId++;
    spawnRecords->push_back({id, mateStub != nullptr ? mateStub->id : -1});
    return new TrackingStubEngine(childId, spawnRecords, mutatedChildren);
  }

  void mutate() override { mutatedChildren->push_back(id); }

  void save(FILE *f) override { (void)f; }
  void load(FILE *f) override { (void)f; }

  int getId() const { return id; }

  static void resetIds(int nextValue) { nextId = nextValue; }

private:
  std::vector<double> output;
  int id = 0;
  std::vector<SpawnRecord> *spawnRecords = nullptr;
  std::vector<int> *mutatedChildren = nullptr;

  static int nextId;
};

int TrackingStubEngine::nextId = 0;
} // namespace

TEST_CASE("Evolver nextGeneration returns max credit and resets state")
{
  EvoEngineFactory::selectEngine("FFNET");

  std::vector<std::unique_ptr<InterfaceManager>> managers;
  std::vector<std::unique_ptr<Evaluator>> evaluators;
  std::vector<interfaceManagerPtr> managerPtrs;
  std::vector<evaluatorPtr> evaluatorPtrs;
  managers.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluators.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  managerPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluatorPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);

  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++)
  {
    auto manager = std::make_unique<InterfaceManager>();
    InterfaceVariable *inVar = new InterfaceVariable("in", VALUE_NUMBER, INPUT, nullptr);
    InterfaceVariable *outVar = new InterfaceVariable("out", VALUE_NUMBER, OUTPUT, nullptr);
    CHECK(manager->addElement(inVar));
    CHECK(manager->addElement(outVar));

    auto evaluator = std::make_unique<Evaluator>(manager.get());
    managerPtrs.push_back(manager.get());
    evaluatorPtrs.push_back(evaluator.get());
    managers.push_back(std::move(manager));
    evaluators.push_back(std::move(evaluator));
  }

  Evolver evolver(1, managerPtrs[0], evaluatorPtrs[0], nullptr);
  evolver.setIndividualContexts(managerPtrs, evaluatorPtrs);

  evolver.setCredit(0, 1.0);
  evolver.setCredit(1, 5.0);
  evolver.setCredit(2, 3.0);

  double best = evolver.nextGeneration();
  CHECK(best == doctest::Approx(5.0));
  CHECK(evolver.getGeneration() == 1);
  CHECK(evolver.getExecCount() == 0);
  CHECK(evolver.getCurrentIndividual() == 0);
  CHECK(evolver.getCredit(0) == doctest::Approx(0.0));

  EvoEngineFactory::selectEngine(nullptr);
}

TEST_CASE("Evolver keeps elite individuals unchanged across generation creation")
{
  EvoEngineFactory::selectEngine("FFNET");
  srand(777);

  std::vector<std::unique_ptr<InterfaceManager>> managers;
  std::vector<std::unique_ptr<Evaluator>> evaluators;
  std::vector<interfaceManagerPtr> managerPtrs;
  std::vector<evaluatorPtr> evaluatorPtrs;
  managers.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluators.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  managerPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluatorPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);

  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++)
  {
    auto manager = std::make_unique<InterfaceManager>();
    InterfaceVariable *inVar = new InterfaceVariable("in", VALUE_NUMBER, INPUT, nullptr);
    InterfaceVariable *outVar = new InterfaceVariable("out", VALUE_NUMBER, OUTPUT, nullptr);
    CHECK(manager->addElement(inVar));
    CHECK(manager->addElement(outVar));

    auto evaluator = std::make_unique<Evaluator>(manager.get());
    managerPtrs.push_back(manager.get());
    evaluatorPtrs.push_back(evaluator.get());
    managers.push_back(std::move(manager));
    evaluators.push_back(std::move(evaluator));
  }

  Evolver evolver(1, managerPtrs[0], evaluatorPtrs[0], nullptr);
  evolver.setIndividualContexts(managerPtrs, evaluatorPtrs);

  // Keep credits sorted so the current top elite set is already at the end.
  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; ++i)
  {
    evolver.setCredit(i, (double)i);
  }

  std::vector<EvoEngine *> eliteBefore;
  eliteBefore.reserve(NUM_ELITE_INDIVIDUALS);
  for (int i = NUM_INDIVIDUALS_IN_POPULATION - NUM_ELITE_INDIVIDUALS;
       i < NUM_INDIVIDUALS_IN_POPULATION;
       ++i)
  {
    eliteBefore.push_back(evolver.getEngine(i));
  }

  evolver.createNewGeneration();

  for (int i = 0; i < NUM_ELITE_INDIVIDUALS; ++i)
  {
    int elitePos = NUM_INDIVIDUALS_IN_POPULATION - NUM_ELITE_INDIVIDUALS + i;
    CHECK(evolver.getEngine(elitePos) == eliteBefore[(size_t)i]);
  }

  EvoEngineFactory::selectEngine(nullptr);
}

TEST_CASE("Evolver small configured population keeps one elite and adds one guided migrant")
{
  ritaEnvConfig config = {};
  ritaEnvConfigInitDefaults(&config);
  config.engineSelection = RITA_ENGINE_EVOPROG;
  config.populationSize = 7;

  std::vector<std::unique_ptr<InterfaceManager>> managers;
  std::vector<std::unique_ptr<Evaluator>> evaluators;
  std::vector<interfaceManagerPtr> managerPtrs;
  std::vector<evaluatorPtr> evaluatorPtrs;
  managers.reserve((size_t)config.populationSize);
  evaluators.reserve((size_t)config.populationSize);
  managerPtrs.reserve((size_t)config.populationSize);
  evaluatorPtrs.reserve((size_t)config.populationSize);

  for (unsigned int i = 0; i < config.populationSize; ++i)
  {
    auto manager = std::make_unique<InterfaceManager>();
    InterfaceVariable *outVar = setupInterfaceManager(*manager);
    auto evaluator = std::make_unique<Evaluator>(manager.get());
    evaluator->addRule(buildNeutralRule(outVar));
    managerPtrs.push_back(manager.get());
    evaluatorPtrs.push_back(evaluator.get());
    managers.push_back(std::move(manager));
    evaluators.push_back(std::move(evaluator));
  }

  Evolver evolver(1, managerPtrs[0], evaluatorPtrs[0], nullptr, config);
  evolver.setIndividualContexts(managerPtrs, evaluatorPtrs);

  std::vector<TrackingStubEngine::SpawnRecord> spawnRecords;
  std::vector<int> mutatedChildren;
  TrackingStubEngine::resetIds((int)config.populationSize);
  for (int i = 0; i < evolver.getPopulationSize(); ++i)
  {
    evolver.replaceEngine(
        i,
        std::make_unique<TrackingStubEngine>(
            i,
            &spawnRecords,
            &mutatedChildren));
    evolver.setCredit(i, (double)i);
  }

  auto *eliteBefore = dynamic_cast<TrackingStubEngine *>(
      evolver.getEngine(evolver.getPopulationSize() - 1));
  REQUIRE(eliteBefore != nullptr);
  const int eliteId = eliteBefore->getId();

  srand(777);
  evolver.createNewGeneration();

  auto *eliteAfter = dynamic_cast<TrackingStubEngine *>(
      evolver.getEngine(evolver.getPopulationSize() - 1));
  REQUIRE(eliteAfter != nullptr);
  CHECK(eliteAfter->getId() == eliteId);

  REQUIRE(spawnRecords.size() == (size_t)(evolver.getPopulationSize() - 1));
  const int guidedMigrantChildren =
      (int)std::count_if(
          spawnRecords.begin(),
          spawnRecords.end(),
          [eliteId](const TrackingStubEngine::SpawnRecord &record) {
            return record.selfId == eliteId && record.mateId == -1;
          });
  CHECK(guidedMigrantChildren == 1);
}

TEST_CASE("Evolver disables persistence when pool filename exceeds fixed buffer")
{
  EvoEngineFactory::selectEngine("FFNET");

  std::vector<std::unique_ptr<InterfaceManager>> managers;
  std::vector<std::unique_ptr<Evaluator>> evaluators;
  std::vector<interfaceManagerPtr> managerPtrs;
  std::vector<evaluatorPtr> evaluatorPtrs;
  managers.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluators.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  managerPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluatorPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);

  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++)
  {
    auto manager = std::make_unique<InterfaceManager>();
    InterfaceVariable *inVar = new InterfaceVariable("in", VALUE_NUMBER, INPUT, nullptr);
    InterfaceVariable *outVar = new InterfaceVariable("out", VALUE_NUMBER, OUTPUT, nullptr);
    CHECK(manager->addElement(inVar));
    CHECK(manager->addElement(outVar));

    auto evaluator = std::make_unique<Evaluator>(manager.get());
    managerPtrs.push_back(manager.get());
    evaluatorPtrs.push_back(evaluator.get());
    managers.push_back(std::move(manager));
    evaluators.push_back(std::move(evaluator));
  }

  std::string longFileName(300, 'p');
  longFileName += ".dat";
  std::vector<char> longFileNameBuffer(longFileName.begin(), longFileName.end());
  longFileNameBuffer.push_back('\0');

  Evolver evolver(1,
                  managerPtrs[0],
                  evaluatorPtrs[0],
                  longFileNameBuffer.data());

  CHECK_FALSE(evolver.hasPersistentPoolFile());

  EvoEngineFactory::selectEngine(nullptr);
}
