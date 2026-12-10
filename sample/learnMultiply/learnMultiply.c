/*
# Copyright 2019,  Andre Rodrigues da Silva
# This file is part of the Rita Language Interpreter.
*/

#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <math.h>
#include <float.h>

#include <ritaEnv.h>

void learnMultiply();

int main()
{

  srand((unsigned int)time(0)); /* garantee random exec every time */

  /* simpleFunc */
  learnMultiply();

  return 0;
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void learnMultiply(void)
{
  unsigned long iter = 0;
  time_t lastLog = time(NULL);

  ritaEnvPtr rita;

  printf("Starting Rita Environment\n");
  printf("Selecting EvoProg engine\n");
  ritaEnvSetEvoEngine("EVOPROG");
  printf("ritaEnvStart(\"learnMultiply.rta\",\"\",FILE);\n");

  rita = ritaEnvStartFromFile(1,
                              "learnMultiply.rta");

  if (rita == (ritaEnvPtr)NULL)
  {
    printf("RitaEnv Initialization error...\n");
    return;
  }

  /* clear screen */
  printf("\x1B[2J");

  int outputSize = ritaEnvGetOutputSize(rita);
  int populationSize = ritaEnvGetPopulationSize(rita);
  unsigned long runsInGeneration = 0;
  int *x1ByIndividual = (int *)calloc((size_t)populationSize, sizeof(int));
  int *x2ByIndividual = (int *)calloc((size_t)populationSize, sizeof(int));
  int *multiplyResultByIndividual = (int *)calloc((size_t)populationSize, sizeof(int));
  if (x1ByIndividual == NULL || x2ByIndividual == NULL ||
      multiplyResultByIndividual == NULL)
  {
    printf("Host state allocation failed.\n");
    free(x1ByIndividual);
    free(x2ByIndividual);
    free(multiplyResultByIndividual);
    ritaEnvFinish(rita);
    return;
  }

  while (true)
  {
    for (int i = 0; i < populationSize; ++i)
    {
      x1ByIndividual[i] = rand() % 2 + 1;
      x2ByIndividual[i] = rand() % 2 + 1;
      ritaEnvSetNumber(rita, i, (double)x1ByIndividual[i], "x1");
      ritaEnvSetNumber(rita, i, (double)x2ByIndividual[i], "x2");
    }

    ritaEnvRun(rita);

    for (int i = 0; i < populationSize; ++i)
    {
      multiplyResultByIndividual[i] = (int)ritaEnvGetNumber(rita, i, "multiplyResult");
    }

    iter++;
    runsInGeneration++;
    if (runsInGeneration >= (unsigned long)MAX_EXEC_NUM)
    {
      ritaEnvNextGeneration(rita);
      runsInGeneration = 0;
    }

    time_t now = time(NULL);
    if (now != lastLog)
    {
      lastLog = now;
      double currentScore = ritaEnvGetLastRunScore(rita);
      double bestScore = ritaEnvGetBestRunScore(rita);
      bool hasBestScore = (bestScore > (-DBL_MAX / 2.0));
      printf("iter=%lu score=%e", iter, currentScore);
      if (hasBestScore)
      {
        printf(" best=%e", bestScore);
      }
      printf(" x1=%d x2=%d multiplyResult=%d diff=%d",
             x1ByIndividual[0],
             x2ByIndividual[0],
             multiplyResultByIndividual[0],
             ((x1ByIndividual[0] * x2ByIndividual[0]) - multiplyResultByIndividual[0]));
      if (hasBestScore && outputSize > 0 && ritaEnvOutputReady(rita))
      {
        const double *bestOut = ritaEnvGetBestRunOutput(rita);
        if (bestOut != NULL)
        {
          printf(" bestMultiply=%d", (int)bestOut[0]);
        }
      }
      printf("\n");
      fflush(stdout);
    }

    /* where do I stop?
       if((execResult > 30.0) && (!(rand()%1000000))) break;*/
  }

  printf("everything run just fine. Finishing Rita Environment\n");

  free(x1ByIndividual);
  free(x2ByIndividual);
  free(multiplyResultByIndividual);
  ritaEnvFinish(rita);
}
