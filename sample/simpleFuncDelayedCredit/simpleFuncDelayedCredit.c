#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <math.h>
#include <string.h>

#include <ritaEnv.h>

void simpleFuncDelayedCredit(void);
static double evaluateSimpleFuncResult(float x1, float x2);
static bool delayedCreditDebugEnabled(void);

int main()
{

  srand((unsigned int)time(0)); /* garantee random exec every time */

  /* simpleFuncDelayedCredit */
  simpleFuncDelayedCredit();

  return 0;
}

static double evaluateSimpleFuncResult(float x1, float x2)
{
  if ((x1 < (float)-3.0) || (x1 > (float)12.1) ||
      (x2 < (float)4.1) || (x2 > (float)5.8))
  {
    return 0.0;
  }

  return 21.5 + x1 * sin(4 * 3.1415 * x1) +
         x2 * sin(20 * 3.1415 * x2);
}

static bool delayedCreditDebugEnabled(void)
{
  const char *envValue = getenv("RITA_DELAYED_CREDIT_DEBUG");
  if (envValue == NULL || envValue[0] == '\0')
  {
    return false;
  }

  if ((strcmp(envValue, "0") == 0) ||
      (strcmp(envValue, "false") == 0) ||
      (strcmp(envValue, "FALSE") == 0) ||
      (strcmp(envValue, "off") == 0) ||
      (strcmp(envValue, "OFF") == 0) ||
      (strcmp(envValue, "no") == 0) ||
      (strcmp(envValue, "NO") == 0))
  {
    return false;
  }

  return true;
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void simpleFuncDelayedCredit(void)
{
  ritaEnvPtr rita;

  printf("Starting Rita Environment\n");
  printf("Selecting EvoProg engine\n");
  ritaEnvSetEvoEngine("EVOPROG");
  printf("ritaEnvStart(\"simpleFuncDelayedCredit.rta\",\"\",FILE);\n");

  rita = ritaEnvStartFromFile(1,
                              "simpleFuncDelayedCredit.rta");

  if (rita == (ritaEnvPtr)NULL)
  {
    printf("RitaEnv Initialization error...\n");
    return;
  }

  int outputSize = ritaEnvGetOutputSize(rita);
  int populationSize = ritaEnvGetPopulationSize(rita);
  double *resultByIndividual = (double *)calloc((size_t)populationSize,
                                                 sizeof(double));
  double *delayedResultByIndividual = (double *)calloc((size_t)populationSize,
                                                        sizeof(double));
  if (resultByIndividual == NULL)
  {
    printf("Host state allocation failed.\n");
    ritaEnvFinish(rita);
    return;
  }
  if (delayedResultByIndividual == NULL)
  {
    printf("Host state allocation failed.\n");
    free(resultByIndividual);
    ritaEnvFinish(rita);
    return;
  }

  unsigned long runsInGeneration = 0;
  unsigned long iteration = 0;
  bool hasDelayedCredit = false;
  bool debugDelayedCredit = delayedCreditDebugEnabled();

  if (debugDelayedCredit)
  {
    printf("Delayed credit debug mode ON (RITA_DELAYED_CREDIT_DEBUG).\n");
  }

  /* Initialize input state for every individual. */
  for (int i = 0; i < populationSize; ++i)
  {
    ritaEnvSetNumber(rita, i, 0.0, "result");
  }

  if (!debugDelayedCredit)
  {
    /* clear screen */
    printf("\x1B[2J");
  }

  while (true)
  {
    for (int i = 0; i < populationSize; ++i)
    {
      double creditToApply = hasDelayedCredit ? delayedResultByIndividual[i] : 0.0;
      ritaEnvSetNumber(rita, i, creditToApply, "result");
    }

    ritaEnvRun(rita);
    iteration++;

    double lastResult = 0.0;
    for (int i = 0; i < populationSize; ++i)
    {
      float x1 = (float)ritaEnvGetNumber(rita, i, "x1");
      float x2 = (float)ritaEnvGetNumber(rita, i, "x2");
      double result = evaluateSimpleFuncResult(x1, x2);
      resultByIndividual[i] = result;
      delayedResultByIndividual[i] = result;
      lastResult = result;
    }
    hasDelayedCredit = true;

    if (debugDelayedCredit)
    {
      printf("[delay-debug] iter=%lu population_step_done sample_credit=%e\n",
             iteration, delayedResultByIndividual[0]);
      fflush(stdout);
    }

    runsInGeneration++;
    if (runsInGeneration >= (unsigned long)MAX_EXEC_NUM)
    {
      ritaEnvNextGeneration(rita);
      runsInGeneration = 0;
      for (int i = 0; i < populationSize; ++i)
      {
        resultByIndividual[i] = 0.0;
        delayedResultByIndividual[i] = 0.0;
      }
      hasDelayedCredit = false;
    }

    if (!debugDelayedCredit && !(rand() % 500))
    {
      /*       printf("x1 = %e, x2 = %e\n", x1,x2); */
      printf("\x1b[%d;%dH", 10, 30); /* goto 10,30 */
      printf("r %e \n", lastResult);
      printf("\x1b[%d;%dH", 11, 30);
      printf("score %e \n", ritaEnvGetLastRunScore(rita));

      const double *bestOut = ritaEnvGetBestRunOutput(rita);
      double bestScore = ritaEnvGetBestRunScore(rita);
      if (bestOut != NULL && ritaEnvOutputReady(rita))
      {
        printf("\x1b[%d;%dH", 12, 30);
        float bx1 = (float)bestOut[0];
        float bx2 = (float)bestOut[1];
        double bestResult = evaluateSimpleFuncResult(bx1, bx2);

        if (outputSize >= 2)
        {
          printf("best(x1,x2) %e %e \n", bx1, bx2);
        }
        else if (outputSize == 1)
        {
          printf("best(x1) %e \n", bx1);
        }

        printf("\x1b[%d;%dH", 13, 30);
        printf("best result %e \n", bestResult);
      }

      printf("\x1b[%d;%dH", 14, 30);
      printf("best score %e \n", bestScore);
    }

    /* where do I stop?
       if((execResult > 30.0) && (!(rand()%1000000))) break;*/
  }

  printf("everything run just fine. Finishing Rita Environment\n");

  free(resultByIndividual);
  free(delayedResultByIndividual);
  ritaEnvFinish(rita);
}
