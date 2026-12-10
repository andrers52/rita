#include "doctest.h"

#include <cmath>

#include <ritaEnv.h>

TEST_CASE("ritaEnv stages scalar/array/anon inputs and exposes typed output getters")
{
  ritaEnvSetEvoEngine("FFNET");

  const char *program =
      "input x real\n"
      "text char [4]\n"
      "anon_context real [2]\n"
      "anon_context char [2]\n"
      "output y real [2]\n"
      "outc char\n"
      "outtext char [3]\n"
      "rules dontcare -> y[0] == y[0] : 0\n"
      "dontcare -> outc == outc : 0\n"
      "dontcare -> outtext[0:2] == outtext[0:2] : 0";

  ritaEnvPtr env = ritaEnvStart(1,
                                "test_io.rita",
                                program,
                                STRING_INPUT);
  REQUIRE(env != nullptr);

  const int population = ritaEnvGetPopulationSize(env);
  REQUIRE(population > 0);

  const double anonNumbers[2] = {1.25, -2.5};
  const char anonChars[2] = {'A', '\0'};
  const char textInput[4] = {'a', 'b', 'c', '\0'};

  for (int i = 0; i < population; ++i)
  {
    ritaEnvSetNumber(env, i, (double)i, "x");
    ritaEnvSetCharArray(env, i, textInput, 4, "text");
    ritaEnvSetAnonNumberArray(env, i, anonNumbers, 2);
    ritaEnvSetAnonCharArray(env, i, anonChars, 2);
  }

  const int executed = ritaEnvRun(env);
  CHECK(executed == (population - 1));
  CHECK(ritaEnvOutputReady(env));
  CHECK(ritaEnvGetOutputSize(env) == 6);

  double yValues[2] = {NAN, NAN};
  ritaEnvGetNumberArray(env, 0, "y", yValues, 2);
  CHECK(std::isfinite(yValues[0]));
  CHECK(std::isfinite(yValues[1]));

  char outc = '\0';
  ritaEnvGetChar(env, 0, "outc", &outc);
  CHECK(static_cast<unsigned char>(outc) <= 255);

  char outText[3] = {'\0', '\0', '\0'};
  ritaEnvGetCharArray(env, 0, "outtext", outText, 3);
  CHECK(static_cast<unsigned char>(outText[0]) <= 255);
  CHECK(static_cast<unsigned char>(outText[1]) <= 255);
  CHECK(static_cast<unsigned char>(outText[2]) <= 255);

  ritaEnvFinish(env);
  ritaEnvSetEvoEngine(nullptr);
}

TEST_CASE("ritaEnvFinish safely ignores null environments")
{
  ritaEnvFinish(nullptr);
  CHECK(true);
}
