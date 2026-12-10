#include "doctest.h"

#include <lexer.hh>

TEST_CASE("Lexer tokenizes a simple program") {
  const string program =
      "input real x\n"
      "output bool y\n"
      "rules x == 1 -> y == 1 : 0.5";

  Lexer lexer;
  vector<string> tokens = lexer.getTokens(program);

  REQUIRE(tokens.size() >= 16);
  CHECK(tokens[0] == "INPUT_SECTION");
  CHECK(tokens[1] == "REAL_TYPE()");
  CHECK(tokens[2].rfind("IDENTIFIER", 0) == 0);
  CHECK(tokens[3] == "OUTPUT_SECTION");
  CHECK(tokens[4] == "BOOL_TYPE()");
  CHECK(tokens[5].rfind("IDENTIFIER", 0) == 0);
  CHECK(tokens[6] == "RULES_SECTION");
  CHECK(tokens[7].rfind("IDENTIFIER", 0) == 0);
  CHECK(tokens[8] == "==");
  CHECK(tokens[9].rfind("NUMBER", 0) == 0);
  CHECK(tokens[10] == "->");
  CHECK(tokens[11].rfind("IDENTIFIER", 0) == 0);
  CHECK(tokens[12] == "==");
  CHECK(tokens[13].rfind("NUMBER", 0) == 0);
  CHECK(tokens[14] == ":");
  CHECK(tokens[15].rfind("NUMBER", 0) == 0);
}

TEST_CASE("Lexer token helpers parse numeric tokens") {
  CHECK(Lexer::checkTokenIsNumber("NUMBER(12.5)"));
  CHECK_FALSE(Lexer::checkTokenIsNumber("IDENTIFIER(x)"));
  CHECK(Lexer::getNumberFromToken("NUMBER(-3.5)") == doctest::Approx(-3.5));
}
