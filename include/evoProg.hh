/* ************************ EVOLUTIONARY PROGRAMMING - PROGRAM -
 * *********************************** */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include <instruction.hh>
#include <evoEngine.hh>
#include <ritaConfig.h>

#ifndef BLACKBOARD_SIZE
#define BLACKBOARD_SIZE 20
#endif
#define INITIAL_MEM_SIZE 20
#define MIN_INITIAL_NUM_INSTRUCTIONS 20

enum class mutateTypeT : std::uint8_t
{
  ADD_INSTRUCTION,
  REMOVE_INSTRUCTION,
  SUBSTITUTE_INSTRUCTION_BY_NEW_ONE,
  MUTATE_INSTRUCTION,
  REORDER_INSTRUCTION,
  ADD_MEM,
  REMOVE_MEM
};

constexpr std::array<mutateTypeT, 7> ALL_MUTATION_TYPES = {
    mutateTypeT::ADD_INSTRUCTION,
    mutateTypeT::REMOVE_INSTRUCTION,
    mutateTypeT::SUBSTITUTE_INSTRUCTION_BY_NEW_ONE,
    mutateTypeT::MUTATE_INSTRUCTION,
    mutateTypeT::REORDER_INSTRUCTION,
    mutateTypeT::ADD_MEM,
    mutateTypeT::REMOVE_MEM,
};

constexpr std::size_t MUTATION_TYPE_COUNT = ALL_MUTATION_TYPES.size();

// File format version written by EvoProg::saveIndividual / read by
// EvoProg::loadIndividual. Bump on any incompatible format change.
constexpr int RITA_INDIVIDUAL_FORMAT_VERSION = 1;

constexpr std::size_t mutateTypeToIndex(mutateTypeT type)
{
  return static_cast<std::size_t>(type);
}

class EvoProg : public EvoEngine
{
public:
  using InstructionPtr = std::unique_ptr<Instruction>;
  using InstructionStorage = std::vector<InstructionPtr>;

private:
  vector<double> input;
  static vector<double> blackboard;
  static std::vector<double> interestingConstants;
  static std::vector<double> defaultInputPositionWeights;
  static std::vector<double> defaultOutputPositionWeights;

  vector<double> mem;
  vector<double> output;
  int pc = 0;
  InstructionStorage instructions = InstructionStorage(MIN_INITIAL_NUM_INSTRUCTIONS);
  ritaEnvConfig runtimeConfig = {};
  std::vector<std::vector<double> *> inputArrays;
  std::vector<std::vector<double> *> outputArrays;
  std::vector<double> inputPositionWeights;
  std::vector<double> outputPositionWeights;
  InstructionSelectionProfile instructionSelectionProfile = {};
  void refreshIOArrays();
  int getInputArrayIndex(const vector<double> *array) const;
  int getOutputArrayIndex(const vector<double> *array) const;

public:
  EvoProg(unsigned int reasoningLevel,
          unsigned int inputSize,
          unsigned int outputSize);
  EvoProg(unsigned int reasoningLevel,
          unsigned int inputSize,
          unsigned int outputSize,
          const ritaEnvConfig &runtimeConfig);
  size_t getInputSize() const;
  static size_t getBlackboardSize();
  static size_t getConstantsSize();
  void copyInput(double *out, size_t maxCount) const;
  // Used by debug/snapshot APIs to export shared blackboard state safely.
  static void copyBlackboard(double *out, size_t maxCount);
  static void copyConstants(double *out, size_t maxCount);
  size_t getMemSize() const;
  size_t getOutputSize() const;
  size_t getInstructionCount() const;
  void copyMem(double *out, size_t maxCount) const;
  void copyOutput(double *out, size_t maxCount) const;
  void copyInstructionTypes(int *out, size_t maxCount) const;

private:
  EvoProg(unsigned int inputSize,
          const ritaEnvConfig &runtimeConfig,
          vector<double> mem,                  // create copy
          vector<double> output,               // create copy
          InstructionStorage instructions);    // take ownership
  template <typename T>
  static vector<T> combineVectors(const vector<T> &v1, const vector<T> &v2);

public:
  ~EvoProg() override = default;
  unsigned int getNumInstructions() { return this->instructions.size(); }
  InstructionStorage *getInstructions() { return &this->instructions; }
  const InstructionStorage *getInstructions() const { return &this->instructions; }
  vector<double> *getMem() { return &this->mem; }
#ifndef NDEBUG
  int debugGetInputArrayIndex(const vector<double> *array) const
  {
    return getInputArrayIndex(array);
  }
  int debugGetOutputArrayIndex(const vector<double> *array) const
  {
    return getOutputArrayIndex(array);
  }
  static double *debugBlackboardData() { return blackboard.data(); }
  static size_t debugBlackboardSize() { return blackboard.size(); }
  static void debugResetIOWeightsCache();
  static void debugResetMutationWeightsCache();
#endif
  static void setDefaultInterfaceImportance(const std::vector<double> &inputWeights,
                                            const std::vector<double> &outputWeights);
  EvoProg *clone();
  static EvoProg *combine(EvoProg *prog1, EvoProg *prog2);
  void mutate() override;

  /* EvoEngine Interface Implementation */
  void exec(EvoEngine *self, double *inputData) override;
  static void exec(EvoProg *prog, double *inputData);

  double *getOutput() override;

  EvoEngine *reproduce(EvoEngine *mate) override;
  EvoProg *reproduce(EvoProg *mate);

  void save(FILE *f) override;
  void load(FILE *f) override;

  // Individual serialization for deployment: writes/reads a versioned
  // text genome (RITA_INDIVIDUAL) — per instruction, the opcode and
  // (buffer, position) operand refs in the canonical getInputArrayIndex /
  // getOutputArrayIndex numbering. 0 on success, -1 on error; load
  // validates the whole file before touching the program.
  int saveIndividual(FILE *f);
  int loadIndividual(FILE *f);
};
