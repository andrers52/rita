#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

#include <doctest.h>

#include <instruction.hh>

namespace
{
  struct ExecResult
  {
    int jump;
    double output;
  };

  ExecResult execInstruction(instructionTypeT type,
                             double input0,
                             double input1,
                             double outputInitial = 0.0)
  {
    vector<double> inputArray0 = {input0};
    vector<double> inputArray1 = {input1};
    vector<double> outputArray = {outputInitial};

    Instruction instruction(&inputArray0,
                            0,
                            &inputArray1,
                            0,
                            &outputArray,
                            0,
                            type);

    return {instruction.exec(), outputArray[0]};
  }

  int findBurnCountForNextRandModulo(int modulo, int expectedValue)
  {
    srand(0);
    for (int burnCount = 0; burnCount < 2000000; ++burnCount)
    {
      if ((rand() % modulo) == expectedValue)
      {
        return burnCount;
      }
    }
    return -1;
  }

  void resetRandAndBurn(int burnCount)
  {
    srand(0);
    for (int i = 0; i < burnCount; ++i)
    {
      (void)rand();
    }
  }

  struct InstructionMutationFixture
  {
    vector<double> inputA = {1.0, 2.0, 3.0};
    vector<double> inputB = {-4.0, 5.0};
    vector<double> inputC = {6.0, 7.0, 8.0, 9.0};
    vector<double> outputA = {0.0, 1.0};
    vector<double> outputB = {2.0, 3.0, 4.0};
    vector<vector<double> *> inputArrays = {&inputA, &inputB, &inputC};
    vector<vector<double> *> outputArrays = {&outputA, &outputB};
    Instruction instruction;

    InstructionMutationFixture()
        : instruction(&inputA, 1, &inputB, 0, &outputA, 1, instructionTypeT::ADD) {}
  };

  void assertInstructionStateIsValid(const Instruction &instruction,
                                     const vector<vector<double> *> &inputArrays,
                                     const vector<vector<double> *> &outputArrays)
  {
    const vector<double> *in0 = instruction.getInputArray0();
    const vector<double> *in1 = instruction.getInputArray1();
    const vector<double> *out = instruction.getOutputArray();

    REQUIRE(in0 != nullptr);
    REQUIRE(in1 != nullptr);
    REQUIRE(out != nullptr);
    REQUIRE_FALSE(in0->empty());
    REQUIRE_FALSE(in1->empty());
    REQUIRE_FALSE(out->empty());

    CHECK(std::find(inputArrays.begin(), inputArrays.end(), in0) != inputArrays.end());
    CHECK(std::find(inputArrays.begin(), inputArrays.end(), in1) != inputArrays.end());
    CHECK(std::find(outputArrays.begin(), outputArrays.end(), out) != outputArrays.end());
    CHECK(instruction.getInputArray0Pos() < in0->size());
    CHECK(instruction.getInputArray1Pos() < in1->size());
    CHECK(instruction.getOutputArrayPos() < out->size());
    CHECK(static_cast<int>(instruction.getInstructionType()) >= 0);
    CHECK(static_cast<size_t>(instruction.getInstructionType()) < INSTRUCTION_TYPE_COUNT);
  }

  constexpr int kInstructionMutationCount = 8;
  enum InstructionMutationIndexT
  {
    MUTATE_INPUT0_ARRAY_INDEX = 0,
    MUTATE_INPUT0_POS_INDEX = 1,
    MUTATE_INPUT1_ARRAY_INDEX = 2,
    MUTATE_INPUT1_POS_INDEX = 3,
    MUTATE_OUTPUT_ARRAY_INDEX = 4,
    MUTATE_OUTPUT_POS_INDEX = 5,
    MUTATE_OPCODE_INDEX = 6,
    SWAP_INPUTS_INDEX = 7,
  };
} // namespace

TEST_CASE("Instruction arithmetic and transform operations")
{
  CHECK(execInstruction(instructionTypeT::INC, 0.0, 0.0, 3.0).output == doctest::Approx(4.0));
  CHECK(execInstruction(instructionTypeT::DEC, 0.0, 0.0, 3.0).output == doctest::Approx(2.0));

  CHECK(execInstruction(instructionTypeT::ADD, 2.0, 5.0).output == doctest::Approx(7.0));
  CHECK(execInstruction(instructionTypeT::SUB, 2.0, 5.0).output == doctest::Approx(-3.0));
  CHECK(execInstruction(instructionTypeT::MUL, 2.0, 5.0).output == doctest::Approx(10.0));
  CHECK(execInstruction(instructionTypeT::DIV, 10.0, 4.0).output == doctest::Approx(2.5));
  CHECK(execInstruction(instructionTypeT::INV, 4.0, 0.0).output == doctest::Approx(0.25));

  CHECK(execInstruction(instructionTypeT::CHG_SIGN, 4.0, 0.0).output == doctest::Approx(-4.0));
  CHECK(execInstruction(instructionTypeT::ABS, -4.0, 0.0).output == doctest::Approx(4.0));

  CHECK(execInstruction(instructionTypeT::SIN, 0.5, 0.0).output == doctest::Approx(std::sin(0.5)));
  CHECK(execInstruction(instructionTypeT::COS, 0.5, 0.0).output == doctest::Approx(std::cos(0.5)));
  CHECK(execInstruction(instructionTypeT::TANH, 0.5, 0.0).output == doctest::Approx(std::tanh(0.5)));
  CHECK(execInstruction(instructionTypeT::SOFTSIGN, 2.0, 0.0).output == doctest::Approx(2.0 / 3.0));
  CHECK(execInstruction(instructionTypeT::SIGMOID, 0.0, 0.0).output == doctest::Approx(0.5));

  CHECK(execInstruction(instructionTypeT::EXP, 1.0, 0.0).output == doctest::Approx(std::exp(1.0)));
  CHECK(execInstruction(instructionTypeT::SQRT, 9.0, 0.0).output == doctest::Approx(3.0));
  CHECK(execInstruction(instructionTypeT::LOG, std::exp(1.0), 0.0).output ==
        doctest::Approx(std::log1p(std::abs(std::exp(1.0)))));

  CHECK(execInstruction(instructionTypeT::MAX, 1.0, 5.0).output == doctest::Approx(5.0));
  CHECK(execInstruction(instructionTypeT::MIN, 1.0, 5.0).output == doctest::Approx(1.0));
  CHECK(execInstruction(instructionTypeT::COPY, 4.2, -9.0).output == doctest::Approx(4.2));
  CHECK(execInstruction(instructionTypeT::SIGN, 4.2, 0.0).output == doctest::Approx(1.0));
  CHECK(execInstruction(instructionTypeT::SIGN, -4.2, 0.0).output == doctest::Approx(-1.0));
  CHECK(execInstruction(instructionTypeT::SIGN, 0.0, 0.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::GT, 2.0, 1.0).output == doctest::Approx(1.0));
  CHECK(execInstruction(instructionTypeT::GT, 1.0, 2.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::LT, 1.0, 2.0).output == doctest::Approx(1.0));
  CHECK(execInstruction(instructionTypeT::LT, 2.0, 1.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::EQ, 2.0, 2.0).output == doctest::Approx(1.0));
  CHECK(execInstruction(instructionTypeT::EQ, 2.0, 2.01).output == doctest::Approx(0.0));

  CHECK(execInstruction(instructionTypeT::ROUND, 1.5, 0.0).output == doctest::Approx(2.0));
}

TEST_CASE("Instruction safe-number behavior clamps invalid numeric outputs")
{
  const double inf = std::numeric_limits<double>::infinity();
  const double nan = std::numeric_limits<double>::quiet_NaN();

  CHECK(execInstruction(instructionTypeT::DIV, 1.0, 0.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::INV, 0.0, 0.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::SQRT, -1.0, 0.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::LOG, -1.0, 0.0).output == doctest::Approx(std::log1p(1.0)));
  CHECK(execInstruction(instructionTypeT::LOG, inf, 0.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::ADD, inf, 1.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::SUB, inf, 1.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::MUL, inf, 2.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::SIN, nan, 0.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::COS, nan, 0.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::EXP, inf, 0.0).output == doctest::Approx(std::exp(20.0)));
  CHECK(execInstruction(instructionTypeT::EXP, -inf, 0.0).output == doctest::Approx(std::exp(-20.0)));
  CHECK(execInstruction(instructionTypeT::SIGMOID, inf, 0.0).output == doctest::Approx(1.0 / (1.0 + std::exp(-20.0))));
  CHECK(execInstruction(instructionTypeT::SIGMOID, -inf, 0.0).output == doctest::Approx(1.0 / (1.0 + std::exp(20.0))));
  CHECK(execInstruction(instructionTypeT::COPY, inf, 0.0).output == doctest::Approx(0.0));
  CHECK(execInstruction(instructionTypeT::SIGN, nan, 0.0).output == doctest::Approx(0.0));
}

TEST_CASE("Instruction jump operations")
{
  CHECK(execInstruction(instructionTypeT::JMP, 13.0, 0.0, 9.0).jump == 3);
  CHECK(execInstruction(instructionTypeT::JMP, 13.0, 0.0, 9.0).output == doctest::Approx(9.0));
  CHECK(execInstruction(instructionTypeT::JMP,
                        static_cast<double>(std::numeric_limits<int>::max()) + 16.0,
                        0.0)
            .jump == 3);
  CHECK(execInstruction(instructionTypeT::JMP,
                        std::numeric_limits<double>::quiet_NaN(),
                        0.0)
            .jump == 0);

  CHECK(execInstruction(instructionTypeT::JMP_GE, 5.0, 4.0).jump == 1);
  CHECK(execInstruction(instructionTypeT::JMP_GE, 4.0, 4.0).jump == 1);
  CHECK(execInstruction(instructionTypeT::JMP_GE, 3.0, 4.0).jump == 0);
}

TEST_CASE("Instruction loop operation")
{
  // Setup branch: initialize counter from input and do not jump.
  {
    ExecResult result = execInstruction(instructionTypeT::LOOP, 3.0, 0.0, 0.0);
    CHECK(result.jump == 0);
    CHECK(result.output == doctest::Approx(3.0));
  }

  // Loop branch: decrement counter and jump backwards.
  {
    ExecResult result = execInstruction(instructionTypeT::LOOP, 13.0, 0.0, 2.0);
    CHECK(result.jump == -3);
    CHECK(result.output == doctest::Approx(1.0));
  }

  // Oversized inputs should stay defined under sanitizers.
  {
    ExecResult result = execInstruction(instructionTypeT::LOOP,
                                        static_cast<double>(std::numeric_limits<int>::max()) + 16.0,
                                        0.0,
                                        2.0);
    CHECK(result.jump == -3);
    CHECK(result.output == doctest::Approx(1.0));
  }

  {
    ExecResult result = execInstruction(instructionTypeT::LOOP,
                                        std::numeric_limits<double>::infinity(),
                                        0.0,
                                        0.0);
    CHECK(result.jump == 0);
    CHECK(result.output == doctest::Approx(0.0));
  }
}

TEST_CASE("Instruction in-place mutation keeps buffers and indexes valid")
{
  vector<double> inputA = {1.0, 2.0, 3.0};
  vector<double> inputB = {-5.0, 8.0};
  vector<double> memLike = {0.0, 1.0, 2.0, 3.0};
  vector<double> outputA = {0.0, 0.0, 0.0};
  vector<double> outputB = {7.0, 9.0};

  vector<vector<double> *> inputArrays = {&inputA, &inputB, &memLike};
  vector<vector<double> *> outputArrays = {&outputA, &outputB};
  Instruction instruction(inputArrays, outputArrays);

  auto containsInput = [&](const vector<double> *ptr)
  {
    return std::find_if(inputArrays.begin(),
                        inputArrays.end(),
                        [&](const vector<double> *candidate)
                        {
                          return candidate == ptr;
                        }) != inputArrays.end();
  };
  auto containsOutput = [&](const vector<double> *ptr)
  {
    return std::find_if(outputArrays.begin(),
                        outputArrays.end(),
                        [&](const vector<double> *candidate)
                        {
                          return candidate == ptr;
                        }) != outputArrays.end();
  };

  for (int i = 0; i < 1000; ++i)
  {
    instruction.mutate(inputArrays, outputArrays);

    const vector<double> *in0 = instruction.getInputArray0();
    const vector<double> *in1 = instruction.getInputArray1();
    const vector<double> *out = instruction.getOutputArray();

    REQUIRE(in0 != nullptr);
    REQUIRE(in1 != nullptr);
    REQUIRE(out != nullptr);
    REQUIRE_FALSE(in0->empty());
    REQUIRE_FALSE(in1->empty());
    REQUIRE_FALSE(out->empty());

    CHECK(containsInput(in0));
    CHECK(containsInput(in1));
    CHECK(containsOutput(out));

    CHECK(instruction.getInputArray0Pos() < in0->size());
    CHECK(instruction.getInputArray1Pos() < in1->size());
    CHECK(instruction.getOutputArrayPos() < out->size());

    const int typeValue = static_cast<int>(instruction.getInstructionType());
    CHECK(typeValue >= 0);
    CHECK(static_cast<size_t>(typeValue) < INSTRUCTION_TYPE_COUNT);

    CHECK_NOTHROW((void)instruction.exec());
  }
}

TEST_CASE("Instruction each mutate option applies expected behavior")
{
  SUBCASE("MUTATE_INPUT0_ARRAY updates input0 array and position")
  {
    InstructionMutationFixture fixture;
    const vector<double> *oldInput1 = fixture.instruction.getInputArray1();
    const unsigned int oldInput1Pos = fixture.instruction.getInputArray1Pos();
    const vector<double> *oldOutput = fixture.instruction.getOutputArray();
    const unsigned int oldOutputPos = fixture.instruction.getOutputArrayPos();
    const instructionTypeT oldType = fixture.instruction.getInstructionType();

    const int burnCount = findBurnCountForNextRandModulo(
        kInstructionMutationCount, MUTATE_INPUT0_ARRAY_INDEX);
    REQUIRE(burnCount >= 0);
    resetRandAndBurn(burnCount);
    CHECK((rand() % kInstructionMutationCount) == MUTATE_INPUT0_ARRAY_INDEX);
    const size_t expectedInputIndex = (size_t)(rand() % fixture.inputArrays.size());
    const unsigned int expectedInputPos =
        (unsigned int)(rand() % fixture.inputArrays[expectedInputIndex]->size());

    resetRandAndBurn(burnCount);
    fixture.instruction.mutate(fixture.inputArrays, fixture.outputArrays);

    CHECK(fixture.instruction.getInputArray0() == fixture.inputArrays[expectedInputIndex]);
    CHECK(fixture.instruction.getInputArray0Pos() == expectedInputPos);
    CHECK(fixture.instruction.getInputArray1() == oldInput1);
    CHECK(fixture.instruction.getInputArray1Pos() == oldInput1Pos);
    CHECK(fixture.instruction.getOutputArray() == oldOutput);
    CHECK(fixture.instruction.getOutputArrayPos() == oldOutputPos);
    CHECK(fixture.instruction.getInstructionType() == oldType);
    assertInstructionStateIsValid(
        fixture.instruction, fixture.inputArrays, fixture.outputArrays);
  }

  SUBCASE("MUTATE_INPUT0_POS updates only input0 position")
  {
    InstructionMutationFixture fixture;
    const vector<double> *oldInput0 = fixture.instruction.getInputArray0();
    const vector<double> *oldInput1 = fixture.instruction.getInputArray1();
    const unsigned int oldInput1Pos = fixture.instruction.getInputArray1Pos();
    const vector<double> *oldOutput = fixture.instruction.getOutputArray();
    const unsigned int oldOutputPos = fixture.instruction.getOutputArrayPos();
    const instructionTypeT oldType = fixture.instruction.getInstructionType();

    const int burnCount = findBurnCountForNextRandModulo(
        kInstructionMutationCount, MUTATE_INPUT0_POS_INDEX);
    REQUIRE(burnCount >= 0);
    resetRandAndBurn(burnCount);
    CHECK((rand() % kInstructionMutationCount) == MUTATE_INPUT0_POS_INDEX);
    const unsigned int expectedPos = (unsigned int)(rand() % oldInput0->size());

    resetRandAndBurn(burnCount);
    fixture.instruction.mutate(fixture.inputArrays, fixture.outputArrays);

    CHECK(fixture.instruction.getInputArray0() == oldInput0);
    CHECK(fixture.instruction.getInputArray0Pos() == expectedPos);
    CHECK(fixture.instruction.getInputArray1() == oldInput1);
    CHECK(fixture.instruction.getInputArray1Pos() == oldInput1Pos);
    CHECK(fixture.instruction.getOutputArray() == oldOutput);
    CHECK(fixture.instruction.getOutputArrayPos() == oldOutputPos);
    CHECK(fixture.instruction.getInstructionType() == oldType);
    assertInstructionStateIsValid(
        fixture.instruction, fixture.inputArrays, fixture.outputArrays);
  }

  SUBCASE("MUTATE_INPUT1_ARRAY updates input1 array and position")
  {
    InstructionMutationFixture fixture;
    const vector<double> *oldInput0 = fixture.instruction.getInputArray0();
    const unsigned int oldInput0Pos = fixture.instruction.getInputArray0Pos();
    const vector<double> *oldOutput = fixture.instruction.getOutputArray();
    const unsigned int oldOutputPos = fixture.instruction.getOutputArrayPos();
    const instructionTypeT oldType = fixture.instruction.getInstructionType();

    const int burnCount = findBurnCountForNextRandModulo(
        kInstructionMutationCount, MUTATE_INPUT1_ARRAY_INDEX);
    REQUIRE(burnCount >= 0);
    resetRandAndBurn(burnCount);
    CHECK((rand() % kInstructionMutationCount) == MUTATE_INPUT1_ARRAY_INDEX);
    const size_t expectedInputIndex = (size_t)(rand() % fixture.inputArrays.size());
    const unsigned int expectedInputPos =
        (unsigned int)(rand() % fixture.inputArrays[expectedInputIndex]->size());

    resetRandAndBurn(burnCount);
    fixture.instruction.mutate(fixture.inputArrays, fixture.outputArrays);

    CHECK(fixture.instruction.getInputArray0() == oldInput0);
    CHECK(fixture.instruction.getInputArray0Pos() == oldInput0Pos);
    CHECK(fixture.instruction.getInputArray1() == fixture.inputArrays[expectedInputIndex]);
    CHECK(fixture.instruction.getInputArray1Pos() == expectedInputPos);
    CHECK(fixture.instruction.getOutputArray() == oldOutput);
    CHECK(fixture.instruction.getOutputArrayPos() == oldOutputPos);
    CHECK(fixture.instruction.getInstructionType() == oldType);
    assertInstructionStateIsValid(
        fixture.instruction, fixture.inputArrays, fixture.outputArrays);
  }

  SUBCASE("MUTATE_INPUT1_POS updates only input1 position")
  {
    InstructionMutationFixture fixture;
    const vector<double> *oldInput0 = fixture.instruction.getInputArray0();
    const unsigned int oldInput0Pos = fixture.instruction.getInputArray0Pos();
    const vector<double> *oldInput1 = fixture.instruction.getInputArray1();
    const vector<double> *oldOutput = fixture.instruction.getOutputArray();
    const unsigned int oldOutputPos = fixture.instruction.getOutputArrayPos();
    const instructionTypeT oldType = fixture.instruction.getInstructionType();

    const int burnCount = findBurnCountForNextRandModulo(
        kInstructionMutationCount, MUTATE_INPUT1_POS_INDEX);
    REQUIRE(burnCount >= 0);
    resetRandAndBurn(burnCount);
    CHECK((rand() % kInstructionMutationCount) == MUTATE_INPUT1_POS_INDEX);
    const unsigned int expectedPos = (unsigned int)(rand() % oldInput1->size());

    resetRandAndBurn(burnCount);
    fixture.instruction.mutate(fixture.inputArrays, fixture.outputArrays);

    CHECK(fixture.instruction.getInputArray0() == oldInput0);
    CHECK(fixture.instruction.getInputArray0Pos() == oldInput0Pos);
    CHECK(fixture.instruction.getInputArray1() == oldInput1);
    CHECK(fixture.instruction.getInputArray1Pos() == expectedPos);
    CHECK(fixture.instruction.getOutputArray() == oldOutput);
    CHECK(fixture.instruction.getOutputArrayPos() == oldOutputPos);
    CHECK(fixture.instruction.getInstructionType() == oldType);
    assertInstructionStateIsValid(
        fixture.instruction, fixture.inputArrays, fixture.outputArrays);
  }

  SUBCASE("MUTATE_OUTPUT_ARRAY updates output array and position")
  {
    InstructionMutationFixture fixture;
    const vector<double> *oldInput0 = fixture.instruction.getInputArray0();
    const unsigned int oldInput0Pos = fixture.instruction.getInputArray0Pos();
    const vector<double> *oldInput1 = fixture.instruction.getInputArray1();
    const unsigned int oldInput1Pos = fixture.instruction.getInputArray1Pos();
    const instructionTypeT oldType = fixture.instruction.getInstructionType();

    const int burnCount = findBurnCountForNextRandModulo(
        kInstructionMutationCount, MUTATE_OUTPUT_ARRAY_INDEX);
    REQUIRE(burnCount >= 0);
    resetRandAndBurn(burnCount);
    CHECK((rand() % kInstructionMutationCount) == MUTATE_OUTPUT_ARRAY_INDEX);
    const size_t expectedOutputIndex = (size_t)(rand() % fixture.outputArrays.size());
    const unsigned int expectedOutputPos =
        (unsigned int)(rand() % fixture.outputArrays[expectedOutputIndex]->size());

    resetRandAndBurn(burnCount);
    fixture.instruction.mutate(fixture.inputArrays, fixture.outputArrays);

    CHECK(fixture.instruction.getInputArray0() == oldInput0);
    CHECK(fixture.instruction.getInputArray0Pos() == oldInput0Pos);
    CHECK(fixture.instruction.getInputArray1() == oldInput1);
    CHECK(fixture.instruction.getInputArray1Pos() == oldInput1Pos);
    CHECK(fixture.instruction.getOutputArray() ==
          fixture.outputArrays[expectedOutputIndex]);
    CHECK(fixture.instruction.getOutputArrayPos() == expectedOutputPos);
    CHECK(fixture.instruction.getInstructionType() == oldType);
    assertInstructionStateIsValid(
        fixture.instruction, fixture.inputArrays, fixture.outputArrays);
  }

  SUBCASE("MUTATE_OUTPUT_POS updates only output position")
  {
    InstructionMutationFixture fixture;
    const vector<double> *oldInput0 = fixture.instruction.getInputArray0();
    const unsigned int oldInput0Pos = fixture.instruction.getInputArray0Pos();
    const vector<double> *oldInput1 = fixture.instruction.getInputArray1();
    const unsigned int oldInput1Pos = fixture.instruction.getInputArray1Pos();
    const vector<double> *oldOutput = fixture.instruction.getOutputArray();
    const instructionTypeT oldType = fixture.instruction.getInstructionType();

    const int burnCount = findBurnCountForNextRandModulo(
        kInstructionMutationCount, MUTATE_OUTPUT_POS_INDEX);
    REQUIRE(burnCount >= 0);
    resetRandAndBurn(burnCount);
    CHECK((rand() % kInstructionMutationCount) == MUTATE_OUTPUT_POS_INDEX);
    const unsigned int expectedPos = (unsigned int)(rand() % oldOutput->size());

    resetRandAndBurn(burnCount);
    fixture.instruction.mutate(fixture.inputArrays, fixture.outputArrays);

    CHECK(fixture.instruction.getInputArray0() == oldInput0);
    CHECK(fixture.instruction.getInputArray0Pos() == oldInput0Pos);
    CHECK(fixture.instruction.getInputArray1() == oldInput1);
    CHECK(fixture.instruction.getInputArray1Pos() == oldInput1Pos);
    CHECK(fixture.instruction.getOutputArray() == oldOutput);
    CHECK(fixture.instruction.getOutputArrayPos() == expectedPos);
    CHECK(fixture.instruction.getInstructionType() == oldType);
    assertInstructionStateIsValid(
        fixture.instruction, fixture.inputArrays, fixture.outputArrays);
  }

  SUBCASE("MUTATE_OPCODE changes instruction type to a different opcode")
  {
    InstructionMutationFixture fixture;
    const vector<double> *oldInput0 = fixture.instruction.getInputArray0();
    const unsigned int oldInput0Pos = fixture.instruction.getInputArray0Pos();
    const vector<double> *oldInput1 = fixture.instruction.getInputArray1();
    const unsigned int oldInput1Pos = fixture.instruction.getInputArray1Pos();
    const vector<double> *oldOutput = fixture.instruction.getOutputArray();
    const unsigned int oldOutputPos = fixture.instruction.getOutputArrayPos();
    const instructionTypeT oldType = fixture.instruction.getInstructionType();

    const int burnCount = findBurnCountForNextRandModulo(
        kInstructionMutationCount, MUTATE_OPCODE_INDEX);
    REQUIRE(burnCount >= 0);
    resetRandAndBurn(burnCount);
    CHECK((rand() % kInstructionMutationCount) == MUTATE_OPCODE_INDEX);

    resetRandAndBurn(burnCount);
    fixture.instruction.mutate(fixture.inputArrays, fixture.outputArrays);

    CHECK(fixture.instruction.getInputArray0() == oldInput0);
    CHECK(fixture.instruction.getInputArray0Pos() == oldInput0Pos);
    CHECK(fixture.instruction.getInputArray1() == oldInput1);
    CHECK(fixture.instruction.getInputArray1Pos() == oldInput1Pos);
    CHECK(fixture.instruction.getOutputArray() == oldOutput);
    CHECK(fixture.instruction.getOutputArrayPos() == oldOutputPos);
    CHECK(fixture.instruction.getInstructionType() != oldType);
    assertInstructionStateIsValid(
        fixture.instruction, fixture.inputArrays, fixture.outputArrays);
  }

  SUBCASE("SWAP_INPUTS swaps both input pointers and positions")
  {
    InstructionMutationFixture fixture;
    const vector<double> *oldInput0 = fixture.instruction.getInputArray0();
    const unsigned int oldInput0Pos = fixture.instruction.getInputArray0Pos();
    const vector<double> *oldInput1 = fixture.instruction.getInputArray1();
    const unsigned int oldInput1Pos = fixture.instruction.getInputArray1Pos();
    const vector<double> *oldOutput = fixture.instruction.getOutputArray();
    const unsigned int oldOutputPos = fixture.instruction.getOutputArrayPos();
    const instructionTypeT oldType = fixture.instruction.getInstructionType();

    const int burnCount = findBurnCountForNextRandModulo(
        kInstructionMutationCount, SWAP_INPUTS_INDEX);
    REQUIRE(burnCount >= 0);
    resetRandAndBurn(burnCount);
    CHECK((rand() % kInstructionMutationCount) == SWAP_INPUTS_INDEX);

    resetRandAndBurn(burnCount);
    fixture.instruction.mutate(fixture.inputArrays, fixture.outputArrays);

    CHECK(fixture.instruction.getInputArray0() == oldInput1);
    CHECK(fixture.instruction.getInputArray0Pos() == oldInput1Pos);
    CHECK(fixture.instruction.getInputArray1() == oldInput0);
    CHECK(fixture.instruction.getInputArray1Pos() == oldInput0Pos);
    CHECK(fixture.instruction.getOutputArray() == oldOutput);
    CHECK(fixture.instruction.getOutputArrayPos() == oldOutputPos);
    CHECK(fixture.instruction.getInstructionType() == oldType);
    assertInstructionStateIsValid(
        fixture.instruction, fixture.inputArrays, fixture.outputArrays);
  }
}
