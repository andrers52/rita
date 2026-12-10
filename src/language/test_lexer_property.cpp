#include "doctest.h"

#include <algorithm>
#include <cstdlib>
#include <random>
#include <sstream>
#include <stdexcept>

#include <lexer.hh>

namespace
{
string lexFailureMessage(const string &program)
{
  Lexer lexer;
  try
  {
    (void)lexer.getTokens(program);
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
} // namespace

TEST_CASE("Lexer ignores comments and decodes escaped string/char tokens")
{
  const string program =
      "input char c // trailing line comment\n"
      "input real n /* block comment with == and -> */\n"
      "output char out\n"
      "rules c == '\\n' && contains(\"a\\tb\", \"\\t\") -> out == '\\\"' : 1";

  Lexer lexer;
  vector<string> tokens = lexer.getTokens(program);

  CHECK(std::find(tokens.begin(), tokens.end(), "CONTAINS") != tokens.end());
  CHECK(std::find(tokens.begin(), tokens.end(), "CHAR('\\n')") != tokens.end());
  CHECK(std::find(tokens.begin(), tokens.end(), "CHAR('\\\"')") != tokens.end());

  auto escapedStringToken = std::find(tokens.begin(), tokens.end(), "STRING(\"a\\tb\")");
  REQUIRE(escapedStringToken != tokens.end());
  CHECK(Lexer::getStringFromToken(*escapedStringToken) == string("a\tb"));

  auto escapedTabToken = std::find(tokens.begin(), tokens.end(), "STRING(\"\\t\")");
  REQUIRE(escapedTabToken != tokens.end());
  CHECK(Lexer::getStringFromToken(*escapedTabToken) == string("\t"));

  auto escapedNewlineCharToken = std::find(tokens.begin(), tokens.end(), "CHAR('\\n')");
  REQUIRE(escapedNewlineCharToken != tokens.end());
  CHECK(Lexer::getCharFromToken(*escapedNewlineCharToken) == '\n');

  auto escapedQuoteCharToken = std::find(tokens.begin(), tokens.end(), "CHAR('\\\"')");
  REQUIRE(escapedQuoteCharToken != tokens.end());
  CHECK(Lexer::getCharFromToken(*escapedQuoteCharToken) == '"');
}

TEST_CASE("Lexer disambiguates unary signed numbers from subtraction")
{
  const string program =
      "input real x\n"
      "output real y\n"
      "rules x == -1.5 && x - 1 < 0 -> y == -.25 : -2";

  Lexer lexer;
  vector<string> tokens = lexer.getTokens(program);

  CHECK(std::find(tokens.begin(), tokens.end(), "NUMBER(-1.5)") != tokens.end());
  CHECK(std::find(tokens.begin(), tokens.end(), "NUMBER(-.25)") != tokens.end());
  CHECK(std::find(tokens.begin(), tokens.end(), "NUMBER(-2)") != tokens.end());
  CHECK(std::count(tokens.begin(), tokens.end(), "-") >= 1);
}

TEST_CASE("Lexer recognizes real, int, and bool type tokens and keeps number as real alias")
{
  const string program =
      "input price real\n"
      "count int\n"
      "enabled bool\n"
      "legacy number\n"
      "output action bool\n"
      "score real\n"
      "rules dontcare -> action == 1 : 1";

  Lexer lexer;
  vector<string> tokens = lexer.getTokens(program);

  CHECK(std::count(tokens.begin(), tokens.end(), "REAL_TYPE()") >= 3);
  CHECK(std::count(tokens.begin(), tokens.end(), "INT_TYPE()") >= 1);
  CHECK(std::count(tokens.begin(), tokens.end(), "BOOL_TYPE()") >= 2);
}

TEST_CASE("Lexer numeric token helpers round-trip generated literals")
{
  std::mt19937 rng(20260215);
  std::uniform_int_distribution<int> signDist(0, 1);
  std::uniform_int_distribution<int> intDist(0, 999);
  std::uniform_int_distribution<int> fracDist(0, 999);

  for (int i = 0; i < 300; ++i)
  {
    const bool isNegative = signDist(rng) == 1;
    const int form = i % 3;

    std::ostringstream literalBuilder;
    if (isNegative)
      literalBuilder << "-";

    if (form == 0)
    {
      literalBuilder << intDist(rng);
    }
    else if (form == 1)
    {
      literalBuilder << intDist(rng) << "." << fracDist(rng);
    }
    else
    {
      literalBuilder << "." << fracDist(rng);
    }

    const string literal = literalBuilder.str();
    const string token = "NUMBER(" + literal + ")";

    REQUIRE(Lexer::checkTokenIsNumber(token));
    CHECK(Lexer::getNumberFromToken(token) ==
          doctest::Approx(std::strtod(literal.c_str(), nullptr)));
  }
}

TEST_CASE("Lexer reports informative tokenization errors")
{
  struct Case
  {
    string program;
    string expectedMessage;
  };

  const std::vector<Case> cases = {
      {"input x number\n"
       "output y number\n"
       "rules x @ 1 -> y == 0 : 1",
       "unrecognized token '@'"},
      {"input x number\n"
       "output y number\n"
       "rules contains(\"abc) -> y == 0 : 1",
       "unterminated string literal"},
      {"input c char\n"
       "output y number\n"
       "rules c == 'a -> y == 0 : 1",
       "unterminated char literal"},
      {"input x number /* unfinished",
       "unterminated block comment"},
  };

  for (const auto &sample : cases)
  {
    const string message = lexFailureMessage(sample.program);
    CHECK_FALSE(message.empty());
    CHECK(message.find("Lexer error at line") != string::npos);
    CHECK(message.find(sample.expectedMessage) != string::npos);
  }
}

TEST_CASE("Lexer tokenization failures use std::runtime_error")
{
  Lexer lexer;
  CHECK_THROWS_AS(lexer.getTokens("input x real\nrules x @ 1 -> y == 0 : 1"),
                  std::runtime_error);
}
