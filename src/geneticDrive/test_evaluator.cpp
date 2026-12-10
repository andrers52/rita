#include "doctest.h"

#include <cmath>

#include <evaluator.hh>
#include <interfaceManager.hh>
#include <lexer.hh>
#include <parser.hh>

TEST_CASE("Evaluator parses and scores a simple program") {
  const string program =
      "input x real\n"
      "output y real\n"
      "rules x == 1 -> y == 2 : 2";

  InterfaceManager manager;
  Evaluator evaluator(&manager);
  Lexer lexer;
  Parser parser;

  vector<string> tokens = lexer.getTokens(program);
  parser.parse(tokens, &evaluator, &manager);

  manager.setNumber(1.0, "x");
  double outputData[1] = {2.0};
  manager.setRawOutput(outputData);

  double score = evaluator.eval();
  CHECK(score == doctest::Approx(2.0));
}

TEST_CASE("Evaluator returns zero when rule does not match") {
  const string program =
      "input x real\n"
      "output y real\n"
      "rules x == 3 -> y == 2 : 1";

  InterfaceManager manager;
  Evaluator evaluator(&manager);
  Lexer lexer;
  Parser parser;

  vector<string> tokens = lexer.getTokens(program);
  parser.parse(tokens, &evaluator, &manager);

  manager.setNumber(1.0, "x");
  double outputData[1] = {2.0};
  manager.setRawOutput(outputData);

  double score = evaluator.eval();
  CHECK(score == doctest::Approx(0.0));
}

TEST_CASE("Evaluator builds softened input and output importance from absolute rule credits") {
  const string program =
      "input\n"
      "a real\n"
      "b real\n"
      "c real\n"
      "output\n"
      "x real\n"
      "y real\n"
      "z real\n"
      "rules\n"
      "a == 1 -> x == 2 : 2\n"
      "      b == 3 -> y == 4 : -5\n"
      "      a == 0 -> y == 0 : 7";

  InterfaceManager manager;
  Evaluator evaluator(&manager);
  Lexer lexer;
  Parser parser;

  vector<string> tokens = lexer.getTokens(program);
  parser.parse(tokens, &evaluator, &manager);

  std::vector<double> inputImportance = evaluator.buildInputImportanceVector();
  std::vector<double> outputImportance = evaluator.buildOutputImportanceVector();

  REQUIRE(inputImportance.size() == 3);
  REQUIRE(outputImportance.size() == 3);
  CHECK(inputImportance[0] == doctest::Approx(1.0 + std::sqrt(9.0)));
  CHECK(inputImportance[1] == doctest::Approx(1.0 + std::sqrt(5.0)));
  CHECK(inputImportance[2] == doctest::Approx(1.0));
  CHECK(outputImportance[0] == doctest::Approx(1.0 + std::sqrt(2.0)));
  CHECK(outputImportance[1] == doctest::Approx(1.0 + std::sqrt(12.0)));
  CHECK(outputImportance[2] == doctest::Approx(1.0));
}
