#include "doctest.h"
#include <atomic>
#include <array>
#include <algorithm>
#include <evoProg.hh>
#include <instruction.hh>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#ifndef NDEBUG
#include <evoProgDebugTrace.hh>
#endif

namespace {
struct EvoProgSnapshot {
  std::vector<double> mem;
  std::vector<double> output;
  std::vector<int> instructionTypes;
};

EvoProgSnapshot takeSnapshot(const EvoProg &prog) {
  EvoProgSnapshot snapshot;

  snapshot.mem.resize(prog.getMemSize());
  if (!snapshot.mem.empty()) {
    prog.copyMem(snapshot.mem.data(), snapshot.mem.size());
  }

  snapshot.output.resize(prog.getOutputSize());
  if (!snapshot.output.empty()) {
    prog.copyOutput(snapshot.output.data(), snapshot.output.size());
  }

  snapshot.instructionTypes.resize(prog.getInstructionCount());
  if (!snapshot.instructionTypes.empty()) {
    prog.copyInstructionTypes(snapshot.instructionTypes.data(),
                              snapshot.instructionTypes.size());
  }

  return snapshot;
}

std::vector<Instruction *> snapshotInstructionPointers(
    const EvoProg::InstructionStorage &instructions) {
  std::vector<Instruction *> snapshot;
  snapshot.reserve(instructions.size());
  for (const auto &instruction : instructions) {
    snapshot.push_back(instruction.get());
  }
  return snapshot;
}

std::vector<Instruction *> snapshotInstructionPointers(const EvoProg &prog) {
  return snapshotInstructionPointers(*prog.getInstructions());
}

void execProgForTest(EvoProg &prog, double *inputData, int individualId) {
#ifndef NDEBUG
  evoProgDebugTraceSetIndividual(individualId);
#endif
  EvoProg::exec(&prog, inputData);
}

void assertProgramInstructionBuffers(EvoProg &prog) {
#ifndef NDEBUG
  for (const auto &instruction : *prog.getInstructions()) {
    Instruction *instr = instruction.get();
    if (!instr) {
      continue;
    }
    CHECK(prog.debugGetInputArrayIndex(instr->getInputArray0()) >= 0);
    CHECK(prog.debugGetInputArrayIndex(instr->getInputArray1()) >= 0);
    CHECK(prog.debugGetOutputArrayIndex(instr->getOutputArray()) >= 0);
  }
#else
  (void)prog;
#endif
}

int findBurnCountForNextRandModulo(int modulo, int expectedValue) {
  srand(0);
  for (int burnCount = 0; burnCount < 2000000; ++burnCount) {
    if ((rand() % modulo) == expectedValue) {
      return burnCount;
    }
  }
  return -1;
}

void resetRandAndBurn(int burnCount) {
  srand(0);
  for (int i = 0; i < burnCount; ++i) {
    (void)rand();
  }
}

void assertProgramStillExecutes(EvoProg &prog, int individualId) {
  std::vector<double> input = {0.75, -0.5, 1.25};
  CHECK_NOTHROW(execProgForTest(prog, input.data(), individualId));
  assertProgramInstructionBuffers(prog);
}

void assertInstructionsUseExpectedBuffers(EvoProg &prog,
                                          int expectedInputBufferIndex,
                                          int expectedOutputBufferIndex) {
#ifndef NDEBUG
  for (const auto &instruction : *prog.getInstructions()) {
    Instruction *instr = instruction.get();
    if (!instr) {
      continue;
    }
    CHECK(prog.debugGetInputArrayIndex(instr->getInputArray0()) ==
          expectedInputBufferIndex);
    CHECK(prog.debugGetInputArrayIndex(instr->getInputArray1()) ==
          expectedInputBufferIndex);
    CHECK(prog.debugGetOutputArrayIndex(instr->getOutputArray()) ==
          expectedOutputBufferIndex);
  }
#else
  (void)prog;
  (void)expectedInputBufferIndex;
  (void)expectedOutputBufferIndex;
#endif
}

constexpr int kMutationTypeCount = static_cast<int>(MUTATION_TYPE_COUNT);

constexpr int mutationTypeValue(mutateTypeT type) {
  return static_cast<int>(mutateTypeToIndex(type));
}

constexpr std::array<const char *, 8> kIOWeightEnvNames = {
    "EVOPROG_DISABLE_AUX_BUFFERS",
    "EVOPROG_WEIGHT_INPUT_READ",
    "EVOPROG_WEIGHT_MEM_READ",
    "EVOPROG_WEIGHT_BLACKBOARD_READ",
    "EVOPROG_WEIGHT_CONSTANTS_READ",
    "EVOPROG_WEIGHT_OUTPUT_WRITE",
    "EVOPROG_WEIGHT_MEM_WRITE",
    "EVOPROG_WEIGHT_BLACKBOARD_WRITE",
};

constexpr std::array<const char *, MUTATION_TYPE_COUNT> kMutationWeightEnvNames = {
    "EVOPROG_MUTATION_WEIGHT_ADD_INSTRUCTION",
    "EVOPROG_MUTATION_WEIGHT_REMOVE_INSTRUCTION",
    "EVOPROG_MUTATION_WEIGHT_SUBSTITUTE_INSTRUCTION_BY_NEW_ONE",
    "EVOPROG_MUTATION_WEIGHT_MUTATE_INSTRUCTION",
    "EVOPROG_MUTATION_WEIGHT_REORDER_INSTRUCTION",
    "EVOPROG_MUTATION_WEIGHT_ADD_MEM",
    "EVOPROG_MUTATION_WEIGHT_REMOVE_MEM",
};

void resetMutationWeightCacheForTest() {
#ifndef NDEBUG
  EvoProg::debugResetMutationWeightsCache();
#endif
}

void resetIOWeightCacheForTest() {
#ifndef NDEBUG
  EvoProg::debugResetIOWeightsCache();
#endif
}

class ScopedIOWeightEnv {
 public:
  ScopedIOWeightEnv() {
    for (size_t i = 0; i < kIOWeightEnvNames.size(); ++i) {
      const char *name = kIOWeightEnvNames[i];
      const char *current = getenv(name);
      if (current != nullptr) {
        hadPrevious[i] = true;
        previousValues[i] = current;
      }
      unsetenv(name);
    }
    resetIOWeightCacheForTest();
  }

  ~ScopedIOWeightEnv() {
    for (size_t i = 0; i < kIOWeightEnvNames.size(); ++i) {
      const char *name = kIOWeightEnvNames[i];
      if (hadPrevious[i]) {
        setenv(name, previousValues[i].c_str(), 1);
      } else {
        unsetenv(name);
      }
    }
    resetIOWeightCacheForTest();
  }

  void setValue(const char *name, const char *value) {
    setenv(name, value, 1);
  }

 private:
  std::array<bool, kIOWeightEnvNames.size()> hadPrevious = {};
  std::array<std::string, kIOWeightEnvNames.size()> previousValues = {};
};

class ScopedMutationWeightEnv {
 public:
  ScopedMutationWeightEnv() {
    for (size_t i = 0; i < kMutationWeightEnvNames.size(); ++i) {
      const char *name = kMutationWeightEnvNames[i];
      const char *current = getenv(name);
      if (current != nullptr) {
        hadPrevious[i] = true;
        previousValues[i] = current;
      }
      unsetenv(name);
    }
    resetMutationWeightCacheForTest();
  }

  ~ScopedMutationWeightEnv() {
    for (size_t i = 0; i < kMutationWeightEnvNames.size(); ++i) {
      const char *name = kMutationWeightEnvNames[i];
      if (hadPrevious[i]) {
        setenv(name, previousValues[i].c_str(), 1);
      } else {
        unsetenv(name);
      }
    }
    resetMutationWeightCacheForTest();
  }

  void setWeight(const char *name, const char *value) {
    setenv(name, value, 1);
  }

  void setAll(const char *value) {
    for (const char *name : kMutationWeightEnvNames) {
      setWeight(name, value);
    }
  }

 private:
  std::array<bool, MUTATION_TYPE_COUNT> hadPrevious = {};
  std::array<std::string, MUTATION_TYPE_COUNT> previousValues = {};
};
} // namespace

TEST_CASE("EvoProg Initialization") {
  std::vector<double> input = {1.0, 2.0, 3.0};
  unsigned int outputSize = 2;
  unsigned int reasoningLevel = 2;
  EvoProg prog(reasoningLevel, input.size(), outputSize);

  CHECK(prog.getNumInstructions() == MIN_INITIAL_NUM_INSTRUCTIONS * reasoningLevel);
  CHECK(prog.getMem()->size() == INITIAL_MEM_SIZE);
  assertProgramInstructionBuffers(prog);
}

TEST_CASE("EvoProg Clone") {
  std::vector<double> input = {1.0, 2.0, 3.0};
  unsigned int outputSize = 2;
  unsigned int reasoningLevel = 1;
  EvoProg prog(reasoningLevel, input.size(), outputSize);

  EvoProg *cloned = prog.clone();

  CHECK(cloned->getNumInstructions() == prog.getNumInstructions());
  CHECK(cloned->getMem()->size() == prog.getMem()->size());
  assertProgramInstructionBuffers(prog);
  assertProgramInstructionBuffers(*cloned);

  delete cloned;
}

TEST_CASE("EvoProg Combine") {
  std::vector<double> input = {1.0, 2.0};
  unsigned int outputSize = 1;
  EvoProg *prog1 = new EvoProg(1, input.size(), outputSize);
  EvoProg *prog2 = new EvoProg(1, input.size(), outputSize);

  // Force different sizes for verify coverage if possible, but easier to just
  // check it runs
  EvoProg *combined = EvoProg::combine(prog1, prog2);

  CHECK(combined != nullptr);
  CHECK(combined->getInstructions()->size() >=
        prog1->getInstructions()->size());
  assertProgramInstructionBuffers(*prog1);
  assertProgramInstructionBuffers(*prog2);
  assertProgramInstructionBuffers(*combined);

  delete prog1;
  delete prog2;
  delete combined;
}

TEST_CASE("EvoProg auxiliary buffers are disabled when disable switch is on") {
  ScopedIOWeightEnv env;
  env.setValue("EVOPROG_DISABLE_AUX_BUFFERS", "1");
  env.setValue("EVOPROG_WEIGHT_INPUT_READ", "0");
  env.setValue("EVOPROG_WEIGHT_MEM_READ", "9");
  env.setValue("EVOPROG_WEIGHT_BLACKBOARD_READ", "9");
  env.setValue("EVOPROG_WEIGHT_CONSTANTS_READ", "9");
  env.setValue("EVOPROG_WEIGHT_OUTPUT_WRITE", "0");
  env.setValue("EVOPROG_WEIGHT_MEM_WRITE", "9");
  env.setValue("EVOPROG_WEIGHT_BLACKBOARD_WRITE", "9");
  resetIOWeightCacheForTest();

  EvoProg prog(1, 2, 1);
  assertInstructionsUseExpectedBuffers(prog, 0, 0);
}

TEST_CASE("EvoProg auxiliary buffers stay enabled when disable switch is off") {
  ScopedIOWeightEnv env;
  env.setValue("EVOPROG_DISABLE_AUX_BUFFERS", "0");
  env.setValue("EVOPROG_WEIGHT_INPUT_READ", "0");
  env.setValue("EVOPROG_WEIGHT_MEM_READ", "1");
  env.setValue("EVOPROG_WEIGHT_BLACKBOARD_READ", "0");
  env.setValue("EVOPROG_WEIGHT_CONSTANTS_READ", "0");
  env.setValue("EVOPROG_WEIGHT_OUTPUT_WRITE", "0");
  env.setValue("EVOPROG_WEIGHT_MEM_WRITE", "1");
  env.setValue("EVOPROG_WEIGHT_BLACKBOARD_WRITE", "0");
  resetIOWeightCacheForTest();

  EvoProg prog(1, 2, 1);
  assertInstructionsUseExpectedBuffers(prog, 1, 1);
}

TEST_CASE("EvoProg input and output positions use configured importance weights") {
  ScopedIOWeightEnv env;
  env.setValue("EVOPROG_DISABLE_AUX_BUFFERS", "1");
  resetIOWeightCacheForTest();

  EvoProg::setDefaultInterfaceImportance({4.0, 0.0}, {0.0, 6.0});
  EvoProg prog(1, 2, 2);

#ifndef NDEBUG
  for (const auto &instruction : *prog.getInstructions()) {
    Instruction *instr = instruction.get();
    if (!instr) {
      continue;
    }

    if (prog.debugGetInputArrayIndex(instr->getInputArray0()) == 0) {
      CHECK(instr->getInputArray0Pos() == 0);
    }
    if (prog.debugGetInputArrayIndex(instr->getInputArray1()) == 0) {
      CHECK(instr->getInputArray1Pos() == 0);
    }
    if (prog.debugGetOutputArrayIndex(instr->getOutputArray()) == 0) {
      CHECK(instr->getOutputArrayPos() == 1);
    }
  }
#endif

  EvoProg::setDefaultInterfaceImportance({}, {});
}

TEST_CASE("EvoProg input buffers are per-program") {
  EvoProg progA(1, 1, 1);
  EvoProg progB(1, 1, 1);

  double inputA[1] = {1.0};
  double inputB[1] = {2.0};
  double snapshotA[1] = {0.0};
  double snapshotB[1] = {0.0};

  execProgForTest(progA, inputA, 0);
  progA.copyInput(snapshotA, 1);
  CHECK(snapshotA[0] == doctest::Approx(1.0));

  execProgForTest(progB, inputB, 1);
  progA.copyInput(snapshotA, 1);
  progB.copyInput(snapshotB, 1);

  CHECK(snapshotA[0] == doctest::Approx(1.0));
  CHECK(snapshotB[0] == doctest::Approx(2.0));
}

TEST_CASE("EvoProg input buffers stay isolated across many individuals") {
  const unsigned int inputSize = 2;
  const unsigned int outputSize = 1;
  const int populationSize = 5;

  std::vector<EvoProg *> population;
  population.reserve(populationSize);
  for (int i = 0; i < populationSize; ++i) {
    population.push_back(new EvoProg(1, inputSize, outputSize));
  }

  for (int i = 0; i < populationSize; ++i) {
    double input[2] = {100.0 + (double)i, -100.0 - (double)i};
    execProgForTest(*population[i], input, 200 + i);
  }

  for (int i = 0; i < populationSize; ++i) {
    double snapshot[2] = {0.0, 0.0};
    population[i]->copyInput(snapshot, inputSize);
    CHECK(snapshot[0] == doctest::Approx(100.0 + (double)i));
    CHECK(snapshot[1] == doctest::Approx(-100.0 - (double)i));
  }

  for (EvoProg *prog : population) {
    delete prog;
  }
}

TEST_CASE("EvoProg clone keeps independent input buffer") {
  EvoProg parent(1, 1, 1);
  double parentInput[1] = {3.0};
  double cloneInput[1] = {7.0};
  double parentSnapshot[1] = {0.0};
  double cloneSnapshot[1] = {0.0};

  execProgForTest(parent, parentInput, 2);
  EvoProg *cloned = parent.clone();
  REQUIRE(cloned != nullptr);

  execProgForTest(*cloned, cloneInput, 3);
  parent.copyInput(parentSnapshot, 1);
  cloned->copyInput(cloneSnapshot, 1);

  CHECK(parentSnapshot[0] == doctest::Approx(3.0));
  CHECK(cloneSnapshot[0] == doctest::Approx(7.0));

  delete cloned;
}

TEST_CASE("EvoProg combine keeps parent input buffers independent") {
  EvoProg parentA(1, 1, 1);
  EvoProg parentB(1, 1, 1);
  double inputA[1] = {11.0};
  double inputB[1] = {22.0};
  double inputChild[1] = {33.0};
  double snapshotA[1] = {0.0};
  double snapshotB[1] = {0.0};
  double snapshotChild[1] = {0.0};

  execProgForTest(parentA, inputA, 4);
  execProgForTest(parentB, inputB, 5);

  EvoProg *child = EvoProg::combine(&parentA, &parentB);
  REQUIRE(child != nullptr);

  execProgForTest(*child, inputChild, 6);
  parentA.copyInput(snapshotA, 1);
  parentB.copyInput(snapshotB, 1);
  child->copyInput(snapshotChild, 1);

  CHECK(snapshotA[0] == doctest::Approx(11.0));
  CHECK(snapshotB[0] == doctest::Approx(22.0));
  CHECK(snapshotChild[0] == doctest::Approx(33.0));

  delete child;
}

TEST_CASE("EvoProg executes repeatedly without runtime errors") {
  const unsigned int inputSize = 3;
  const unsigned int outputSize = 2;
  EvoProg prog(2, inputSize, outputSize);

  std::vector<double> input(inputSize, 0.0);
  std::vector<double> output(outputSize, 0.0);
  assertProgramInstructionBuffers(prog);

  for (int step = 0; step < 300; ++step) {
    input[0] = std::sin(step * 0.1);
    input[1] = std::cos(step * 0.1);
    input[2] = (double)(step % 11) - 5.0;

    CHECK_NOTHROW(execProgForTest(prog, input.data(), 1000 + step));

    double *rawOutput = prog.getOutput();
    REQUIRE(rawOutput != nullptr);
    prog.copyOutput(output.data(), output.size());
    for (double value : output) {
      CHECK(std::isfinite(value));
    }
  }
}

TEST_CASE("EvoProg blackboard path stays finite under parallel execution") {
  ScopedIOWeightEnv env;
  env.setValue("EVOPROG_DISABLE_AUX_BUFFERS", "0");
  env.setValue("EVOPROG_WEIGHT_INPUT_READ", "0");
  env.setValue("EVOPROG_WEIGHT_MEM_READ", "0");
  env.setValue("EVOPROG_WEIGHT_BLACKBOARD_READ", "1");
  env.setValue("EVOPROG_WEIGHT_CONSTANTS_READ", "0");
  env.setValue("EVOPROG_WEIGHT_OUTPUT_WRITE", "0");
  env.setValue("EVOPROG_WEIGHT_MEM_WRITE", "0");
  env.setValue("EVOPROG_WEIGHT_BLACKBOARD_WRITE", "1");
  resetIOWeightCacheForTest();

  const int programCount = 32;
  const int workerCount = 8;
  const int iterationsPerProgram = 80;

  std::vector<std::unique_ptr<EvoProg>> programs;
  programs.reserve(programCount);
  for (int i = 0; i < programCount; ++i) {
    auto prog = std::make_unique<EvoProg>(1, 1, 1);
    assertInstructionsUseExpectedBuffers(*prog, 2, 2);
    programs.push_back(std::move(prog));
  }

  std::atomic<int> nextProgram(0);
  std::atomic<bool> sawNonFinite(false);

  std::vector<std::thread> workers;
  workers.reserve(workerCount);
  for (int workerIndex = 0; workerIndex < workerCount; ++workerIndex) {
    workers.emplace_back([&]() {
      while (true) {
        int programIndex = nextProgram.fetch_add(1);
        if (programIndex >= programCount) {
          return;
        }

        for (int iteration = 0; iteration < iterationsPerProgram; ++iteration) {
          double input[1] = {(double)(programIndex * 1000 + iteration)};
          execProgForTest(*programs[(size_t)programIndex],
                          input,
                          9000 + (programIndex * iterationsPerProgram) + iteration);
          double output[1] = {0.0};
          programs[(size_t)programIndex]->copyOutput(output, 1);
          if (!std::isfinite(output[0])) {
            sawNonFinite.store(true);
            return;
          }
        }
      }
    });
  }
  for (std::thread &worker : workers) {
    worker.join();
  }

  CHECK_FALSE(sawNonFinite.load());

  std::vector<double> blackboard(EvoProg::getBlackboardSize(), 0.0);
  EvoProg::copyBlackboard(blackboard.data(), blackboard.size());
  for (double value : blackboard) {
    CHECK(std::isfinite(value));
  }
}

TEST_CASE("EvoProg mutate keeps instruction wiring valid across many mutations") {
  srand(2026);

  EvoProg prog(1, 3, 2);
  std::vector<double> input = {0.0, 0.0, 0.0};

  for (int step = 0; step < 1500; ++step) {
    prog.mutate();
    CHECK(prog.getInstructionCount() > 0);
    assertProgramInstructionBuffers(prog);

    input[0] = step * 0.1;
    input[1] = -step * 0.05;
    input[2] = (double)((step % 9) - 4);
    CHECK_NOTHROW(execProgForTest(prog, input.data(), 3000 + step));
  }
}

TEST_CASE("EvoProg each mutation type applies expected structural behavior") {
  const unsigned int inputSize = 3;
  const unsigned int outputSize = 2;
  ScopedMutationWeightEnv mutationEnv;
  mutationEnv.setAll("1");
  resetMutationWeightCacheForTest();

  SUBCASE("ADD_INSTRUCTION inserts exactly one instruction") {
    EvoProg prog(1, inputSize, outputSize);
    const std::vector<Instruction *> before = snapshotInstructionPointers(prog);

    const int burnCount = findBurnCountForNextRandModulo(
        kMutationTypeCount,
        mutationTypeValue(mutateTypeT::ADD_INSTRUCTION));
    REQUIRE(burnCount >= 0);

    resetRandAndBurn(burnCount);
    CHECK((rand() % kMutationTypeCount) ==
          mutationTypeValue(mutateTypeT::ADD_INSTRUCTION));
    const size_t insertIndex = (size_t)(rand() % before.size());

    resetRandAndBurn(burnCount);
    prog.mutate();

    const auto &after = *prog.getInstructions();
    REQUIRE(after.size() == before.size() + 1);
    for (size_t i = 0; i < insertIndex; ++i) {
      CHECK(after[i].get() == before[i]);
    }
    CHECK(after[insertIndex] != nullptr);
    CHECK(std::find(before.begin(), before.end(), after[insertIndex].get()) ==
          before.end());
    for (size_t i = insertIndex + 1; i < after.size(); ++i) {
      CHECK(after[i].get() == before[i - 1]);
    }
    assertProgramStillExecutes(prog, 5001);
  }

  SUBCASE("REMOVE_INSTRUCTION removes exactly one instruction") {
    EvoProg prog(1, inputSize, outputSize);
    const std::vector<Instruction *> before = snapshotInstructionPointers(prog);
    REQUIRE(before.size() > 1);

    const int burnCount = findBurnCountForNextRandModulo(
        kMutationTypeCount,
        mutationTypeValue(mutateTypeT::REMOVE_INSTRUCTION));
    REQUIRE(burnCount >= 0);

    resetRandAndBurn(burnCount);
    CHECK((rand() % kMutationTypeCount) ==
          mutationTypeValue(mutateTypeT::REMOVE_INSTRUCTION));
    const size_t removeIndex = (size_t)(rand() % before.size());

    resetRandAndBurn(burnCount);
    prog.mutate();

    const auto &after = *prog.getInstructions();
    REQUIRE(after.size() == before.size() - 1);
    for (size_t i = 0; i < removeIndex; ++i) {
      CHECK(after[i].get() == before[i]);
    }
    for (size_t i = removeIndex; i < after.size(); ++i) {
      CHECK(after[i].get() == before[i + 1]);
    }
    assertProgramStillExecutes(prog, 5002);
  }

  SUBCASE("SUBSTITUTE_INSTRUCTION_BY_NEW_ONE replaces targeted null slot") {
    EvoProg prog(1, inputSize, outputSize);
    auto &instructions = *prog.getInstructions();

    const int burnCount = findBurnCountForNextRandModulo(
        kMutationTypeCount,
        mutationTypeValue(
            mutateTypeT::SUBSTITUTE_INSTRUCTION_BY_NEW_ONE));
    REQUIRE(burnCount >= 0);

    resetRandAndBurn(burnCount);
    CHECK((rand() % kMutationTypeCount) ==
          mutationTypeValue(
              mutateTypeT::SUBSTITUTE_INSTRUCTION_BY_NEW_ONE));
    const size_t replaceIndex = (size_t)(rand() % instructions.size());

    instructions[replaceIndex].reset();
    const std::vector<Instruction *> before =
        snapshotInstructionPointers(instructions);

    resetRandAndBurn(burnCount);
    prog.mutate();

    const auto &after = *prog.getInstructions();
    REQUIRE(after.size() == before.size());
    CHECK(after[replaceIndex] != nullptr);
    for (size_t i = 0; i < after.size(); ++i) {
      if (i == replaceIndex) {
        continue;
      }
      CHECK(after[i].get() == before[i]);
    }
    assertProgramStillExecutes(prog, 5003);
  }

  SUBCASE("MUTATE_INSTRUCTION mutates in place when instruction exists") {
    EvoProg prog(1, inputSize, outputSize);
    const std::vector<Instruction *> before = snapshotInstructionPointers(prog);

    const int burnCount = findBurnCountForNextRandModulo(
        kMutationTypeCount,
        mutationTypeValue(mutateTypeT::MUTATE_INSTRUCTION));
    REQUIRE(burnCount >= 0);

    resetRandAndBurn(burnCount);
    CHECK((rand() % kMutationTypeCount) ==
          mutationTypeValue(mutateTypeT::MUTATE_INSTRUCTION));
    const size_t mutateIndex = (size_t)(rand() % before.size());
    REQUIRE(before[mutateIndex] != nullptr);

    resetRandAndBurn(burnCount);
    prog.mutate();

    const auto &after = *prog.getInstructions();
    REQUIRE(after.size() == before.size());
    for (size_t i = 0; i < after.size(); ++i) {
      CHECK(after[i].get() == before[i]);
    }
    assertProgramStillExecutes(prog, 5004);
  }

  SUBCASE("MUTATE_INSTRUCTION creates a new instruction when slot is null") {
    EvoProg prog(1, inputSize, outputSize);
    auto &instructions = *prog.getInstructions();

    const int burnCount = findBurnCountForNextRandModulo(
        kMutationTypeCount,
        mutationTypeValue(mutateTypeT::MUTATE_INSTRUCTION));
    REQUIRE(burnCount >= 0);

    resetRandAndBurn(burnCount);
    CHECK((rand() % kMutationTypeCount) ==
          mutationTypeValue(mutateTypeT::MUTATE_INSTRUCTION));
    const size_t mutateIndex = (size_t)(rand() % instructions.size());

    instructions[mutateIndex].reset();
    const std::vector<Instruction *> before =
        snapshotInstructionPointers(instructions);

    resetRandAndBurn(burnCount);
    prog.mutate();

    const auto &after = *prog.getInstructions();
    REQUIRE(after.size() == before.size());
    CHECK(after[mutateIndex] != nullptr);
    for (size_t i = 0; i < after.size(); ++i) {
      if (i == mutateIndex) {
        continue;
      }
      CHECK(after[i].get() == before[i]);
    }
    assertProgramStillExecutes(prog, 5005);
  }

  SUBCASE("REORDER_INSTRUCTION swaps the two targeted indexes") {
    EvoProg prog(1, inputSize, outputSize);
    const std::vector<Instruction *> before = snapshotInstructionPointers(prog);

    const int burnCount = findBurnCountForNextRandModulo(
        kMutationTypeCount,
        mutationTypeValue(mutateTypeT::REORDER_INSTRUCTION));
    REQUIRE(burnCount >= 0);

    resetRandAndBurn(burnCount);
    CHECK((rand() % kMutationTypeCount) ==
          mutationTypeValue(mutateTypeT::REORDER_INSTRUCTION));
    const size_t indexA = (size_t)(rand() % before.size());
    const size_t indexB = (size_t)(rand() % before.size());

    resetRandAndBurn(burnCount);
    prog.mutate();

    const auto &after = *prog.getInstructions();
    REQUIRE(after.size() == before.size());
    for (size_t i = 0; i < after.size(); ++i) {
      if (i == indexA) {
        CHECK(after[i].get() == before[indexB]);
      } else if (i == indexB) {
        CHECK(after[i].get() == before[indexA]);
      } else {
        CHECK(after[i].get() == before[i]);
      }
    }
    assertProgramStillExecutes(prog, 5006);
  }

  SUBCASE("ADD_MEM appends one zeroed memory slot") {
    EvoProg prog(1, inputSize, outputSize);
    const std::vector<double> beforeMem = *prog.getMem();

    const int burnCount =
        findBurnCountForNextRandModulo(
            kMutationTypeCount,
            mutationTypeValue(mutateTypeT::ADD_MEM));
    REQUIRE(burnCount >= 0);

    resetRandAndBurn(burnCount);
    CHECK((rand() % kMutationTypeCount) ==
          mutationTypeValue(mutateTypeT::ADD_MEM));

    resetRandAndBurn(burnCount);
    prog.mutate();

    const std::vector<double> &afterMem = *prog.getMem();
    REQUIRE(afterMem.size() == beforeMem.size() + 1);
    for (size_t i = 0; i < beforeMem.size(); ++i) {
      CHECK(afterMem[i] == doctest::Approx(beforeMem[i]));
    }
    CHECK(afterMem.back() == doctest::Approx(0.0));
    assertProgramStillExecutes(prog, 5007);
  }

  SUBCASE("REMOVE_MEM removes the last memory slot when size is > 1") {
    EvoProg prog(1, inputSize, outputSize);
    const std::vector<double> beforeMem = *prog.getMem();
    REQUIRE(beforeMem.size() > 1);

    const int burnCount =
        findBurnCountForNextRandModulo(
            kMutationTypeCount,
            mutationTypeValue(mutateTypeT::REMOVE_MEM));
    REQUIRE(burnCount >= 0);

    resetRandAndBurn(burnCount);
    CHECK((rand() % kMutationTypeCount) ==
          mutationTypeValue(mutateTypeT::REMOVE_MEM));

    resetRandAndBurn(burnCount);
    prog.mutate();

    const std::vector<double> &afterMem = *prog.getMem();
    REQUIRE(afterMem.size() == beforeMem.size() - 1);
    for (size_t i = 0; i < afterMem.size(); ++i) {
      CHECK(afterMem[i] == doctest::Approx(beforeMem[i]));
    }
    assertProgramStillExecutes(prog, 5008);
  }
}

TEST_CASE("EvoProg mutating child does not alter parents") {
  srand(123456);

  const unsigned int inputSize = 3;
  const unsigned int outputSize = 2;

  EvoProg parentA(1, inputSize, outputSize);
  EvoProg parentB(1, inputSize, outputSize);

  EvoProgSnapshot beforeA = takeSnapshot(parentA);
  EvoProgSnapshot beforeB = takeSnapshot(parentB);
  assertProgramInstructionBuffers(parentA);
  assertProgramInstructionBuffers(parentB);

  EvoProg *child = parentA.reproduce(&parentB);
  REQUIRE(child != nullptr);
  child->mutate();

  EvoProgSnapshot afterA = takeSnapshot(parentA);
  EvoProgSnapshot afterB = takeSnapshot(parentB);
  assertProgramInstructionBuffers(*child);

  CHECK(beforeA.mem == afterA.mem);
  CHECK(beforeA.output == afterA.output);
  CHECK(beforeA.instructionTypes == afterA.instructionTypes);

  CHECK(beforeB.mem == afterB.mem);
  CHECK(beforeB.output == afterB.output);
  CHECK(beforeB.instructionTypes == afterB.instructionTypes);

  delete child;
}

TEST_CASE("EvoProg mutation weights can force a single mutation type via env") {
  ScopedMutationWeightEnv env;
  env.setAll("0");
  env.setWeight("EVOPROG_MUTATION_WEIGHT_ADD_MEM", "1");
  resetMutationWeightCacheForTest();

  srand(12345);
  EvoProg prog(1, 3, 2);
  const size_t initialInstructionCount = prog.getInstructionCount();
  size_t expectedMemSize = prog.getMemSize();

  for (int iteration = 0; iteration < 30; ++iteration) {
    prog.mutate();
    expectedMemSize++;
    CHECK(prog.getInstructionCount() == initialInstructionCount);
    CHECK(prog.getMemSize() == expectedMemSize);
  }
}

TEST_CASE("EvoProg mutation env weights bias mutation selection") {
  ScopedMutationWeightEnv env;
  env.setAll("0");
  env.setWeight("EVOPROG_MUTATION_WEIGHT_ADD_INSTRUCTION", "1");
  env.setWeight("EVOPROG_MUTATION_WEIGHT_ADD_MEM", "9");
  resetMutationWeightCacheForTest();

  srand(67890);
  EvoProg prog(1, 3, 2);
  int addInstructionCount = 0;
  int addMemCount = 0;
  const int totalMutations = 500;

  for (int iteration = 0; iteration < totalMutations; ++iteration) {
    const size_t beforeInstructionCount = prog.getInstructionCount();
    const size_t beforeMemSize = prog.getMemSize();
    prog.mutate();
    const size_t afterInstructionCount = prog.getInstructionCount();
    const size_t afterMemSize = prog.getMemSize();

    const bool wasAddInstruction =
        (afterInstructionCount == (beforeInstructionCount + 1)) &&
        (afterMemSize == beforeMemSize);
    const bool wasAddMem =
        (afterMemSize == (beforeMemSize + 1)) &&
        (afterInstructionCount == beforeInstructionCount);

    if (wasAddInstruction) {
      addInstructionCount++;
    } else if (wasAddMem) {
      addMemCount++;
    } else {
      FAIL("Unexpected mutation outcome under one-hot mutation weights");
    }
  }

  CHECK(addInstructionCount > 0);
  CHECK(addMemCount > 0);
  CHECK(addMemCount > addInstructionCount);
  CHECK((addMemCount * 3) >= addInstructionCount);
  CHECK((addMemCount + addInstructionCount) == totalMutations);
}
