/* ************************ EVOLUTIONARY PROGRAMMING - INSTRUCTION - *********************************** */

#pragma once

#include <array>
#include <cmath>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <vector>

using std::vector;

struct InstructionSelectionProfile
{
  const vector<double> *weightedInputBuffer = nullptr;
  const vector<double> *weightedOutputBuffer = nullptr;
  const std::vector<double> *inputPositionWeights = nullptr;
  const std::vector<double> *outputPositionWeights = nullptr;
};

int const MAX_JMP_SIZE = 10;

// Forward declaration
class Instruction;

// create an enum to hold the instructions
enum class instructionTypeT : std::uint8_t
{
  INC,
  DEC,
  ADD,
  SUB,
  MUL,
  DIV,
  INV,
  CHG_SIGN,
  ABS,
  SIN,
  COS,
  TANH,
  SOFTSIGN,
  SIGMOID,
  EXP,
  SQRT,
  LOG,
  MAX,
  MIN,
  COPY,
  SIGN,
  GT,
  LT,
  EQ,
  ROUND,
  JMP,
  JMP_GE,
  LOOP
};

constexpr std::array<instructionTypeT, 28> ALL_INSTRUCTION_TYPES = {
    instructionTypeT::INC,
    instructionTypeT::DEC,
    instructionTypeT::ADD,
    instructionTypeT::SUB,
    instructionTypeT::MUL,
    instructionTypeT::DIV,
    instructionTypeT::INV,
    instructionTypeT::CHG_SIGN,
    instructionTypeT::ABS,
    instructionTypeT::SIN,
    instructionTypeT::COS,
    instructionTypeT::TANH,
    instructionTypeT::SOFTSIGN,
    instructionTypeT::SIGMOID,
    instructionTypeT::EXP,
    instructionTypeT::SQRT,
    instructionTypeT::LOG,
    instructionTypeT::MAX,
    instructionTypeT::MIN,
    instructionTypeT::COPY,
    instructionTypeT::SIGN,
    instructionTypeT::GT,
    instructionTypeT::LT,
    instructionTypeT::EQ,
    instructionTypeT::ROUND,
    instructionTypeT::JMP,
    instructionTypeT::JMP_GE,
    instructionTypeT::LOOP,
};

constexpr size_t INSTRUCTION_TYPE_COUNT = ALL_INSTRUCTION_TYPES.size();

constexpr size_t instructionTypeToIndex(instructionTypeT type)
{
  return static_cast<size_t>(type);
}

// operation receives instruction and returns pc increment (0 if no jump)
typedef std::function<int(Instruction &)> operation_t;

#define safeNumber(x) (std::isnan(x) || std::isinf(x) ? 0.0 : x)

class Instruction
{
private:
  static int safeJumpOffset(double value)
  {
    if (!std::isfinite(value))
    {
      return 0;
    }

    double boundedJump =
        std::fmod(std::trunc(value), static_cast<double>(MAX_JMP_SIZE));
    if (!std::isfinite(boundedJump))
    {
      return 0;
    }

    return static_cast<int>(boundedJump);
  }

  static double safeLoopCounter(double value)
  {
    if (!std::isfinite(value))
    {
      return 0.0;
    }

    double truncatedValue = std::trunc(value);
    if (truncatedValue > static_cast<double>(std::numeric_limits<int>::max()))
    {
      return static_cast<double>(std::numeric_limits<int>::max());
    }
    if (truncatedValue < static_cast<double>(std::numeric_limits<int>::min()))
    {
      return static_cast<double>(std::numeric_limits<int>::min());
    }

    return truncatedValue;
  }

  vector<double> *inputArray0;
  unsigned int inputArray0Pos = 0;
  vector<double> *inputArray1;
  unsigned int inputArray1Pos = 0;
  vector<double> *outputArray;
  unsigned int outputArrayPos = 0;

  std::map<instructionTypeT, operation_t> instructionTypeToOperation = {
      {instructionTypeT::INC, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(instruction.safeOut() + 1.0);
         return 0;
       }},
      {instructionTypeT::DEC, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(instruction.safeOut() - 1.0);
         return 0;
       }},
      {instructionTypeT::ADD, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(instruction.safeIn0() + instruction.safeIn1());
         return 0;
       }},
      {instructionTypeT::SUB, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(instruction.safeIn0() - instruction.safeIn1());
         return 0;
       }},
      {instructionTypeT::MUL, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(instruction.safeIn0() * instruction.safeIn1());
         return 0;
       }},
      {instructionTypeT::DIV, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(instruction.safeIn0() / instruction.safeIn1());
         return 0;
       }},
      {instructionTypeT::INV, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(1.0 / instruction.safeIn0());
         return 0;
       }},
      {instructionTypeT::CHG_SIGN, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(-1.0 * instruction.safeIn0());
         return 0;
       }},
      {instructionTypeT::ABS, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(std::abs(instruction.safeIn0()));
         return 0;
       }},
      {instructionTypeT::SIN, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(std::sin(instruction.safeIn0()));
         return 0;
       }},
      {instructionTypeT::COS, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(std::cos(instruction.safeIn0()));
         return 0;
       }},
      {instructionTypeT::TANH, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(std::tanh(instruction.safeIn0()));
         return 0;
       }},
      {instructionTypeT::SOFTSIGN, [](Instruction &instruction)
       {
         double value = instruction.safeIn0();
         instruction.safeOut() = safeNumber(value / (1.0 + std::abs(value)));
         return 0;
       }},
      {instructionTypeT::SIGMOID, [](Instruction &instruction)
       {
         double value = instruction.safeIn0();
         if (value > 20.0)
         {
           value = 20.0;
         }
         else if (value < -20.0)
         {
           value = -20.0;
         }
         instruction.safeOut() = safeNumber(1.0 / (1.0 + std::exp(-value)));
         return 0;
       }},
      {instructionTypeT::EXP, [](Instruction &instruction)
       {
         double value = instruction.safeIn0();
         if (value > 20.0)
         {
           value = 20.0;
         }
         else if (value < -20.0)
         {
           value = -20.0;
         }
         instruction.safeOut() = safeNumber(std::exp(value));
         return 0;
       }},
      {instructionTypeT::SQRT, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(std::sqrt(instruction.safeIn0()));
         return 0;
       }},
      {instructionTypeT::LOG, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(std::log1p(std::abs(instruction.safeIn0())));
         return 0;
       }},
      {instructionTypeT::MAX, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(std::max(instruction.safeIn0(), instruction.safeIn1()));
         return 0;
       }},
      {instructionTypeT::MIN, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(std::min(instruction.safeIn0(), instruction.safeIn1()));
         return 0;
       }},
      {instructionTypeT::COPY, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(instruction.safeIn0());
         return 0;
       }},
      {instructionTypeT::SIGN, [](Instruction &instruction)
       {
         double value = instruction.safeIn0();
         if (std::isnan(value))
         {
           instruction.safeOut() = 0.0;
         }
         else
         {
           instruction.safeOut() = (value > 0.0) ? 1.0 : ((value < 0.0) ? -1.0 : 0.0);
         }
         return 0;
       }},
      {instructionTypeT::GT, [](Instruction &instruction)
       {
         instruction.safeOut() = (instruction.safeIn0() > instruction.safeIn1()) ? 1.0 : 0.0;
         return 0;
       }},
      {instructionTypeT::LT, [](Instruction &instruction)
       {
         instruction.safeOut() = (instruction.safeIn0() < instruction.safeIn1()) ? 1.0 : 0.0;
         return 0;
       }},
      {instructionTypeT::EQ, [](Instruction &instruction)
       {
         constexpr double EPSILON = 1e-9;
         instruction.safeOut() = (std::abs(instruction.safeIn0() - instruction.safeIn1()) <= EPSILON) ? 1.0 : 0.0;
         return 0;
       }},
      {instructionTypeT::ROUND, [](Instruction &instruction)
       {
         instruction.safeOut() = safeNumber(std::round(instruction.safeIn0()));
         return 0;
       }},
      {instructionTypeT::JMP, [](Instruction &instruction) { // jump num instructions
         return Instruction::safeJumpOffset(instruction.safeIn0());
       }},
      {instructionTypeT::JMP_GE, [](Instruction &instruction) { // jump next instruction if imput 0 >= input 1
         return (instruction.safeIn0() >= instruction.safeIn1())
                    ? 1
                    : 0;
       }},
      {instructionTypeT::LOOP, [](Instruction &instruction) { // loop back inputArray0Pos % MAX_JMP_SIZE is the jump, inputArray0Pos is num times, outputArrayPos is counter
         if (instruction.safeOut() <= 0)
         {
           instruction.safeOut() = safeLoopCounter(instruction.safeIn0());
           return 0; // loop end
         }
         instruction.safeOut()--;
         return -Instruction::safeJumpOffset(instruction.safeIn0());
       }}

  };
  instructionTypeT instructionType = instructionTypeT::INC;

public:
  Instruction(
      vector<vector<double> *> &inputArrays,
      vector<vector<double> *> &outputArrays,
      const InstructionSelectionProfile *selectionProfile = nullptr);

  Instruction(
      vector<double> *inputArray0,
      unsigned int inputArray0Pos,
      vector<double> *inputArray1,
      unsigned int inputArray1Pos,
      vector<double> *outputArray,
      unsigned int outputArrayPos,
      instructionTypeT instructionType);

public:
  instructionTypeT getInstructionType() const { return this->instructionType; }
  const vector<double> *getInputArray0() const { return this->inputArray0; }
  unsigned int getInputArray0Pos() const { return this->inputArray0Pos; }
  const vector<double> *getInputArray1() const { return this->inputArray1; }
  unsigned int getInputArray1Pos() const { return this->inputArray1Pos; }
  const vector<double> *getOutputArray() const { return this->outputArray; }
  unsigned int getOutputArrayPos() const { return this->outputArrayPos; }
  double safeIn0()
  {
    assert(this->inputArray0 != nullptr);
    assert(!this->inputArray0->empty());
    return (*this->inputArray0)[this->inputArray0Pos % this->inputArray0->size()];
  }

  double safeIn1()
  {
    assert(this->inputArray1 != nullptr);
    assert(!this->inputArray1->empty());
    return (*this->inputArray1)[this->inputArray1Pos % this->inputArray1->size()];
  }

  double &safeOut()
  {
    assert(this->outputArray != nullptr);
    assert(!this->outputArray->empty());
    return (*this->outputArray)[this->outputArrayPos % this->outputArray->size()];
  }

  struct BufferMap
  {
    vector<double> *newMem;
    vector<double> *newOutput;
    vector<double> *parent1Mem;
    vector<double> *parent1Output;
    vector<double> *parent2Mem;
    vector<double> *parent2Output;
    vector<double> *newInput = nullptr;
    vector<double> *parent1Input = nullptr;
    vector<double> *parent2Input = nullptr;
  };

  std::unique_ptr<Instruction> clone() const;
  std::unique_ptr<Instruction> clone(const BufferMap &map) const;
  void mutate(vector<vector<double> *> &inputArrays,
              vector<vector<double> *> &outputArrays,
              const InstructionSelectionProfile *selectionProfile = nullptr);
  bool inputsAreIn(const vector<double> *buffer1,
                   const vector<double> *buffer2,
                   const vector<double> *buffer3,
                   const vector<double> *buffer4) const;
  int exec();

  friend class InstructionTester;
};
