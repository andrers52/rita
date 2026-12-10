#include "doctest.h"

#include <algorithm>
#include <functional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include <evaluator.hh>
#include <interfaceManager.hh>
#include <lexer.hh>
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define private public
#include <parser.hh>
#undef private
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace
{
double parseAndEval(const string &program,
                    const std::function<void(InterfaceManager &)> &setupState)
{
  InterfaceManager manager;
  Evaluator evaluator(&manager);
  Lexer lexer;
  Parser parser;

  vector<string> tokens = lexer.getTokens(program);
  parser.parse(tokens, &evaluator, &manager);

  setupState(manager);
  return evaluator.eval();
}

string parseFailureMessage(const string &program)
{
  InterfaceManager manager;
  Evaluator evaluator(&manager);
  Lexer lexer;
  Parser parser;

  vector<string> tokens = lexer.getTokens(program);
  try
  {
    parser.parse(tokens, &evaluator, &manager);
  }
  catch (const std::exception &message)
  {
    return message.what();
  }
  catch (const char *message)
  {
    return string(message);
  }
  catch (const string &message)
  {
    return message;
  }

  return "";
}

string parseIdentifierTokenFailureMessage(const string &token)
{
  Parser parser;
  try
  {
    (void)parser._parseIdentifier(token);
  }
  catch (const std::exception &message)
  {
    return message.what();
  }
  catch (const char *message)
  {
    return string(message);
  }
  catch (const string &message)
  {
    return message;
  }
  return "";
}

string parseNumberTokenFailureMessage(const string &token)
{
  Parser parser;
  try
  {
    (void)parser._readNumber(token);
  }
  catch (const std::exception &message)
  {
    return message.what();
  }
  catch (const char *message)
  {
    return string(message);
  }
  catch (const string &message)
  {
    return message;
  }
  return "";
}

void checkParseFailureContains(const string &program, const string &expectedMessage)
{
  const string message = parseFailureMessage(program);
  CHECK_FALSE(message.empty());
  CHECK(message.find(expectedMessage) != string::npos);
}
} // namespace

TEST_CASE("Parser internal token guards expose explicit messages")
{
  const string identifierMessage = parseIdentifierTokenFailureMessage("NOT_IDENTIFIER_TOKEN");
  CHECK_FALSE(identifierMessage.empty());
  CHECK(identifierMessage.find("Expected an input/output identifier token") != string::npos);

  const string numberMessage = parseNumberTokenFailureMessage("IDENTIFIER(foo)");
  CHECK_FALSE(numberMessage.empty());
  CHECK(numberMessage.find("Expected a number token") != string::npos);
}

TEST_CASE("Parser parse failures use std::runtime_error")
{
  InterfaceManager manager;
  Evaluator evaluator(&manager);
  Lexer lexer;
  Parser parser;

  const string invalidProgram =
      "input number x\n"
      "output y number\n"
      "rules dontcare -> y == y : 0";

  vector<string> tokens = lexer.getTokens(invalidProgram);
  CHECK_THROWS_AS(parser.parse(tokens, &evaluator, &manager), std::runtime_error);
}

TEST_CASE("Parser expects identifier-before-type declarations")
{
  const string validProgram =
      "input x number\n"
      "output y number\n"
      "rules dontcare -> y == y : 0";
  CHECK(parseFailureMessage(validProgram).empty());

  const string invalidProgram =
      "input number x\n"
      "output y number\n"
      "rules dontcare -> y == y : 0";
  const string message = parseFailureMessage(invalidProgram);
  CHECK_FALSE(message.empty());
  CHECK(message.find("expected '<identifier> <type>'") != string::npos);

  const string missingTypeProgram =
      "input x\n"
      "output y number\n"
      "rules dontcare -> y == y : 0";
  const string missingTypeMessage = parseFailureMessage(missingTypeProgram);
  CHECK_FALSE(missingTypeMessage.empty());
  CHECK(missingTypeMessage.find("Expected type token after interface variable 'x'") != string::npos);
}

TEST_CASE("Parser supports anon context, contains, variance and multiple rules")
{
  const string program =
      "input x number (0, 10)\n"
      "letters char [5]\n"
      "AnOn_CoNtExT number [2]\n"
      "anon_context char [2]\n"
      "output y number\n"
      "rules contains(letters[0:3], \"abc\") && increase(x) -> y == 1 : 2\n"
      "x + 1 > 1 -> y == y : 0.5";

  const double score = parseAndEval(
      program,
      [](InterfaceManager &manager) {
        CHECK(manager.getNumElements(INPUT) == 10);
        CHECK(manager.getNumElements(OUTPUT) == 1);

        manager.setNumber(0.0, "x");
        manager.setNumber(1.0, "x");

        const char letters[5] = {'a', 'b', 'c', 'x', '\0'};
        manager.setCharArray(letters, 5, "letters");

        const double anonNumbers[2] = {1.25, -2.5};
        manager.setAnonNumberArray(anonNumbers, 2);

        const char anonChars[2] = {'A', '\0'};
        manager.setAnonCharArray(anonChars, 2);

        double *inputBuffer = manager.getRawInputBuffer();
        CHECK(inputBuffer[0] == doctest::Approx(1.0));
        CHECK(inputBuffer[1] == doctest::Approx(97.0));
        CHECK(inputBuffer[2] == doctest::Approx(98.0));
        CHECK(inputBuffer[3] == doctest::Approx(99.0));
        CHECK(inputBuffer[6] == doctest::Approx(1.25));
        CHECK(inputBuffer[7] == doctest::Approx(-2.5));
        CHECK(inputBuffer[8] == doctest::Approx(65.0));
        CHECK(inputBuffer[9] == doctest::Approx(0.0));

        double outputData[1] = {1.0};
        manager.setRawOutput(outputData);
      });

  CHECK(score == doctest::Approx(2.5));
}

TEST_CASE("Parser supports variable-to-variable numeric comparison clauses")
{
  const string program =
      "input ema_9 real\n"
      "sma_20 real\n"
      "price real\n"
      "sma_200 real\n"
      "output buy_then_sell int (0,1)\n"
      "rules ema_9 > sma_20 -> buy_then_sell >= 1 : 1\n"
      "price < sma_200 -> buy_then_sell <= 0 : 1";
  CHECK(parseFailureMessage(program).empty());
}

TEST_CASE("Parser supports chained top-level logical numeric comparison clauses")
{
  const string program =
      "input ema_9 real\n"
      "sma_20 real\n"
      "ema_50 real\n"
      "sma_200 real\n"
      "output buy_then_sell int (0,1)\n"
      "rules ema_9 > sma_20 && sma_20 > ema_50 && ema_50 > sma_200 -> buy_then_sell >= 1 : 1";
  CHECK(parseFailureMessage(program).empty());
}

TEST_CASE("Parser supports real and int declarations in the same program")
{
  const string program =
      "input price real\n"
      "steps int (0, 10)\n"
      "anon_context int [2]\n"
      "output should_buy int (0,1)\n"
      "target real (0.5,5.0)\n"
      "rules price > 0 && steps >= 0 -> should_buy >= 1 : 1\n"
      "dontcare -> target >= 0.5 : 1";
  CHECK(parseFailureMessage(program).empty());
}

TEST_CASE("Parser supports bool declarations in comparisons")
{
  const string program =
      "input enabled bool\n"
      "confirmed bool\n"
      "anon_context bool [2]\n"
      "output should_run bool\n"
      "score real (0,1)\n"
      "rules enabled == confirmed -> should_run == confirmed : 1\n"
      "enabled -> score >= 0.5 : 1";
  CHECK(parseFailureMessage(program).empty());
}

TEST_CASE("Parser supports bare bool clauses in antecedent and consequent")
{
  const string program =
      "input enabled bool\n"
      "output should_run bool\n"
      "rules enabled -> should_run : 1\n"
      "!enabled -> !should_run : 1";
  CHECK(parseFailureMessage(program).empty());
}

TEST_CASE("Parser supports bare bool clauses composed with numeric comparisons")
{
  const string program =
      "input a bool\n"
      "b int (0, 10)\n"
      "c real\n"
      "output out bool\n"
      "rules a && b > c -> out : 1\n";
  CHECK(parseFailureMessage(program).empty());
}

TEST_CASE("Parser keeps number as a compatibility alias for real")
{
  const string program =
      "input price number\n"
      "output score real (0,1)\n"
      "rules price > 0 -> score >= 0.5 : 1";
  CHECK(parseFailureMessage(program).empty());
}

TEST_CASE("Parser rejects invalid interface declarations")
{
  struct Case
  {
    string program;
    string expectedMessage;
  };

  const std::vector<Case> cases = {
      {"input context [2]\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "Use anon_context [N] for unnamed context input."},
      {"input number x\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "expected '<identifier> <type>'"},
      {"input number [3]\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "Expected interface variable name before type token in the input section"},
      {"input x\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "Expected type token after interface variable 'x'"},
      {"input x number\n"
       "output anon_context number [2]\n"
       "rules x == 1 -> x == 1 : 0",
       "anon_context can only be declared in the input section."},
      {"input x number\n"
       "c char (0, 1)\n"
       "output y number\n"
       "rules x == 1 -> y == y : 0",
       "Ranges are only supported for real and int types."},
      {"input x number [2.5]\n"
       "output y number\n"
       "rules x[0] == 1 -> y == y : 0",
       "Array size must be a positive integer."},
  };

  for (const auto &sample : cases)
  {
    const string message = parseFailureMessage(sample.program);
    CHECK_FALSE(message.empty());
    CHECK(message.find(sample.expectedMessage) != string::npos);
  }
}

TEST_CASE("Parser exercises all parse error messages")
{
  struct Case
  {
    string program;
    string expectedMessage;
  };

  const std::vector<Case> cases = {
      {"input x number\n"
       "output y number\n",
       "Unexpected end of program while parsing interface variables. Missing rules section?"},
      {"input context [2]\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "Use anon_context [N] for unnamed context input."},
      {"input x number\n"
       "output anon_context number [2]\n"
       "rules x == 1 -> x == 1 : 0",
       "anon_context can only be declared in the input section."},
      {"input anon_context [2]\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "Use anon_context <real|int|bool|char> [N] for unnamed context input."},
      {"input anon_context number [0]\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "anon_context size must be a positive integer."},
      {"input x\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "Expected type token after interface variable 'x'"},
      {"input x",
       "Expected type token after interface variable 'x' in the input section. Declarations must follow '<identifier> <type>'."},
      {"input number x\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "expected '<identifier> <type>'"},
      {"input number [3]\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "Expected interface variable name before type token in the input section"},
      {"input [\n"
       "output y number\n"
       "rules dontcare -> y == y : 0",
       "Expected interface variable declaration in the input section. Use '<identifier> <type>'"},
      {"input x number (foo, 1)\n"
       "output y number\n"
       "rules x == 1 -> y == y : 0",
       "Expected a number token"},
      {"input x number [2.5]\n"
       "output y number\n"
       "rules x[0] == 1 -> y == y : 0",
       "Array size must be a positive integer."},
      {"input x number\n"
       "enabled bool (0, 1)\n"
       "output y number\n"
       "rules x == 1 -> y == y : 0",
       "Ranges are only supported for real and int types."},
      {"input x number\n"
       "c char (0, 1)\n"
       "output y number\n"
       "rules x == 1 -> y == y : 0",
       "Ranges are only supported for real and int types."},
      {"input x number\n"
       "output y number\n"
       "rules z == 1 -> y == y : 0",
       "Identifier not found"},
      {"input enabled bool\n"
       "value real\n"
       "output y real\n"
       "rules enabled == value -> y == y : 0",
       "Bool comparisons require bool operands on both sides. Offending clause: 'enabled == value'."},
      {"input letters char [3]\n"
       "output y number\n"
       "rules letters[0] + 1 == 2 -> y == y : 0",
       "Only real and int arrays can be used in arithmetic expressions."},
      {"input x number\n"
       "output y number\n"
       "rules x[0] == 1 -> y == y : 1",
       "Indexing is only supported for arrays."},
      {"input xs number [3]\n"
       "output y number\n"
       "rules xs[-1] == 1 -> y == y : 1",
       "Array index must be a non-negative integer."},
      {"input c char\n"
       "output y number\n"
       "rules c + 1 == 2 -> y == y : 1",
       "Only real and int values can be used in arithmetic expressions."},
      {"input xs number [3]\n"
       "output y number\n"
       "rules xs + 1 == 2 -> y == y : 1",
       "Array values must be indexed in arithmetic expressions."},
      {"input x number\n"
       "z number\n"
       "output y number\n"
       "rules x z == 1 -> y == y : 1",
       "Error creating new expression."},
      {"input letters char [3]\n"
       "output y number\n"
       "rules letters[3] == \"a\" -> y == y : 1",
       "Array index out of bounds."},
      {"input c char\n"
       "output y number\n"
       "rules c[0:1] == \"a\" -> y == y : 1",
       "Slicing is only supported for arrays."},
      {"input letters char [3]\n"
       "output y number\n"
       "rules letters[-1:1] == \"a\" -> y == y : 1",
       "Slice bounds must be non-negative integers."},
      {"input letters char [3]\n"
       "output y number\n"
       "rules letters[2:1] == \"a\" -> y == y : 1",
       "Slice end must be greater than or equal to start."},
      {"input letters char [3]\n"
       "output y number\n"
       "rules letters[0:4] == \"abcd\" -> y == y : 1",
       "Slice end is out of bounds."},
      {"input letters char [3]\n"
       "output y number\n"
       "rules dontcare -> increase(letters) : 1",
       "Variance operators only support real and int scalars."},
      {"input enabled bool\n"
       "weight real\n"
       "output y real\n"
       "rules enabled + weight > 0.5 -> y == y : 1",
       "Only real and int values can be used in arithmetic expressions."},
      {"input enabled bool\n"
       "output y real\n"
       "rules enabled > 0 -> y == y : 1",
       "Bool comparisons require bool operands on both sides. Offending clause: 'enabled > 0'."},
      {"input flags bool [2]\n"
       "output y real\n"
       "rules flags[0] + 1 > 0 -> y == y : 1",
       "Only real and int arrays can be used in arithmetic expressions."},
      {"input enabled bool\n"
       "output y real\n"
       "rules dontcare -> increase(enabled) : 1",
       "Variance operators only support real and int scalars."},
      {"input x number\n"
       "output y number\n"
       "rules contains x -> y == y : 1",
       "Invalid contains syntax."},
      {"input x number\n"
       "output y number\n"
       "rules contains(\"abc\") -> y == y : 1",
       "contains requires two arguments."},
      {"input x number\n"
       "z number\n"
       "output y number\n"
       "rules contains(x, z) -> y == y : 1",
       "contains requires string operands."},
      {"input x number\n"
       "output y number\n"
       "rules x -> y == y : 1",
       "Error creating new clause."},
      {"input x number\n"
       "output y number\n"
       "rules \"a\" == x -> y == y : 1",
       "String comparison requires string operands."},
      {"input x number\n"
       "output y number\n"
       "rules \"a\" > \"b\" -> y == y : 1",
       "Only '==' is supported for string comparisons."},
  };

  for (const auto &sample : cases)
  {
    checkParseFailureContains(sample.program, sample.expectedMessage);
  }
}

TEST_CASE("Parser validates string and array operand constraints")
{
  struct Case
  {
    string program;
    string expectedMessage;
  };

  const std::vector<Case> cases = {
      {"input x number\n"
       "output y number\n"
       "rules \"a\" > \"b\" -> y == y : 1",
       "Only '==' is supported for string comparisons."},
      {"input x number\n"
       "output y number\n"
       "rules contains(\"abc\") -> y == y : 1",
       "contains requires two arguments."},
      {"input letters char [3]\n"
       "output y number\n"
       "rules letters[0:4] == \"abcd\" -> y == y : 1",
       "Slice end is out of bounds."},
      {"input c char\n"
       "output y number\n"
       "rules c + 1 == 2 -> y == y : 1",
       "Only real and int values can be used in arithmetic expressions."},
      {"input x number\n"
       "output y number\n"
       "rules x[0] == 1 -> y == y : 1",
       "Indexing is only supported for arrays."},
      {"input xs number [3]\n"
       "output y number\n"
       "rules xs[-1] == 1 -> y == y : 1",
       "Array index must be a non-negative integer."},
  };

  for (const auto &sample : cases)
  {
    const string message = parseFailureMessage(sample.program);
    CHECK_FALSE(message.empty());
    CHECK(message.find(sample.expectedMessage) != string::npos);
  }
}

TEST_CASE("Parser/evaluator stays stable across randomized arithmetic programs")
{
  std::mt19937 rng(20260215);
  std::uniform_int_distribution<int> inputDist(-25, 25);
  std::uniform_int_distribution<int> offsetDist(-10, 10);
  std::uniform_int_distribution<int> outputDist(-30, 30);

  for (int i = 0; i < 64; ++i)
  {
    const int xValue = inputDist(rng);
    const int offset = offsetDist(rng);
    const int expectedSum = xValue + offset;
    const int yValue = outputDist(rng);

    const string program =
        "input x number\n"
        "output y number\n"
        "rules x + " + std::to_string(offset) +
        " == " + std::to_string(expectedSum) +
        " -> y == " + std::to_string(yValue) + " : 1";

    const double score = parseAndEval(
        program,
        [&](InterfaceManager &manager) {
          manager.setNumber((double)xValue, "x");
          double outputData[1] = {(double)yValue};
          manager.setRawOutput(outputData);
        });

    CHECK(score == doctest::Approx(1.0));
  }
}
