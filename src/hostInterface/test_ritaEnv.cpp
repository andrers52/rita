#include "doctest.h"

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include <ritaEnv.h>

#if !defined(NDEBUG) && !defined(_WIN32)
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

TEST_CASE("ritaEnv runs a simple program")
{
  ritaEnvSetEvoEngine("FFNET");

  const char *program =
      "input x real\n"
      "output y real\n"
      "rules x == 1 -> y == 1 : 1";

  ritaEnvPtr env = ritaEnvStart(1,
                                "test.rita",
                                program,
                                STRING_INPUT);
  REQUIRE(env != nullptr);
  int population = ritaEnvGetPopulationSize(env);

  for (int i = 0; i < population; ++i)
  {
    ritaEnvSetNumber(env, i, 1.0, "x");
  }
  int executed = ritaEnvRun(env);

  CHECK(executed == (population - 1));
  CHECK(ritaEnvOutputReady(env));

  double output = ritaEnvGetNumber(env, 0, "y");
  CHECK(std::isfinite(output));

  ritaEnvFinish(env);
  ritaEnvSetEvoEngine(nullptr);
}

TEST_CASE("ritaEnv run executes full population per call")
{
  ritaEnvSetEvoEngine("FFNET");

  const char *program =
      "input x real\n"
      "output y real\n"
      "rules dontcare -> y == y : 0";

  ritaEnvPtr env = ritaEnvStart(1,
                                "test_schedule.rita",
                                program,
                                STRING_INPUT);
  REQUIRE(env != nullptr);

  REQUIRE(ritaEnvGetPopulationSize(env) > 1);
  int population = ritaEnvGetPopulationSize(env);
  CHECK(ritaEnvGetCurrentIndividual(env) == 0);

  for (int i = 0; i < population; ++i)
  {
    ritaEnvSetNumber(env, i, 0.5 + (double)i, "x");
  }

  int firstExecuted = ritaEnvRun(env);
  CHECK(firstExecuted == (population - 1));
  CHECK(ritaEnvGetLastExecutedIndividual(env) == (population - 1));
  CHECK(ritaEnvGetCurrentIndividual(env) == 0);

  double out0 = ritaEnvGetNumber(env, 0, "y");
  double out1 = ritaEnvGetNumber(env, 1, "y");
  CHECK(std::isfinite(out0));
  CHECK(std::isfinite(out1));

  ritaEnvFinish(env);
  ritaEnvSetEvoEngine(nullptr);
}

#if !defined(NDEBUG) && !defined(_WIN32)
TEST_CASE("ritaEnvRun aborts in debug when not all individuals were staged")
{
  pid_t childPid = fork();
  REQUIRE(childPid >= 0);

  if (childPid == 0)
  {
    signal(SIGABRT, SIG_DFL);

    ritaEnvSetEvoEngine("FFNET");

    const char *program =
        "input x real\n"
        "output y real\n"
        "rules x == 1 -> y == 1 : 1";

    ritaEnvPtr env = ritaEnvStart(1,
                                  "test_debug_guard.rita",
                                  program,
                                  STRING_INPUT);
    if (env == nullptr)
      _exit(3);

    // Intentionally stage only one individual; debug guard must abort on run.
    ritaEnvSetNumber(env, 0, 1.0, "x");
    (void)ritaEnvRun(env);

    ritaEnvFinish(env);
    ritaEnvSetEvoEngine(nullptr);
    _exit(0);
  }

  int status = 0;
  REQUIRE(waitpid(childPid, &status, 0) == childPid);
  REQUIRE(WIFSIGNALED(status));
  CHECK(WTERMSIG(status) == SIGABRT);
}
#endif

TEST_CASE("ritaEnv config can be loaded from env and sanitized")
{
  setenv("RITA_EXEC_TIMING", "1", 1);
  setenv("RITA_EXEC_TIMING_EVERY", "17", 1);
  setenv("EVOPROG_DISABLE_AUX_BUFFERS", "1", 1);
  setenv("EVOPROG_WEIGHT_MEM_READ", "99", 1);
  setenv("EVOPROG_WEIGHT_MEM_WRITE", "77", 1);

  ritaEnvConfig config = {};
  ritaEnvConfigLoadFromEnv(&config);
  CHECK(config.execTimingEnabled == true);
  CHECK(config.execTimingEvery == 17);
  CHECK(config.evoProgDisableAuxBuffers == true);
  CHECK(config.evoProgIOWeights.memRead == 0);
  CHECK(config.evoProgIOWeights.memWrite == 0);

  unsetenv("RITA_EXEC_TIMING");
  unsetenv("RITA_EXEC_TIMING_EVERY");
  unsetenv("EVOPROG_DISABLE_AUX_BUFFERS");
  unsetenv("EVOPROG_WEIGHT_MEM_READ");
  unsetenv("EVOPROG_WEIGHT_MEM_WRITE");
}

TEST_CASE("ritaEnvStartWithConfig uses manual runtime config")
{
  ritaEnvSetEvoEngine(nullptr);

  ritaEnvConfig config = {};
  ritaEnvConfigInitDefaults(&config);
  config.engineSelection = RITA_ENGINE_EVOPROG;
  config.evoProgNumInstructions = 7;
  config.execWorkers = 2;
  config.populationSize = 7;

  const char *program =
      "input x real\n"
      "output y real\n"
      "rules dontcare -> y == y : 0";

  ritaEnvPtr env = ritaEnvStartWithConfig(1,
                                          "test_config.rita",
                                          program,
                                          STRING_INPUT,
                                          &config);
  REQUIRE(env != nullptr);

  int population = ritaEnvGetPopulationSize(env);
  REQUIRE(population == 7);
  for (int i = 0; i < population; ++i)
  {
    ritaEnvSetNumber(env, i, (double)i, "x");
  }
  CHECK(ritaEnvRun(env) == (population - 1));

#ifndef NDEBUG
  std::vector<double> snapshot(5000, 0.0);
  int snapshotSize = ritaEnvGetEvoProgSnapshotArray(
      env,
      snapshot.data(),
      (unsigned int)snapshot.size());
  CHECK(snapshotSize > 10);
  // Snapshot format: 9-field header followed by each individual's instruction count.
  CHECK(snapshot[9] == doctest::Approx(7.0));
#endif

  ritaEnvFinish(env);
  ritaEnvSetEvoEngine(nullptr);
}

TEST_CASE("ritaEnv start disables persistence when derived filename is too long")
{
  ritaEnvSetEvoEngine("FFNET");

  const char *program =
      "input x real\n"
      "output y real\n"
      "rules x == 1 -> y == 1 : 1";

  std::string longFileName(300, 'a');
  longFileName += ".rita";

  ritaEnvPtr env = ritaEnvStart(1,
                                longFileName.c_str(),
                                program,
                                STRING_INPUT);
  REQUIRE(env != nullptr);

  int population = ritaEnvGetPopulationSize(env);
  for (int i = 0; i < population; ++i)
  {
    ritaEnvSetNumber(env, i, 1.0, "x");
  }

  CHECK(ritaEnvRun(env) == (population - 1));
  CHECK(std::isfinite(ritaEnvGetNumber(env, 0, "y")));

  ritaEnvFinish(env);
  ritaEnvSetEvoEngine(nullptr);
}
