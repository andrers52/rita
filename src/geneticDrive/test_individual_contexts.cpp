#include "doctest.h"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <evoProg.hh>
#include <evolver.hh>
#include <evaluator.hh>
#include <interfaceManager.hh>
#include <interfaceVariable.hh>
#include <definitions.hh>
#include <clauseNode.hh>
#include <expressionNode.hh>
#include <ruleNode.hh>

#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

InterfaceVariable *setupInterfaceManager(InterfaceManager &manager) {
  auto *inVar = new InterfaceVariable("in", VALUE_NUMBER, INPUT, nullptr);
  auto *outVar = new InterfaceVariable("out", VALUE_NUMBER, OUTPUT, nullptr);
  CHECK(manager.addElement(inVar));
  CHECK(manager.addElement(outVar));
  return outVar;
}

RuleNode *buildOutputEqualsRule(InterfaceVariable *outVar, double expectedValue) {
  auto *inputClause = (new ClauseNode())->startDontCare();
  auto *lhs = (new ExpressionNode())->startInterfaceVariable(outVar);
  auto *rhs = (new ExpressionNode())->startConstant(expectedValue);
  auto *outputClause = (new ClauseNode())->startComparison(lhs, rhs, OPERATOR_EQUAL);
  return new RuleNode(inputClause, outputClause, 1.0);
}

RuleNode *buildNeutralRule(InterfaceVariable *outVar) {
  auto *inputClause = (new ClauseNode())->startDontCare();
  auto *lhs = (new ExpressionNode())->startInterfaceVariable(outVar);
  auto *rhs = (new ExpressionNode())->startInterfaceVariable(outVar);
  auto *outputClause = (new ClauseNode())->startComparison(lhs, rhs, OPERATOR_EQUAL);
  return new RuleNode(inputClause, outputClause, 0.0);
}

class ScopedEnvVar {
 public:
  explicit ScopedEnvVar(const char *name)
      : envName(name != nullptr ? name : "") {
    const char *current = getenv(this->envName.c_str());
    if (current != nullptr) {
      this->hadPreviousValue = true;
      this->previousValue = current;
    }
  }

  ~ScopedEnvVar() {
    if (this->hadPreviousValue) {
      setenv(this->envName.c_str(), this->previousValue.c_str(), 1);
      return;
    }
    unsetenv(this->envName.c_str());
  }

  void set(const char *value) {
    assert(value != nullptr);
    setenv(this->envName.c_str(), value, 1);
  }

 private:
  std::string envName;
  bool hadPreviousValue = false;
  std::string previousValue;
};

struct ThreadProbeState {
  explicit ThreadProbeState(int populationSize)
      : perIndividualExecCount((size_t)populationSize) {
    for (auto &count : this->perIndividualExecCount) {
      count.store(0);
    }
  }

  std::vector<std::atomic<int>> perIndividualExecCount;
  std::atomic<int> inFlight{0};
  std::atomic<int> maxInFlight{0};

  void noteEnter() {
    int active = this->inFlight.fetch_add(1) + 1;
    int previousMax = this->maxInFlight.load();
    while (active > previousMax &&
           !this->maxInFlight.compare_exchange_weak(previousMax, active)) {
    }
  }

  void noteExit() { this->inFlight.fetch_sub(1); }
};

class StubEngine : public EvoEngine {
 public:
  explicit StubEngine(size_t outputCount) : output(outputCount, 0.0) {}

  void exec(EvoEngine *self, double *inputData) override {
    (void)self;
    if (!output.empty()) {
      output[0] = inputData[0] * 2.0;
    }
  }

  double *getOutput() override { return output.data(); }

  EvoEngine *reproduce(EvoEngine *mate) override {
    (void)mate;
    return new StubEngine(output.size());
  }

  void mutate() override {}

  void save(FILE *f) override { (void)f; }

  void load(FILE *f) override { (void)f; }

 private:
  std::vector<double> output;
};

class ThreadProbeEngine : public EvoEngine {
 public:
  ThreadProbeEngine(size_t outputCount,
                    int individualIndex,
                    ThreadProbeState *probeState,
                    bool sleepDuringExec)
      : output(outputCount, 0.0),
        individualIndex(individualIndex),
        probeState(probeState),
        sleepDuringExec(sleepDuringExec) {
    assert(probeState != nullptr);
  }

  void exec(EvoEngine *self, double *inputData) override {
    (void)self;
    this->probeState->noteEnter();
    if (this->sleepDuringExec) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (!this->output.empty()) {
      this->output[0] = (inputData[0] * 2.0) + (double)this->individualIndex;
    }
    this->probeState->perIndividualExecCount[(size_t)this->individualIndex]
        .fetch_add(1);
    this->probeState->noteExit();
  }

  double *getOutput() override { return this->output.data(); }

  EvoEngine *reproduce(EvoEngine *mate) override {
    (void)mate;
    return new ThreadProbeEngine(this->output.size(),
                                 this->individualIndex,
                                 this->probeState,
                                 this->sleepDuringExec);
  }

  void mutate() override {}
  void save(FILE *f) override { (void)f; }
  void load(FILE *f) override { (void)f; }

 private:
  std::vector<double> output;
  int individualIndex = 0;
  ThreadProbeState *probeState = nullptr;
  bool sleepDuringExec = false;
};

class IdentityEngine : public EvoEngine {
 public:
  explicit IdentityEngine(size_t outputCount) : output(outputCount, 0.0) {}

  void exec(EvoEngine *self, double *inputData) override {
    (void)self;
    if (!this->output.empty()) {
      this->output[0] = inputData[0];
    }
  }

  double *getOutput() override { return this->output.data(); }

  EvoEngine *reproduce(EvoEngine *mate) override {
    (void)mate;
    return new IdentityEngine(this->output.size());
  }

  void mutate() override {}
  void save(FILE *f) override { (void)f; }
  void load(FILE *f) override { (void)f; }

 private:
  std::vector<double> output;
};

class CpuBurnEngine : public EvoEngine {
 public:
  CpuBurnEngine(size_t outputCount, int individualIndex, int burnIterations)
      : output(outputCount, 0.0),
        individualIndex(individualIndex),
        burnIterations(burnIterations) {}

  void exec(EvoEngine *self, double *inputData) override {
    (void)self;

    double value = inputData[0] + (double)(this->individualIndex + 1) * 0.001;
    for (int i = 0; i < this->burnIterations; ++i) {
      // CPU-heavy deterministic workload to compare single vs multi-worker runs.
      double angle = value * 0.000001 + (double)i * 0.0001;
      value += std::sin(angle) * 0.6 + std::cos(angle * 1.7) * 0.4;
    }

    if (!this->output.empty()) {
      this->output[0] = value;
    }
  }

  double *getOutput() override { return this->output.data(); }

  EvoEngine *reproduce(EvoEngine *mate) override {
    (void)mate;
    return new CpuBurnEngine(this->output.size(),
                             this->individualIndex,
                             this->burnIterations);
  }

  void mutate() override {}
  void save(FILE *f) override { (void)f; }
  void load(FILE *f) override { (void)f; }

 private:
  std::vector<double> output;
  int individualIndex = 0;
  int burnIterations = 0;
};

double envDoubleOrDefault(const char *name, double defaultValue) {
  const char *value = getenv(name);
  if (value == nullptr || *value == '\0') {
    return defaultValue;
  }
  char *end = nullptr;
  double parsed = strtod(value, &end);
  if (end == value || (end != nullptr && *end != '\0') || !std::isfinite(parsed)) {
    return defaultValue;
  }
  return parsed;
}

double runCpuBurnBatchBenchmark(const char *workersValue,
                                int steps,
                                int burnIterationsPerExec) {
  ScopedEnvVar workers("RITA_EXEC_WORKERS");
  workers.set(workersValue);

  std::vector<std::unique_ptr<InterfaceManager>> managers;
  std::vector<std::unique_ptr<Evaluator>> evaluators;
  std::vector<interfaceManagerPtr> managerPtrs;
  std::vector<evaluatorPtr> evaluatorPtrs;
  managers.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluators.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  managerPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluatorPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);

  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++) {
    auto manager = std::make_unique<InterfaceManager>();
    auto evaluator = std::make_unique<Evaluator>(manager.get());
    InterfaceVariable *outVar = setupInterfaceManager(*manager);
    evaluator->addRule(buildNeutralRule(outVar));
    managerPtrs.push_back(manager.get());
    evaluatorPtrs.push_back(evaluator.get());
    managers.push_back(std::move(manager));
    evaluators.push_back(std::move(evaluator));
  }

  Evolver evolver(1, managerPtrs[0], evaluatorPtrs[0], nullptr);
  evolver.setIndividualContexts(managerPtrs, evaluatorPtrs);

  int outputCount = managerPtrs[0]->getNumElements(OUTPUT);
  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++) {
    evolver.replaceEngine(
        i,
        std::make_unique<CpuBurnEngine>((size_t)outputCount,
                                        i,
                                        burnIterationsPerExec));
  }

  evolver.restart();

  auto start = std::chrono::steady_clock::now();
  for (int step = 0; step < steps; ++step) {
    for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; ++i) {
      managerPtrs[(size_t)i]->setNumber((double)(step * 1000 + i), "in");
    }
    evolver.exec();
  }
  auto end = std::chrono::steady_clock::now();

  return std::chrono::duration<double, std::milli>(end - start).count();
}

}  // namespace

TEST_CASE("InterfaceManager isolates input and output buffers per individual") {
  InterfaceManager managerA;
  InterfaceManager managerB;
  (void)setupInterfaceManager(managerA);
  (void)setupInterfaceManager(managerB);

  managerA.setNumber(1.0, "in");
  managerB.setNumber(2.0, "in");

  double *inputA = managerA.getRawInputBuffer();
  double *inputB = managerB.getRawInputBuffer();

  CHECK(inputA[0] == doctest::Approx(1.0));
  CHECK(inputB[0] == doctest::Approx(2.0));

  double outputA[1] = {10.0};
  double outputB[1] = {20.0};
  managerA.setRawOutput(outputA);
  managerB.setRawOutput(outputB);

  double readA[1] = {0.0};
  double readB[1] = {0.0};
  managerA.getRawOutput(readA, 1);
  managerB.getRawOutput(readB, 1);

  CHECK(readA[0] == doctest::Approx(10.0));
  CHECK(readB[0] == doctest::Approx(20.0));
}

#ifndef NDEBUG
TEST_CASE("EvoProg blackboard is shared across programs") {
  EvoProg progA(1, 1, 1);
  EvoProg progB(1, 1, 1);

  REQUIRE(EvoProg::debugBlackboardSize() > 0);

  double *blackboard = EvoProg::debugBlackboardData();
  REQUIRE(blackboard != nullptr);

  blackboard[0] = 123.0;
  double snapshot[1] = {0.0};
  EvoProg::copyBlackboard(snapshot, 1);
  CHECK(snapshot[0] == doctest::Approx(123.0));

  (void)progA;
  (void)progB;
}
#endif

TEST_CASE("Evolver executes per-individual inputs/outputs and credits deterministically") {
  std::vector<std::unique_ptr<InterfaceManager>> managers;
  std::vector<std::unique_ptr<Evaluator>> evaluators;
  std::vector<interfaceManagerPtr> managerPtrs;
  std::vector<evaluatorPtr> evaluatorPtrs;
  managers.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluators.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  managerPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluatorPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);

  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++) {
    auto manager = std::make_unique<InterfaceManager>();
    auto evaluator = std::make_unique<Evaluator>(manager.get());
    InterfaceVariable *outVar = setupInterfaceManager(*manager);
    evaluator->addRule(buildOutputEqualsRule(outVar, 2.0));
    managerPtrs.push_back(manager.get());
    evaluatorPtrs.push_back(evaluator.get());
    managers.push_back(std::move(manager));
    evaluators.push_back(std::move(evaluator));
  }

  Evolver evolver(1, managerPtrs[0], evaluatorPtrs[0], nullptr);
  evolver.setIndividualContexts(managerPtrs, evaluatorPtrs);

  int outputCount = managerPtrs[0]->getNumElements(OUTPUT);
  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++) {
    evolver.replaceEngine(i, std::make_unique<StubEngine>(outputCount));
  }

  evolver.restart();

  managerPtrs[0]->setNumber(1.0, "in");
  managerPtrs[1]->setNumber(2.0, "in");
  evolver.exec();
  CHECK(evolver.getLastExecutedIndividual() == (NUM_INDIVIDUALS_IN_POPULATION - 1));
  CHECK(evolver.getCurrentIndividual() == 0);

  double output0[1] = {0.0};
  managerPtrs[0]->getRawOutput(output0, 1);
  CHECK(output0[0] == doctest::Approx(2.0));
  CHECK(evolver.getCredit(0) == doctest::Approx(1.0));

  double output1[1] = {0.0};
  managerPtrs[1]->getRawOutput(output1, 1);
  CHECK(output1[0] == doctest::Approx(4.0));
  CHECK(evolver.getCredit(1) == doctest::Approx(1.0 / 3.0));
}

TEST_CASE("Threaded batch execution runs each individual exactly once per step") {
  ScopedEnvVar workers("RITA_EXEC_WORKERS");
  workers.set("8");

  std::vector<std::unique_ptr<InterfaceManager>> managers;
  std::vector<std::unique_ptr<Evaluator>> evaluators;
  std::vector<interfaceManagerPtr> managerPtrs;
  std::vector<evaluatorPtr> evaluatorPtrs;
  managers.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluators.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  managerPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);
  evaluatorPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);

  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++) {
    auto manager = std::make_unique<InterfaceManager>();
    auto evaluator = std::make_unique<Evaluator>(manager.get());
    InterfaceVariable *outVar = setupInterfaceManager(*manager);
    evaluator->addRule(buildNeutralRule(outVar));
    managerPtrs.push_back(manager.get());
    evaluatorPtrs.push_back(evaluator.get());
    managers.push_back(std::move(manager));
    evaluators.push_back(std::move(evaluator));
  }

  Evolver evolver(1, managerPtrs[0], evaluatorPtrs[0], nullptr);
  evolver.setIndividualContexts(managerPtrs, evaluatorPtrs);

  ThreadProbeState probeState(NUM_INDIVIDUALS_IN_POPULATION);
  int outputCount = managerPtrs[0]->getNumElements(OUTPUT);
  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++) {
    evolver.replaceEngine(
        i,
        std::make_unique<ThreadProbeEngine>((size_t)outputCount,
                                            i,
                                            &probeState,
                                            true));
  }

  evolver.restart();
  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; ++i) {
    managerPtrs[(size_t)i]->setNumber((double)i, "in");
  }

  evolver.exec();

  for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; ++i) {
    CHECK(probeState.perIndividualExecCount[(size_t)i].load() == 1);
    double output[1] = {0.0};
    managerPtrs[(size_t)i]->getRawOutput(output, 1);
    CHECK(output[0] == doctest::Approx((double)(i * 3)));
  }
  CHECK(probeState.maxInFlight.load() >= 2);
  CHECK(evolver.getCurrentIndividual() == 0);
  CHECK(evolver.getLastExecutedIndividual() ==
        (NUM_INDIVIDUALS_IN_POPULATION - 1));
  CHECK(evolver.getExecCount() == 1);
}

TEST_CASE("Threaded batch execution is stable for repeated steps and worker env values") {
  const char *workerEnvValues[] = {"1", "8", "0", "not_a_number", "99999"};

  for (const char *workerValue : workerEnvValues) {
    CAPTURE(workerValue);
    ScopedEnvVar workers("RITA_EXEC_WORKERS");
    workers.set(workerValue);

    std::vector<std::unique_ptr<InterfaceManager>> managers;
    std::vector<std::unique_ptr<Evaluator>> evaluators;
    std::vector<interfaceManagerPtr> managerPtrs;
    std::vector<evaluatorPtr> evaluatorPtrs;
    managers.reserve(NUM_INDIVIDUALS_IN_POPULATION);
    evaluators.reserve(NUM_INDIVIDUALS_IN_POPULATION);
    managerPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);
    evaluatorPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);

    for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++) {
      auto manager = std::make_unique<InterfaceManager>();
      auto evaluator = std::make_unique<Evaluator>(manager.get());
      InterfaceVariable *outVar = setupInterfaceManager(*manager);
      evaluator->addRule(buildNeutralRule(outVar));
      managerPtrs.push_back(manager.get());
      evaluatorPtrs.push_back(evaluator.get());
      managers.push_back(std::move(manager));
      evaluators.push_back(std::move(evaluator));
    }

    Evolver evolver(1, managerPtrs[0], evaluatorPtrs[0], nullptr);
    evolver.setIndividualContexts(managerPtrs, evaluatorPtrs);

    ThreadProbeState probeState(NUM_INDIVIDUALS_IN_POPULATION);
    int outputCount = managerPtrs[0]->getNumElements(OUTPUT);
    for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++) {
      evolver.replaceEngine(
          i,
          std::make_unique<ThreadProbeEngine>((size_t)outputCount,
                                              i,
                                              &probeState,
                                              false));
    }

    evolver.restart();

    const int iterations = 12;
    for (int iteration = 0; iteration < iterations; ++iteration) {
      for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; ++i) {
        managerPtrs[(size_t)i]->setNumber((double)(iteration * 1000 + i), "in");
      }

      evolver.exec();

      for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; ++i) {
        CHECK(probeState.perIndividualExecCount[(size_t)i].load() ==
              (iteration + 1));
        double output[1] = {0.0};
        managerPtrs[(size_t)i]->getRawOutput(output, 1);
        CHECK(output[0] ==
              doctest::Approx((double)((iteration * 1000 + i) * 2 + i)));
      }
      CHECK(evolver.getLastExecutedIndividual() ==
            (NUM_INDIVIDUALS_IN_POPULATION - 1));
      CHECK(evolver.getCurrentIndividual() == 0);
    }
    CHECK(evolver.getExecCount() == iterations);
  }
}

TEST_CASE("Cross-individual scores stay deterministic across worker counts") {
  std::vector<double> singleWorkerScores;
  std::vector<double> multiWorkerScores;

  auto runAndCollectScores = [&](const char *workerCountValue,
                                 std::vector<double> *scoresOut) {
    ScopedEnvVar workers("RITA_EXEC_WORKERS");
    workers.set(workerCountValue);

    std::vector<std::unique_ptr<InterfaceManager>> managers;
    std::vector<std::unique_ptr<Evaluator>> evaluators;
    std::vector<interfaceManagerPtr> managerPtrs;
    std::vector<evaluatorPtr> evaluatorPtrs;
    std::vector<InterfaceVariable *> outputVariables;
    managers.reserve(NUM_INDIVIDUALS_IN_POPULATION);
    evaluators.reserve(NUM_INDIVIDUALS_IN_POPULATION);
    managerPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);
    evaluatorPtrs.reserve(NUM_INDIVIDUALS_IN_POPULATION);
    outputVariables.reserve(NUM_INDIVIDUALS_IN_POPULATION);

    for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++) {
      auto manager = std::make_unique<InterfaceManager>();
      auto evaluator = std::make_unique<Evaluator>(manager.get());
      InterfaceVariable *outVar = setupInterfaceManager(*manager);
      evaluator->addRule(buildNeutralRule(outVar));
      managerPtrs.push_back(manager.get());
      evaluatorPtrs.push_back(evaluator.get());
      outputVariables.push_back(outVar);
      managers.push_back(std::move(manager));
      evaluators.push_back(std::move(evaluator));
    }

    Evolver evolver(1, managerPtrs[0], evaluatorPtrs[0], nullptr);
    evolver.setIndividualContexts(managerPtrs, evaluatorPtrs);

    int outputCount = managerPtrs[0]->getNumElements(OUTPUT);
    for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; i++) {
      evolver.replaceEngine(
          i,
          std::make_unique<IdentityEngine>((size_t)outputCount));
    }

    evolver.restart();
    for (int i = 0; i < NUM_INDIVIDUALS_IN_POPULATION; ++i) {
      // Introduce ties to exercise tie handling in rank computation.
      managerPtrs[(size_t)i]->setNumber((double)(i % 7), "in");
    }

    evolver.exec();
    scoresOut->clear();
    scoresOut->reserve(NUM_INDIVIDUALS_IN_POPULATION);
    for (InterfaceVariable *outputVar : outputVariables) {
      scoresOut->push_back(outputVar->getCrossIndividualScore());
    }
  };

  runAndCollectScores("1", &singleWorkerScores);
  runAndCollectScores("8", &multiWorkerScores);

  REQUIRE(singleWorkerScores.size() == multiWorkerScores.size());
  for (size_t i = 0; i < singleWorkerScores.size(); ++i) {
    CHECK(singleWorkerScores[i] == doctest::Approx(multiWorkerScores[i]));
  }
}

TEST_CASE("Threaded benchmark showcases population-step speedup [perf]") {

  const unsigned int hardwareThreads = std::thread::hardware_concurrency();
  if (hardwareThreads < 2) {
    MESSAGE("Skipping perf benchmark: hardware_concurrency < 2.");
    return;
  }

  const unsigned int multiWorkers = std::min(8u, hardwareThreads);
  const std::string multiWorkersValue = std::to_string(multiWorkers);
  const int steps = 6;
  const int burnIterationsPerExec = 25000;

  auto medianMs = [&](const char *workersValue) {
    std::vector<double> samples;
    samples.reserve(3);
    for (int run = 0; run < 3; ++run) {
      samples.push_back(runCpuBurnBatchBenchmark(
          workersValue,
          steps,
          burnIterationsPerExec));
    }
    std::sort(samples.begin(), samples.end());
    return samples[1];
  };

  // Warm-up runs to reduce one-time setup noise from the measured samples.
  (void)runCpuBurnBatchBenchmark("1", 1, burnIterationsPerExec / 2);
  (void)runCpuBurnBatchBenchmark(multiWorkersValue.c_str(),
                                 1,
                                 burnIterationsPerExec / 2);

  const double singleWorkerMs = medianMs("1");
  const double multiWorkerMs = medianMs(multiWorkersValue.c_str());
  const double speedup = singleWorkerMs / multiWorkerMs;
  const double minExpectedSpeedup =
      envDoubleOrDefault("RITA_PERF_EXPECT_MIN_SPEEDUP", 1.05);

  CAPTURE(singleWorkerMs);
  CAPTURE(multiWorkerMs);
  CAPTURE(speedup);
  CAPTURE(minExpectedSpeedup);
  MESSAGE("Threaded speed benchmark: workers=1 took " << singleWorkerMs
          << " ms, workers=" << multiWorkersValue << " took "
          << multiWorkerMs << " ms, speedup=" << speedup << "x");

  CHECK(singleWorkerMs > 0.0);
  CHECK(multiWorkerMs > 0.0);
  CHECK(speedup >= minExpectedSpeedup);
}
