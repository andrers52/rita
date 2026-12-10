#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <math.h>

#include <ritaEnv.h>

void simpleFunc();

int main()
{

  srand((unsigned int)time(0)); /* garantee random exec every time */

  /* simpleFunc */
  simpleFunc();

  return 0;
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void simpleFunc(void)
{

  float x1 = 0.0f;
  float x2 = 0.0f;

  ritaEnvPtr rita;

  printf("Starting Rita Environment\n");
  printf("Selecting EvoProg engine\n");
  ritaEnvSetEvoEngine("EVOPROG");
  printf("ritaEnvStart(\"simpleFunc.rta\",\"\",FILE);\n");

  rita = ritaEnvStartFromFile(1,
                              "simpleFunc.rta");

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

  unsigned long runsInGeneration = 0;

  /* Explicitly initialize next-input state for every individual. */
  for (int i = 0; i < populationSize; ++i)
  {
    ritaEnvSetNumber(rita, i, 0.0, "result");
  }

  /* clear screen */
  printf("\x1B[2J");

  while (true)
  {
    for (int i = 0; i < populationSize; ++i)
    {
      ritaEnvSetNumber(rita, i, resultByIndividual[i], "result");
    }

    ritaEnvRun(rita);

    double result = 0.0;
    for (int i = 0; i < populationSize; ++i)
    {
      /* get agent output */
      x1 = (float)ritaEnvGetNumber(rita, i, "x1");
      x2 = (float)ritaEnvGetNumber(rita, i, "x2");

      if ((x1 >= (float)-3.0) && (x1 <= (float)12.1) &&
          (x2 >= (float)4.1) && (x2 <= (float)5.8))
      {
        result = 21.5 + x1 * sin(4 * 3.1415 * x1) +
                 x2 * sin(20 * 3.1415 * x2);
      }
      else
      {
        result = 0.0;
      }
      resultByIndividual[i] = result;
    }

    runsInGeneration++;
    if (runsInGeneration >= (unsigned long)MAX_EXEC_NUM)
    {
      ritaEnvNextGeneration(rita);
      runsInGeneration = 0;
      for (int i = 0; i < populationSize; ++i)
      {
        resultByIndividual[i] = 0.0;
        ritaEnvSetNumber(rita, i, 0.0, "result");
      }
    }

    if (!(rand() % 500))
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
        double bestResult = 0.0;

        /* calculate best result based on best output */
        if ((bx1 >= (float)-3.0) && (bx1 <= (float)12.1) &&
            (bx2 >= (float)4.1) && (bx2 <= (float)5.8))
        {
          bestResult = 21.5 + bx1 * sin(4 * 3.1415 * bx1) +
                       bx2 * sin(20 * 3.1415 * bx2);
        }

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
