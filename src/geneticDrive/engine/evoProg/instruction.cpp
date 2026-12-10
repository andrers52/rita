#include <array>
#include <cstdlib>
#include <random>
#include <utility>

#include <definitions.hh>
#include <instruction.hh>
#include <instructionOpcodeProfile.hh>
#include <weighedRandomSelection.hh>

namespace {
enum instructionMutationTypeT
{
  MUTATE_INPUT0_ARRAY,
  MUTATE_INPUT0_POS,
  MUTATE_INPUT1_ARRAY,
  MUTATE_INPUT1_POS,
  MUTATE_OUTPUT_ARRAY,
  MUTATE_OUTPUT_POS,
  MUTATE_OPCODE,
  SWAP_INPUTS,
  NUM_INSTRUCTION_MUTATIONS
};

unsigned int pickWeightedPosition(const vector<double> *array,
                                  const std::vector<double> *weights)
{
  assert(array != nullptr);
  assert(!array->empty());
  if (weights == nullptr || weights->size() != array->size())
  {
    return (unsigned int)(rand() % array->size());
  }
  return (unsigned int)WeighedRandomSelection::pickIndex(*weights);
}

unsigned int pickPositionForArray(const vector<double> *array,
                                  const InstructionSelectionProfile *selectionProfile,
                                  bool isOutput)
{
  if (selectionProfile != nullptr)
  {
    if (!isOutput && array == selectionProfile->weightedInputBuffer)
    {
      return pickWeightedPosition(array, selectionProfile->inputPositionWeights);
    }
    if (isOutput && array == selectionProfile->weightedOutputBuffer)
    {
      return pickWeightedPosition(array, selectionProfile->outputPositionWeights);
    }
  }
  return (unsigned int)(rand() % array->size());
}

vector<double> *pickRandomArray(vector<vector<double> *> &arrays)
{
  assert(!arrays.empty());
  return arrays[rand() % arrays.size()];
}

instructionTypeT pickRandomInstructionType()
{
  return ALL_INSTRUCTION_TYPES[WeighedRandomSelection::pickIndex(
      DEFAULT_INSTRUCTION_OPCODE_PROFILE)];
}

instructionTypeT pickDifferentInstructionType(instructionTypeT currentType)
{
  if (INSTRUCTION_TYPE_COUNT <= 1)
  {
    return currentType;
  }

  instructionOpcodeWeights_t weightedWithoutCurrent = DEFAULT_INSTRUCTION_OPCODE_PROFILE;
  weightedWithoutCurrent[instructionTypeToIndex(currentType)] = 0.0;

  return ALL_INSTRUCTION_TYPES[WeighedRandomSelection::pickIndex(
      weightedWithoutCurrent,
      [&](size_t index)
      {
        return index == instructionTypeToIndex(currentType);
      })];
}
} // namespace

/******************************************************************************/
Instruction::Instruction(
    vector<vector<double> *> &inputArrays,
    vector<vector<double> *> &outputArrays,
    const InstructionSelectionProfile *selectionProfile)
{
  static thread_local std::mt19937 gen{std::random_device{}()};

  std::uniform_int_distribution<> input_dist(0, (int)inputArrays.size() - 1);
  this->inputArray0 = inputArrays[input_dist(gen)];
  this->inputArray1 = inputArrays[input_dist(gen)];

  this->inputArray0Pos =
      pickPositionForArray(this->inputArray0, selectionProfile, false);
  this->inputArray1Pos =
      pickPositionForArray(this->inputArray1, selectionProfile, false);

  std::uniform_int_distribution<> output_dist(0, (int)outputArrays.size() - 1);
  this->outputArray = outputArrays[output_dist(gen)];

  this->outputArrayPos =
      pickPositionForArray(this->outputArray, selectionProfile, true);

  this->instructionType = pickRandomInstructionType();
}

/******************************************************************************/
Instruction::Instruction(
    vector<double> *inputArray0,
    unsigned int inputArray0Pos,
    vector<double> *inputArray1,
    unsigned int inputArray1Pos,
    vector<double> *outputArray,
    unsigned int outputArrayPos,
    instructionTypeT instructionType)
{
  this->inputArray0 = inputArray0;
  this->inputArray0Pos = inputArray0Pos;
  this->inputArray1 = inputArray1;
  this->inputArray1Pos = inputArray1Pos;
  this->outputArray = outputArray;
  this->outputArrayPos = outputArrayPos;
  this->instructionType = instructionType;
}

/******************************************************************************/
std::unique_ptr<Instruction> Instruction::clone() const
{
  return std::make_unique<Instruction>(
      this->inputArray0,
      this->inputArray0Pos,
      this->inputArray1,
      this->inputArray1Pos,
      this->outputArray,
      this->outputArrayPos,
      this->instructionType);
}

/******************************************************************************/
std::unique_ptr<Instruction> Instruction::clone(const BufferMap &map) const
{
  auto remapPtr = [&](vector<double> *ptr) -> vector<double> * {
    if (ptr == map.parent1Mem || ptr == map.parent2Mem)
      return map.newMem;
    if (ptr == map.parent1Output || ptr == map.parent2Output)
      return map.newOutput;
    if ((map.newInput != nullptr) &&
        (ptr == map.parent1Input || ptr == map.parent2Input))
      return map.newInput;
    return ptr;
  };

  return std::make_unique<Instruction>(
      remapPtr(this->inputArray0),
      this->inputArray0Pos,
      remapPtr(this->inputArray1),
      this->inputArray1Pos,
      remapPtr(this->outputArray),
      this->outputArrayPos,
      this->instructionType);
}

/******************************************************************************/
bool Instruction::inputsAreIn(const vector<double> *buffer1,
                              const vector<double> *buffer2,
                              const vector<double> *buffer3,
                              const vector<double> *buffer4) const
{
  auto matches = [&](const vector<double> *ptr) {
    return ptr == buffer1 || ptr == buffer2 || ptr == buffer3 ||
           ptr == buffer4;
  };

  return matches(this->inputArray0) && matches(this->inputArray1);
}

/******************************************************************************/
void Instruction::mutate(vector<vector<double> *> &inputArrays,
                         vector<vector<double> *> &outputArrays,
                         const InstructionSelectionProfile *selectionProfile)
{
#ifndef NDEBUG
  assert(!inputArrays.empty());
  assert(!outputArrays.empty());
#endif

  instructionMutationTypeT mutation =
      (instructionMutationTypeT)(rand() % NUM_INSTRUCTION_MUTATIONS);

  switch (mutation)
  {
  case MUTATE_INPUT0_ARRAY:
    this->inputArray0 = pickRandomArray(inputArrays);
    this->inputArray0Pos =
        pickPositionForArray(this->inputArray0, selectionProfile, false);
    break;
  case MUTATE_INPUT0_POS:
    this->inputArray0Pos =
        pickPositionForArray(this->inputArray0, selectionProfile, false);
    break;
  case MUTATE_INPUT1_ARRAY:
    this->inputArray1 = pickRandomArray(inputArrays);
    this->inputArray1Pos =
        pickPositionForArray(this->inputArray1, selectionProfile, false);
    break;
  case MUTATE_INPUT1_POS:
    this->inputArray1Pos =
        pickPositionForArray(this->inputArray1, selectionProfile, false);
    break;
  case MUTATE_OUTPUT_ARRAY:
    this->outputArray = pickRandomArray(outputArrays);
    this->outputArrayPos =
        pickPositionForArray(this->outputArray, selectionProfile, true);
    break;
  case MUTATE_OUTPUT_POS:
    this->outputArrayPos =
        pickPositionForArray(this->outputArray, selectionProfile, true);
    break;
  case MUTATE_OPCODE:
    this->instructionType = pickDifferentInstructionType(this->instructionType);
    break;
  case SWAP_INPUTS:
    std::swap(this->inputArray0, this->inputArray1);
    std::swap(this->inputArray0Pos, this->inputArray1Pos);
    break;
  default:
    assert(false && "Instruction::mutate: invalid mutation type");
    break;
  }
}

/******************************************************************************/
int Instruction::exec()
{
  auto operation = instructionTypeToOperation[this->instructionType];
  return operation(*this);
}
