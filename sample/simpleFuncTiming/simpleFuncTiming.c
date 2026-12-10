#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <ritaEnv.h>

/*
 * simpleFuncTiming is the first profiling-focused sample for Rita.
 * It keeps the simpleFunc objective while enabling execution timing so we can
 * measure current behavior and use those numbers to guide parallelization work.
 */
static double evaluateLandscape(double x1, double x2)
{
  if ((x1 < -3.0) || (x1 > 12.1) || (x2 < 4.1) || (x2 > 5.8))
  {
    return 0.0;
  }

  return 21.5 + x1 * sin(4.0 * 3.1415 * x1) +
         x2 * sin(20.0 * 3.1415 * x2);
}

int main(void)
{
  srand((unsigned int)time(0));

  const unsigned int profilingEvery = 20;
  const unsigned int generationsToRun = 6;
  const unsigned long stepsPerGeneration = (unsigned long)MAX_EXEC_NUM;
  const unsigned long totalSteps =
      (unsigned long)generationsToRun * stepsPerGeneration;

  printf("Starting Rita Environment (simpleFuncTiming)\n");

  ritaEnvConfig config = {};
  ritaEnvConfigInitDefaults(&config);
  config.engineSelection = RITA_ENGINE_EVOPROG;
  config.execWorkers = 0; // auto
  /* Turn on periodic timing reports from the runtime. */
  config.execTimingEnabled = true;
  config.execTimingEvery = profilingEvery;
  config.evoProgNumInstructions = 40;

  printf("Profiling enabled: RITA_EXEC_TIMING=1, RITA_EXEC_TIMING_EVERY=%u\n",
         profilingEvery);
  printf("This demo is the baseline measurement for parallelization iterations.\n");
  printf("Timing lines are emitted to stderr with prefix [RITA_EXEC_TIMING].\n");

  ritaEnvPtr rita = ritaEnvStartFromFileWithConfig(1,
                                                   "simpleFuncTiming.rta",
                                                   &config);
  if (rita == (ritaEnvPtr)NULL)
  {
    printf("RitaEnv initialization error.\n");
    return 1;
  }

  int populationSize = ritaEnvGetPopulationSize(rita);
  int outputSize = ritaEnvGetOutputSize(rita);
  double *resultByIndividual = (double *)calloc((size_t)populationSize,
                                                 sizeof(double));
  if (resultByIndividual == NULL)
  {
    printf("Host state allocation failed.\n");
    ritaEnvFinish(rita);
    return 1;
  }

  for (int i = 0; i < populationSize; ++i)
  {
    ritaEnvSetNumber(rita, i, 0.0, "result");
  }

  unsigned long runsInGeneration = 0;
  unsigned int completedGenerations = 0;

  for (unsigned long step = 0; step < totalSteps; ++step)
  {
    for (int i = 0; i < populationSize; ++i)
    {
      ritaEnvSetNumber(rita, i, resultByIndividual[i], "result");
    }

    ritaEnvRun(rita);

    for (int i = 0; i < populationSize; ++i)
    {
      double x1 = ritaEnvGetNumber(rita, i, "x1");
      double x2 = ritaEnvGetNumber(rita, i, "x2");
      resultByIndividual[i] = evaluateLandscape(x1, x2);
    }

    runsInGeneration++;
    if (runsInGeneration >= stepsPerGeneration)
    {
      double bestFinishedGeneration = ritaEnvNextGeneration(rita);
      completedGenerations++;
      runsInGeneration = 0;

      for (int i = 0; i < populationSize; ++i)
      {
        resultByIndividual[i] = 0.0;
        ritaEnvSetNumber(rita, i, 0.0, "result");
      }

      printf("Generation %u/%u finished. best score=%f\n",
             completedGenerations,
             generationsToRun,
             bestFinishedGeneration);
    }
  }

  const double *bestOutput = ritaEnvGetBestRunOutput(rita);
  if ((bestOutput != NULL) && ritaEnvOutputReady(rita))
  {
    if (outputSize >= 2)
    {
      printf("Last generation best output: x1=%f x2=%f\n",
             bestOutput[0],
             bestOutput[1]);
    }
    else if (outputSize == 1)
    {
      printf("Last generation best output: x1=%f\n", bestOutput[0]);
    }
  }

  printf("Last generation best score=%f\n", ritaEnvGetBestRunScore(rita));

  free(resultByIndividual);
  ritaEnvFinish(rita);
  return 0;
}
