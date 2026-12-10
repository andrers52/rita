#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <math.h>
#include <string.h>
#include <limits.h>

#include <ritaEnv.h>

void simpleFuncAsyncCredit(void);
static double evaluateSimpleFuncResult(float x1, float x2);
static bool debugFlagEnabled(const char *envName);
static unsigned int envUnsignedOrDefault(const char *envName, unsigned int defaultValue);
static unsigned int randomDelayExecutions(unsigned int minDelay, unsigned int maxDelay);

int main()
{

  srand((unsigned int)time(0)); /* garantee random exec every time */

  /* simpleFuncAsyncCredit */
  simpleFuncAsyncCredit();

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

static bool debugFlagEnabled(const char *envName)
{
  const char *envValue = getenv(envName);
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

static unsigned int envUnsignedOrDefault(const char *envName, unsigned int defaultValue)
{
  const char *envValue = getenv(envName);
  if (envValue == NULL || envValue[0] == '\0')
  {
    return defaultValue;
  }

  char *endPtr = NULL;
  unsigned long parsed = strtoul(envValue, &endPtr, 10);
  if (endPtr == envValue || (endPtr != NULL && endPtr[0] != '\0'))
  {
    return defaultValue;
  }

  if (parsed > (unsigned long)UINT_MAX)
  {
    return defaultValue;
  }

  return (unsigned int)parsed;
}

static unsigned int randomDelayExecutions(unsigned int minDelay, unsigned int maxDelay)
{
  if (maxDelay <= minDelay)
  {
    return minDelay;
  }

  return minDelay + (unsigned int)(rand() % (int)(maxDelay - minDelay + 1));
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void simpleFuncAsyncCredit(void)
{

  float x1 = 0.0f;
  float x2 = 0.0f;

  ritaEnvPtr rita;

  printf("Starting Rita Environment\n");
  printf("Selecting EvoProg engine\n");
  ritaEnvSetEvoEngine("EVOPROG");
  printf("ritaEnvStart(\"simpleFuncAsyncCredit.rta\",\"\",FILE);\n");

  rita = ritaEnvStartFromFile(1,
                              "simpleFuncAsyncCredit.rta");

  if (rita == (ritaEnvPtr)NULL)
  {
    printf("RitaEnv Initialization error...\n");
    return;
  }

  int outputSize = ritaEnvGetOutputSize(rita);
  int populationSize = ritaEnvGetPopulationSize(rita);
  double *resultByIndividual = (double *)calloc((size_t)populationSize,
                                                 sizeof(double));
  if (resultByIndividual == NULL)
  {
    printf("Host state allocation failed.\n");
    ritaEnvFinish(rita);
    return;
  }

  const unsigned long runsPerGeneration = (unsigned long)(MAX_EXEC_NUM * populationSize);
  unsigned long runsInGeneration = 0;
  unsigned long iteration = 0;
  int pendingIndividual = -1;
  double pendingResult = 0.0;
  unsigned long pendingDueIteration = 0;
  bool hasPendingCredit = false;
  bool debugAsyncCredit = debugFlagEnabled("RITA_ASYNC_CREDIT_DEBUG");

  unsigned int minAsyncDelay = envUnsignedOrDefault("RITA_ASYNC_DELAY_MIN", 1U);
  unsigned int maxAsyncDelay = envUnsignedOrDefault("RITA_ASYNC_DELAY_MAX", 5U);
  if (maxAsyncDelay < minAsyncDelay)
  {
    unsigned int tmp = minAsyncDelay;
    minAsyncDelay = maxAsyncDelay;
    maxAsyncDelay = tmp;
  }

  if (debugAsyncCredit)
  {
    printf("Async credit debug mode ON (RITA_ASYNC_CREDIT_DEBUG).\n");
    printf("Configured delay range in executions: [%u, %u]\n",
           minAsyncDelay, maxAsyncDelay);
  }

  /* Initialize input state for every individual. */
  for (int i = 0; i < populationSize; ++i)
  {
    ritaEnvSetNumber(rita, i, 0.0, "result");
  }

  if (!debugAsyncCredit)
  {
    /* clear screen */
    printf("\x1B[2J");
  }

  while (true)
  {
    int creditedIndividual = -1;
    double creditedResult = 0.0;
    bool forcedPendingDelivery = false;
    bool scheduledCurrentAsPending = false;
    bool deliveredCurrentNow = false;
    const char *currentDeliveryReason = "slot_busy";
    unsigned int scheduledDelay = 0;

    int executedIndividual = ritaEnvRun(rita);
    iteration++;

    /* get agent output */
    x1 = (float)ritaEnvGetNumber(rita, executedIndividual, "x1");
    x2 = (float)ritaEnvGetNumber(rita, executedIndividual, "x2");

    double result = evaluateSimpleFuncResult(x1, x2);
    resultByIndividual[executedIndividual] = result;

    runsInGeneration++;
    unsigned long remainingRunsInGeneration = runsPerGeneration - runsInGeneration;

    /* Deliver pending credit when due, or force it before generation ends. */
    if (hasPendingCredit &&
        ((iteration >= pendingDueIteration) || (remainingRunsInGeneration == 0)))
    {
      ritaEnvSetNumber(rita, pendingIndividual, pendingResult, "result");
      creditedIndividual = pendingIndividual;
      creditedResult = pendingResult;
      forcedPendingDelivery = (iteration < pendingDueIteration);
      hasPendingCredit = false;
    }

    /* Never hold two pending values: if a pending slot is occupied, deliver
       current result immediately instead of queueing another one. */
    if (!hasPendingCredit)
    {
      unsigned int maxDelayAllowed = 0;
      if (remainingRunsInGeneration > 0)
      {
        maxDelayAllowed = (unsigned int)remainingRunsInGeneration;
      }

      if (maxDelayAllowed == 0)
      {
        ritaEnvSetNumber(rita, executedIndividual, result, "result");
        deliveredCurrentNow = true;
        currentDeliveryReason = "no_future_run_in_generation";
      }
      else
      {
        unsigned int effectiveMinDelay = minAsyncDelay;
        unsigned int effectiveMaxDelay = maxAsyncDelay;
        if (effectiveMinDelay > maxDelayAllowed)
        {
          effectiveMinDelay = maxDelayAllowed;
        }
        if (effectiveMaxDelay > maxDelayAllowed)
        {
          effectiveMaxDelay = maxDelayAllowed;
        }
        if (effectiveMinDelay > effectiveMaxDelay)
        {
          effectiveMinDelay = effectiveMaxDelay;
        }

        scheduledDelay = randomDelayExecutions(effectiveMinDelay, effectiveMaxDelay);
        if (scheduledDelay == 0)
        {
          ritaEnvSetNumber(rita, executedIndividual, result, "result");
          deliveredCurrentNow = true;
          currentDeliveryReason = "zero_delay";
        }
        else
        {
          pendingIndividual = executedIndividual;
          pendingResult = result;
          pendingDueIteration = iteration + (unsigned long)scheduledDelay;
          hasPendingCredit = true;
          scheduledCurrentAsPending = true;
        }
      }
    }
    else
    {
      ritaEnvSetNumber(rita, executedIndividual, result, "result");
      deliveredCurrentNow = true;
      currentDeliveryReason = "pending_slot_busy";
    }

    if (debugAsyncCredit)
    {
      if (creditedIndividual >= 0)
      {
        printf("[async-debug] iter=%lu executed=%d credited=%d credit=%e%s\n",
               iteration, executedIndividual, creditedIndividual, creditedResult,
               forcedPendingDelivery ? " forced_before_generation_end" : "");
      }
      else
      {
        printf("[async-debug] iter=%lu executed=%d credited=none\n",
               iteration, executedIndividual);
      }

      if (scheduledCurrentAsPending)
      {
        printf("[async-debug]   scheduled pending individual=%d delay=%u due_iter=%lu\n",
               executedIndividual, scheduledDelay, pendingDueIteration);
      }
      if (deliveredCurrentNow)
      {
        printf("[async-debug]   delivered current immediately individual=%d reason=%s\n",
               executedIndividual, currentDeliveryReason);
      }
      fflush(stdout);
    }

    if (runsInGeneration >= runsPerGeneration)
    {
      /* Safety flush; should never trigger with maxDelayAllowed clamping. */
      if (hasPendingCredit)
      {
        ritaEnvSetNumber(rita, pendingIndividual, pendingResult, "result");
        if (debugAsyncCredit)
        {
          printf("[async-debug] generation-end safety flush credited=%d credit=%e\n",
                 pendingIndividual, pendingResult);
          fflush(stdout);
        }
        hasPendingCredit = false;
      }

      ritaEnvNextGeneration(rita);
      runsInGeneration = 0;
      for (int i = 0; i < populationSize; ++i)
      {
        resultByIndividual[i] = 0.0;
        ritaEnvSetNumber(rita, i, 0.0, "result");
      }
    }

    if (!debugAsyncCredit && !(rand() % 500))
    {
      /*       printf("x1 = %e, x2 = %e\n", x1,x2); */
      printf("\x1b[%d;%dH", 10, 30); /* goto 10,30 */
      printf("r %e \n", result);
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
  ritaEnvFinish(rita);
}
