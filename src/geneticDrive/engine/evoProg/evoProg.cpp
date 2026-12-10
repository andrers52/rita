#include <algorithm>
#include <array>
#include <assert.h>
#include <memory>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>

#include <definitions.hh>
#include <evoProg.hh>
#include <ritaConfig.hh>
#include <weighedRandomSelection.hh>
#ifndef NDEBUG
#include <evoProgDebugTrace.hh>
#endif
#include <instruction.hh>

namespace
{
  std::mutex gBlackboardMutex;

  struct EvoProgIOWeights
  {
    size_t inputRead = 10;
    size_t memRead = 2;
    size_t blackboardRead = 1;
    size_t constantsRead = 2;
    size_t outputWrite = 10;
    size_t memWrite = 2;
    size_t blackboardWrite = 1;
  };

  EvoProgIOWeights ioWeightsFromConfig(const ritaEnvConfig &config)
  {
    EvoProgIOWeights weights = {};
    weights.inputRead = (size_t)config.evoProgIOWeights.inputRead;
    weights.memRead = (size_t)config.evoProgIOWeights.memRead;
    weights.blackboardRead = (size_t)config.evoProgIOWeights.blackboardRead;
    weights.constantsRead = (size_t)config.evoProgIOWeights.constantsRead;
    weights.outputWrite = (size_t)config.evoProgIOWeights.outputWrite;
    weights.memWrite = (size_t)config.evoProgIOWeights.memWrite;
    weights.blackboardWrite = (size_t)config.evoProgIOWeights.blackboardWrite;
    return weights;
  }

  using EvoProgMutationWeights = std::array<size_t, MUTATION_TYPE_COUNT>;

  EvoProgMutationWeights mutationWeightsFromConfig(const ritaEnvConfig &config)
  {
    return {
        (size_t)config.evoProgMutationWeights.addInstruction,
        (size_t)config.evoProgMutationWeights.removeInstruction,
        (size_t)config.evoProgMutationWeights.substituteInstructionByNewOne,
        (size_t)config.evoProgMutationWeights.mutateInstruction,
        (size_t)config.evoProgMutationWeights.reorderInstruction,
        (size_t)config.evoProgMutationWeights.addMem,
        (size_t)config.evoProgMutationWeights.removeMem,
    };
  }

  mutateTypeT pickWeightedMutationType(const ritaEnvConfig &config)
  {
    const EvoProgMutationWeights weights = mutationWeightsFromConfig(config);
    return ALL_MUTATION_TYPES[WeighedRandomSelection::pickIndexUsingRand(weights)];
  }

  void appendWeightedBuffer(std::vector<std::vector<double> *> &target,
                            std::vector<double> *buffer,
                            size_t weight)
  {
    if (buffer == nullptr || buffer->empty() || weight == 0)
    {
      return;
    }
    for (size_t count = 0; count < weight; count++)
    {
      target.push_back(buffer);
    }
  }
} // namespace

std::vector<double> EvoProg::defaultInputPositionWeights = {};
std::vector<double> EvoProg::defaultOutputPositionWeights = {};

/******************************************************************************/
EvoProg::EvoProg(unsigned int reasoningLevel,
                 unsigned int inputSize,
                 unsigned int outputSize)
    : EvoProg(reasoningLevel,
              inputSize,
              outputSize,
              RitaConfig::fromEnvironment())
{
}

/******************************************************************************/
EvoProg::EvoProg(unsigned int reasoningLevel,
                 unsigned int inputSize,
                 unsigned int outputSize,
                 const ritaEnvConfig &runtimeConfig)
{
  this->runtimeConfig = RitaConfig::sanitize(runtimeConfig);

  // Start memory at zero to reduce input-free behaviors caused by
  // self-generated random state.
  this->mem = std::vector<double>(INITIAL_MEM_SIZE, 0.0);

  // start output with zeros
  this->output = std::vector<double>(outputSize);

  this->input.assign(inputSize, 0.0);

  this->refreshIOArrays();
  assert(reasoningLevel >= 1);
  size_t instructionCount = MIN_INITIAL_NUM_INSTRUCTIONS * reasoningLevel;
  if (this->runtimeConfig.evoProgNumInstructions > 0)
  {
    instructionCount = this->runtimeConfig.evoProgNumInstructions;
  }
  this->instructions.clear();
  this->instructions.resize(instructionCount);
  // 2 - If the instruction returns a value, that will be added to the program
  // counter (pc).
  std::generate(this->instructions.begin(), this->instructions.end(),
                [&]()
                {
                  return std::make_unique<Instruction>(inputArrays,
                                                       outputArrays,
                                                       &this->instructionSelectionProfile);
                });
}

/******************************************************************************/
EvoProg::EvoProg(unsigned int inputSize,
                 const ritaEnvConfig &runtimeConfig,
                 vector<double> mem,                 // create copy
                 vector<double> output,              // create copy
                 InstructionStorage instructions)    // take ownership
{
  this->runtimeConfig = RitaConfig::sanitize(runtimeConfig);
  this->input.assign(inputSize, 0.0);
  this->mem = mem;
  this->output = output;
  this->instructions = std::move(instructions);

  this->refreshIOArrays();
}

void EvoProg::refreshIOArrays()
{
  const EvoProgIOWeights weights = ioWeightsFromConfig(this->runtimeConfig);

  this->inputArrays.clear();
  appendWeightedBuffer(this->inputArrays, &this->input, weights.inputRead);
  appendWeightedBuffer(this->inputArrays, &this->mem, weights.memRead);
  appendWeightedBuffer(this->inputArrays,
                       &EvoProg::blackboard,
                       weights.blackboardRead);
  appendWeightedBuffer(this->inputArrays,
                       &EvoProg::interestingConstants,
                       weights.constantsRead);
  if (this->inputArrays.empty())
  {
    if (!this->input.empty())
    {
      this->inputArrays.push_back(&this->input);
    }
    else if (!this->mem.empty())
    {
      this->inputArrays.push_back(&this->mem);
    }
    else if (!EvoProg::blackboard.empty())
    {
      this->inputArrays.push_back(&EvoProg::blackboard);
    }
    else if (!EvoProg::interestingConstants.empty())
    {
      this->inputArrays.push_back(&EvoProg::interestingConstants);
    }
  }

  this->outputArrays.clear();
  appendWeightedBuffer(this->outputArrays, &this->output, weights.outputWrite);
  appendWeightedBuffer(this->outputArrays, &this->mem, weights.memWrite);
  appendWeightedBuffer(this->outputArrays,
                       &EvoProg::blackboard,
                       weights.blackboardWrite);
  if (this->outputArrays.empty())
  {
    if (!this->output.empty())
    {
      this->outputArrays.push_back(&this->output);
    }
    else if (!this->mem.empty())
    {
      this->outputArrays.push_back(&this->mem);
    }
    else if (!EvoProg::blackboard.empty())
    {
      this->outputArrays.push_back(&EvoProg::blackboard);
    }
  }

#ifndef NDEBUG
  assert(!this->inputArrays.empty());
  assert(!this->outputArrays.empty());
#endif

  this->inputPositionWeights = EvoProg::defaultInputPositionWeights;
  if (this->inputPositionWeights.size() != this->input.size())
  {
    this->inputPositionWeights.assign(this->input.size(), 0.0);
  }

  this->outputPositionWeights = EvoProg::defaultOutputPositionWeights;
  if (this->outputPositionWeights.size() != this->output.size())
  {
    this->outputPositionWeights.assign(this->output.size(), 0.0);
  }

  this->instructionSelectionProfile.weightedInputBuffer = &this->input;
  this->instructionSelectionProfile.weightedOutputBuffer = &this->output;
  this->instructionSelectionProfile.inputPositionWeights =
      &this->inputPositionWeights;
  this->instructionSelectionProfile.outputPositionWeights =
      &this->outputPositionWeights;
}

/******************************************************************************/
EvoProg *EvoProg::clone()
{
  EvoProg *cloned =
      new EvoProg((unsigned int)this->input.size(),
                  this->runtimeConfig,
                  this->mem,
                  this->output,
                  {});

  cloned->instructions.clear();
  cloned->instructions.reserve(this->instructions.size());
  Instruction::BufferMap cloneMap = {
      &cloned->mem,
      &cloned->output,
      &this->mem,
      &this->output,
      &this->mem,
      &this->output,
      &cloned->input,
      &this->input,
      &this->input};
  for (const auto &instr : this->instructions)
  {
    if (instr)
    {
      cloned->instructions.push_back(instr->clone(cloneMap));
    }
    else
    {
      cloned->instructions.push_back(nullptr);
    }
  }

  return cloned;
}

/******************************************************************************/
size_t EvoProg::getInputSize() const
{
  return this->input.size();
}

/******************************************************************************/
size_t EvoProg::getBlackboardSize()
{
  return EvoProg::blackboard.size();
}

/******************************************************************************/
size_t EvoProg::getConstantsSize()
{
  return EvoProg::interestingConstants.size();
}

/******************************************************************************/
void EvoProg::copyInput(double *out, size_t maxCount) const
{
  if (!out || maxCount == 0)
    return;
  size_t count = this->input.size();
  if (count > maxCount)
    count = maxCount;
  memcpy(out, this->input.data(), count * sizeof(double));
}

/******************************************************************************/
void EvoProg::copyBlackboard(double *out, size_t maxCount)
{
  // Not part of execution flow; used by debug/snapshot exporters that need
  // bounded read-only access to the shared blackboard buffer.
  if (!out || maxCount == 0)
    return;
  std::lock_guard<std::mutex> lock(gBlackboardMutex);
  size_t count = EvoProg::blackboard.size();
  if (count > maxCount)
    count = maxCount;
  memcpy(out, EvoProg::blackboard.data(), count * sizeof(double));
}

/******************************************************************************/
void EvoProg::copyConstants(double *out, size_t maxCount)
{
  if (!out || maxCount == 0)
    return;
  size_t count = EvoProg::interestingConstants.size();
  if (count > maxCount)
    count = maxCount;
  memcpy(out, EvoProg::interestingConstants.data(), count * sizeof(double));
}

/******************************************************************************/
size_t EvoProg::getMemSize() const
{
  return this->mem.size();
}

/******************************************************************************/
size_t EvoProg::getOutputSize() const
{
  return this->output.size();
}

/******************************************************************************/
size_t EvoProg::getInstructionCount() const
{
  return this->instructions.size();
}

/******************************************************************************/
void EvoProg::copyMem(double *out, size_t maxCount) const
{
  if (!out || maxCount == 0)
    return;
  size_t count = this->mem.size();
  if (count > maxCount)
    count = maxCount;
  memcpy(out, this->mem.data(), count * sizeof(double));
}

/******************************************************************************/
void EvoProg::copyOutput(double *out, size_t maxCount) const
{
  if (!out || maxCount == 0)
    return;
  size_t count = this->output.size();
  if (count > maxCount)
    count = maxCount;
  memcpy(out, this->output.data(), count * sizeof(double));
}

/******************************************************************************/
void EvoProg::copyInstructionTypes(int *out, size_t maxCount) const
{
  if (!out || maxCount == 0)
    return;
  size_t count = this->instructions.size();
  if (count > maxCount)
    count = maxCount;
  for (size_t i = 0; i < count; i++)
  {
    const auto &instr = this->instructions[i];
    out[i] = instr ? static_cast<int>(instr->getInstructionType()) : -1;
  }
}

/******************************************************************************/
template <typename T>
vector<T> EvoProg::combineVectors(const vector<T> &v1, const vector<T> &v2)
{
  vector<T> newVector(std::max(v1.size(), v2.size()));

  for (size_t i = 0; i < newVector.size(); i++)
  {
    if (i >= v1.size())
    {
      newVector.at(i) = v2[i];
      continue;
    }
    if (i >= v2.size())
    {
      newVector.at(i) = v1[i];
      continue;
    }
    // randomly select one instruction from any of the programs
    newVector.at(i) = (rand() % 2) ? v1[i] : v2[i];
  }

  return newVector;
}

/******************************************************************************/
EvoProg *EvoProg::combine(EvoProg *prog1, EvoProg *prog2)
{
  vector<double> newMem =
      EvoProg::combineVectors(prog1->mem, prog2->mem);

  unsigned int inputSize =
      (unsigned int)std::max(prog1->input.size(), prog2->input.size());

  EvoProg *combined =
      new EvoProg(inputSize,
                  prog1->runtimeConfig,
                  newMem,
                  prog1->output,
                  {});
  const size_t newInstructionCount =
      std::max(prog1->instructions.size(), prog2->instructions.size());
  combined->instructions.clear();
  combined->instructions.reserve(newInstructionCount);
  Instruction::BufferMap combineMap = {
      &combined->mem,
      &combined->output,
      &prog1->mem,
      &prog1->output,
      &prog2->mem,
      &prog2->output,
      &combined->input,
      &prog1->input,
      &prog2->input};
  for (size_t index = 0; index < newInstructionCount; index++)
  {
    Instruction *instr = nullptr;
    if (index >= prog1->instructions.size())
    {
      instr = prog2->instructions[index].get();
    }
    else if (index >= prog2->instructions.size())
    {
      instr = prog1->instructions[index].get();
    }
    else
    {
      instr = (rand() % 2) ? prog1->instructions[index].get()
                           : prog2->instructions[index].get();
    }

    if (instr)
    {
      combined->instructions.push_back(instr->clone(combineMap));
    }
    else
    {
      combined->instructions.push_back(nullptr);
    }
  }

  return combined;
}
/******************************************************************************/
void EvoProg::mutate()
{
  mutateTypeT mutation = pickWeightedMutationType(this->runtimeConfig);

#ifndef NDEBUG
  assert(!this->inputArrays.empty());
  assert(!this->outputArrays.empty());
#endif

  switch (mutation)
  {
  case mutateTypeT::ADD_INSTRUCTION:
  {
    /* The place is drawn before the new instruction, whose constructor draws
       numbers of its own: as two arguments of one call, the order of the two
       draws would be the compiler's choice (GCC built the instruction first). */
    const size_t index = (size_t)(rand() % this->instructions.size());
    auto instruction = std::make_unique<Instruction>(
        this->inputArrays,
        this->outputArrays,
        &this->instructionSelectionProfile);
    this->instructions.insert(this->instructions.begin() + (std::ptrdiff_t)index,
                              std::move(instruction));
    break;
  }
  case mutateTypeT::REMOVE_INSTRUCTION:
  {
    if (this->instructions.size() > 1)
    {
      size_t index = rand() % this->instructions.size();
      this->instructions.erase(this->instructions.begin() + index);
    }
    break;
  }
  case mutateTypeT::SUBSTITUTE_INSTRUCTION_BY_NEW_ONE:
  {
    size_t index = rand() % this->instructions.size();
    this->instructions[index] =
        std::make_unique<Instruction>(this->inputArrays,
                                      this->outputArrays,
                                      &this->instructionSelectionProfile);
    break;
  }
  case mutateTypeT::MUTATE_INSTRUCTION:
  {
    size_t index = rand() % this->instructions.size();
    Instruction *instruction = this->instructions[index].get();
    if (instruction == nullptr)
    {
      this->instructions[index] =
          std::make_unique<Instruction>(this->inputArrays,
                                        this->outputArrays,
                                        &this->instructionSelectionProfile);
    }
    else
    {
      instruction->mutate(this->inputArrays,
                          this->outputArrays,
                          &this->instructionSelectionProfile);
    }
    break;
  }
  case mutateTypeT::REORDER_INSTRUCTION:
    std::swap(this->instructions[rand() % this->instructions.size()],
              this->instructions[rand() % this->instructions.size()]);
    break;
  case mutateTypeT::ADD_MEM:
    this->mem.push_back(0);
    break;
  case mutateTypeT::REMOVE_MEM:
    if (this->mem.size() > 1)
      this->mem.pop_back();
    break;
  default:
    assert(false && "EvoProg::mutate: invalid mutation type");
    break;
  }

  // return this;
}

// *** init static vars ***

std::vector<double> EvoProg::blackboard(BLACKBOARD_SIZE);

// Nature occurring constants, added as imput so that the artificial evolution
// do not need to rediscover them everytime
std::vector<double> EvoProg::interestingConstants = {
    // *** TODO: ADD PHYSICS CONSTANTS:
    // https://en.wikipedia.org/wiki/Physical_constant ***
    // Mathematical constants ->
    // https://en.wikipedia.org/wiki/Mathematical_constant
    0,            // Zero
    1,            // One
    3.1415926535, // Pi
    2.7182818284, // e
    1.4142135623, // Pythagoras' constant, square root of 2
    1.7320508075, // Theodorus' constant, square root of 3
    2.2360679774, // square root of 5
    0.5772156649, // Euler–Mascheroni constant
    1.6180339887, // Golden ratio
    0.2614972128, // Meissel–Mertens constant
    0.2801694990, // Bernstein's constant
    0.3036630028, // Gauss–Kuzmin–Wirsing constant
    0.3532363718, // Hafner–Sarnak–McCurley constant
    0.5,          // Landau's constant
    0.5671432904, // Omega constant
    0.6243299885, // Golomb–Dickman constant
    0.6434105462, // Cahen's constant
    0.6601618158, // Twin prime constant
    0.6627434193, // Laplace limit
    0.70258,      // Embree–Trefethen constant
    0.7642236535, // Landau–Ramanujan constant
    0.8093940205, // Alladi–Grinstead constant
    0.87058838,   // Brun's constant for prime quadruplets
    0.9159655941, // Catalan's constant
    1.0986858055, // Lengyel's constant
    1.13198824,   // Viswanath's constant
    1.2020569031, // Apéry's constant
    1.3035772690, // Conway's constant
    1.3063778838, // Mills' constant
    1.3247179572, // Plastic constant
    1.4513692348, // Ramanujan–Soldner constant
    1.4560749485, // Backhouse's constant
    1.4670780794, // Porter's constant
    1.5396007178, // Lieb's square ice constant
    1.6066951524, // Erdős–Borwein constant
    1.7052111401, // Niven's constant
    1.9021605831, // Brun's constant
    2.2955871493, // Universal parabolic constant
    2.5029078750, // Feigenbaum constant
    2.5849817595, // Sierpiński's constant
    2.6854520010, // Khinchin's constant
    2.8077702420, // Fransén–Robinson constant
    3.2758229187, // Lévy's constant
    3.3598856662, // Reciprocal Fibonacci constant
    4.6692016091, // Feigenbaum constant
    112,          // Nautilus shell
};

/******************************************************************************/
void EvoProg::exec(EvoProg *prog, double *inputData)
{
  // copy input data
  // Assuming input size matches. If not, this is a potential issue, but for now trusting the setup.
  for (size_t i = 0; i < prog->input.size(); ++i)
  {
    prog->input[i] = inputData[i];
  }

  // Reset outputs every execution so programs must actively write outputs
  // from current inputs/state.
  std::fill(prog->output.begin(), prog->output.end(), 0.0);

  // reset pc
  prog->pc = 0;

  // Execute instructions
  // Limit execution steps to avoid infinite loops if needed, or rely on internal jumps being reasonable?
  // For genetic programming, usually there's a limit.
  // Let's assume for now we run through until pc >= size.
  // Add a MAX_CYCLES check to prevent infinite loops.
  const int instructionCount = static_cast<int>(prog->instructions.size());
  int max_cycles = instructionCount * 2;
  int cycles = 0;

  while (prog->pc >= 0 && prog->pc < instructionCount && cycles < max_cycles)
  {
    Instruction *instr = prog->instructions[(size_t)prog->pc].get();
    bool touchesSharedBlackboard =
        (instr->getInputArray0() == &EvoProg::blackboard) ||
        (instr->getInputArray1() == &EvoProg::blackboard) ||
        (instr->getOutputArray() == &EvoProg::blackboard);
#ifndef NDEBUG
    int pc = prog->pc;
    double input0Value = 0.0;
    double input1Value = 0.0;
#endif
    int jump = 0;
    if (touchesSharedBlackboard)
    {
      // Blackboard is global across individuals. In parallel population
      // execution, protect instruction-level access to avoid races.
      std::lock_guard<std::mutex> lock(gBlackboardMutex);
#ifndef NDEBUG
      input0Value = instr->safeIn0();
      input1Value = instr->safeIn1();
#endif
      jump = instr->exec();
    }
    else
    {
#ifndef NDEBUG
      input0Value = instr->safeIn0();
      input1Value = instr->safeIn1();
#endif
      jump = instr->exec();
    }
#ifndef NDEBUG
    double outputValue = instr->safeOut();
    evoProgDebugTraceRecord(prog, instr, pc, input0Value, input1Value, outputValue);
#endif
    prog->pc += 1 + jump;
    if (prog->pc < 0)
    {
      prog->pc = 0;
    }
    cycles++;
  }
}

/******************************************************************************/
void EvoProg::exec(EvoEngine *self, double *inputData)
{
  EvoProg::exec((EvoProg *)self, inputData);
}

/******************************************************************************/
double *EvoProg::getOutput()
{
  return this->output.data();
}

/******************************************************************************/
EvoProg *EvoProg::reproduce(EvoProg *mate)
{
  return EvoProg::combine(this, mate);
}

/******************************************************************************/
EvoEngine *EvoProg::reproduce(EvoEngine *mate)
{
  return this->reproduce((EvoProg *)mate);
}

/******************************************************************************/
void EvoProg::save(FILE *f)
{
  (void)this->saveIndividual(f);
}

/******************************************************************************/
void EvoProg::load(FILE *f)
{
  (void)this->loadIndividual(f);
}

/******************************************************************************/
int EvoProg::saveIndividual(FILE *f)
{
  if (f == nullptr)
  {
    return -1;
  }

  // Text genome, one instruction per line: opcode, then each operand as
  // (buffer, position) in the canonical getInputArrayIndex /
  // getOutputArrayIndex numbering (inputs: 0=input 1=mem 2=blackboard
  // 3=constants; outputs: 0=output 1=mem 2=blackboard). Buffer identity,
  // not the weighted inputArrays ordering, is what must survive across
  // hosts and runs.
  if (fprintf(f, "RITA_INDIVIDUAL %d\n", RITA_INDIVIDUAL_FORMAT_VERSION) < 0)
  {
    return -1;
  }
  if (fprintf(f, "instructions %zu\n", this->instructions.size()) < 0)
  {
    return -1;
  }
  for (const InstructionPtr &instruction : this->instructions)
  {
    if (instruction == nullptr)
    {
      return -1;
    }
    const int in0Array =
        this->getInputArrayIndex(instruction->getInputArray0());
    const int in1Array =
        this->getInputArrayIndex(instruction->getInputArray1());
    const int outArray =
        this->getOutputArrayIndex(instruction->getOutputArray());
    if (in0Array < 0 || in1Array < 0 || outArray < 0)
    {
      return -1;
    }
    if (fprintf(f, "%d %d %u %d %u %d %u\n",
                static_cast<int>(instruction->getInstructionType()),
                in0Array, instruction->getInputArray0Pos(),
                in1Array, instruction->getInputArray1Pos(),
                outArray, instruction->getOutputArrayPos()) < 0)
    {
      return -1;
    }
  }
  return 0;
}

/******************************************************************************/
int EvoProg::loadIndividual(FILE *f)
{
  if (f == nullptr)
  {
    return -1;
  }

  char magic[32] = {};
  unsigned int formatVersion = 0;
  if (fscanf(f, "%31s %u", magic, &formatVersion) != 2 ||
      std::string(magic) != "RITA_INDIVIDUAL" ||
      formatVersion != static_cast<unsigned int>(
                           RITA_INDIVIDUAL_FORMAT_VERSION))
  {
    return -1;
  }

  char keyword[32] = {};
  size_t instructionCount = 0;
  if (fscanf(f, "%31s %zu", keyword, &instructionCount) != 2 ||
      std::string(keyword) != "instructions")
  {
    return -1;
  }

  struct SerializedInstruction
  {
    int type;
    int in0Array;
    unsigned int in0Pos;
    int in1Array;
    unsigned int in1Pos;
    int outArray;
    unsigned int outPos;
  };

  std::vector<SerializedInstruction> parsed;
  parsed.reserve(instructionCount);
  for (size_t i = 0; i < instructionCount; ++i)
  {
    SerializedInstruction instruction = {};
    if (fscanf(f, "%d %d %u %d %u %d %u",
               &instruction.type,
               &instruction.in0Array, &instruction.in0Pos,
               &instruction.in1Array, &instruction.in1Pos,
               &instruction.outArray, &instruction.outPos) != 7)
    {
      return -1;
    }
    if (instruction.type < 0 ||
        instruction.type > static_cast<int>(instructionTypeT::LOOP))
    {
      return -1;
    }
    parsed.push_back(instruction);
  }

  // Validate every operand against this program's buffers before
  // touching it: a rejected file leaves the individual unchanged.
  auto validInputRef = [this](int arrayIndex, unsigned int position)
  {
    size_t size = 0;
    switch (arrayIndex)
    {
      case 0: size = this->input.size(); break;
      case 1: size = this->mem.size(); break;
      case 2: size = EvoProg::blackboard.size(); break;
      case 3: size = EvoProg::interestingConstants.size(); break;
      default: return false;
    }
    return position < size;
  };
  auto validOutputRef = [this](int arrayIndex, unsigned int position)
  {
    size_t size = 0;
    switch (arrayIndex)
    {
      case 0: size = this->output.size(); break;
      case 1: size = this->mem.size(); break;
      case 2: size = EvoProg::blackboard.size(); break;
      default: return false;
    }
    return position < size;
  };
  for (const SerializedInstruction &instruction : parsed)
  {
    if (!validInputRef(instruction.in0Array, instruction.in0Pos) ||
        !validInputRef(instruction.in1Array, instruction.in1Pos) ||
        !validOutputRef(instruction.outArray, instruction.outPos))
    {
      return -1;
    }
  }

  auto resolveInput = [this](int arrayIndex) -> vector<double> *
  {
    switch (arrayIndex)
    {
      case 0: return &this->input;
      case 1: return &this->mem;
      case 2: return &EvoProg::blackboard;
      default: return &EvoProg::interestingConstants;
    }
  };
  auto resolveOutput = [this](int arrayIndex) -> vector<double> *
  {
    switch (arrayIndex)
    {
      case 0: return &this->output;
      case 1: return &this->mem;
      default: return &EvoProg::blackboard;
    }
  };

  // Build fully, then swap, so a bad allocation mid-way still leaves the
  // previous program in place.
  InstructionStorage replacement;
  replacement.reserve(parsed.size());
  for (const SerializedInstruction &serialized : parsed)
  {
    replacement.push_back(std::make_unique<Instruction>(
        resolveInput(serialized.in0Array), serialized.in0Pos,
        resolveInput(serialized.in1Array), serialized.in1Pos,
        resolveOutput(serialized.outArray), serialized.outPos,
        static_cast<instructionTypeT>(serialized.type)));
  }
  this->instructions = std::move(replacement);
  this->pc = 0;
  return 0;
}

/******************************************************************************/
int EvoProg::getInputArrayIndex(const vector<double> *array) const
{
  if (array == &this->input)
    return 0;
  if (array == &this->mem)
    return 1;
  if (array == &EvoProg::blackboard)
    return 2;
  if (array == &EvoProg::interestingConstants)
    return 3;
  return -1;
}

/******************************************************************************/
int EvoProg::getOutputArrayIndex(const vector<double> *array) const
{
  if (array == &this->output)
    return 0;
  if (array == &this->mem)
    return 1;
  if (array == &EvoProg::blackboard)
    return 2;
  return -1;
}

#ifndef NDEBUG
/******************************************************************************/
void EvoProg::debugResetIOWeightsCache()
{
  // No-op: weights are now part of the typed runtime config.
}

/******************************************************************************/
void EvoProg::debugResetMutationWeightsCache()
{
  // No-op: weights are now part of the typed runtime config.
}
#endif

/******************************************************************************/
void EvoProg::setDefaultInterfaceImportance(const std::vector<double> &inputWeights,
                                            const std::vector<double> &outputWeights)
{
  defaultInputPositionWeights = inputWeights;
  defaultOutputPositionWeights = outputWeights;
}
