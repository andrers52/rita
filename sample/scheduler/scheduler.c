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

int checkDeadLockPerPosition(int initial_pos, int pos_to_check);

/* macros */

#define STATUS_AT_MACHINE(x) machine_info[x].status
#define NEW_MACHINE_FOR_PART_AT_POS(x) machine_info[x].part.path[machine_info[x].part.path_pointer]

#define gotoxy(l, c) printf("\x1b[%d;%dH", l, c)
#define clear_screen() printf("\x1B[2J")

/* definitions */

#define NUM_STEPS_IN_PATH 4
#define MAX_PROCESSING_TIME 100
#define SHOW_POSIBILITY 10000 /* one chance in X */
#define NO_MOVE 5             /* rita instruction to not move part */
#define DATA_FILE_NAME "./plot/scheduler_plot.dat"

#define MACHINE_0_PROCESSING_TIME 10
#define MACHINE_1_PROCESSING_TIME 20
#define MACHINE_2_PROCESSING_TIME 30
#define MACHINE_3_PROCESSING_TIME 40

/* Problem:

Definitions:
let PART be a part to be processed by a set
MACHINES = {MACHINE_0,MACHINE_1,MACHINE_2,MACHINE_3}. A PART has a
processing path PROCESSING_PATH = (STEP_0, STEP_1, STEP_2, STEP_3,CURRENT_STEP),
where the elements point to machines
The elemens of the step set mean,respectively: goto machine type 0,1,2,3; goto
final position and do not move. A part be on a machine
MACHINE = {START_POSITION,MACHINE_0,MACHINE_1,MACHINE_2,MACHINE_3,
FINISH_POSITION),
on a simulation time step, the machines have a status MACHINE_STATUS = {READY,
NO_PART, PROCESSING}, where READY means that a part is ready to be
taken from that position. When MACHINE_STATUS is NO_PART, the path
value and the current path counter are irrelevant. The value PROCESSING
mean there is a part at that position being processed.

Each MACHINE has a corresponding prossessing time defined by
PROCESSING_TIME = {PROCESSING_TIME_MACHINE_0,PROCESSING_TIME_MACHINE_1,
PROCESSING_TIME_MACHINE_2,PROCESSING_TIME_MACHINE_3}.
The total time spent by all parts under processing at a given moment is
defined by DELIVERED_PARTS.
When a part is removed from the start position a new one is put imediatelly at
that position.

Objective:
Create a scheduler that minimizes DELIVERED_PARTS with no deadlocks.


Input:
machine (type MACHINE) where the part to be move is and step
representing the step to be performed.

Output:
M0 M1 M2 M3 F -> each representing the position the part to be moved is at.
The vars hold a value of type MACHINE, representing the next position the part
is to be put at.

LOST_PARTS {0,1} -> the environment detected a deadlock will occur if the action is
                  taken. When this happens the
                  environment sets LOST_PARTS to 1 and DO NOT execute the move.
                  LOST_PARTS is set to 0 again after a valid move is requested.
INVALID_STEP   -> The step sent is not valid (1), or valid (0)
DELIVERED_PARTS     -> current total time
*/

/* types */

/* machine type */
typedef enum
{
  START_POSITION,
  MACHINE_0,
  MACHINE_1,
  MACHINE_2,
  MACHINE_3,
  FINISH_POSITION,
  MAX_MACHINE
} MACHINE;

/* machine status type */
typedef enum
{
  READY,
  NO_PART,
  PROCESSING,
  MAX_MACHINE_STATUS
} MACHINE_STATUS;

/* part information */
typedef struct
{
  /* part processing path for part at each machine. STEP converted to unsigned
   char.
   Note: all values (0,1,2,3) set to NO_STEP means no part at that position */
  unsigned char path[NUM_STEPS_IN_PATH];

  /* pointer to next step in path */
  unsigned char path_pointer;

} part_infoT;

/* machine information  -- this is the anonymous information -- */
typedef struct
{
  /* status for each machine.
     received as an unsigned char and converted to MACHINE_STATUS */
  unsigned char status;

  /* when processing a part, decrement this value. zero value means processed */
  unsigned char machine_remaining_processing_time;

  /* part in this position */
  part_infoT part;

} machine_infoT;

/*** vars ***/

/** environment input <- ritaEnv output **/

/* next step for each machine.
   to be converted by unsigned char */
static MACHINE PART_TO_MOVE_MACHINE;

/* time each machine takes to process a part */
static unsigned char machine_processing_time_const[MAX_MACHINE - 1];

/** environment ouput -> ritaEnv input **/

/* -1 means finish position doesn't need to be accounted */
static machine_infoT machine_info[MAX_MACHINE - 1]; /* anonymous data */

/* this is the information to pass to the rita system */
static unsigned char INVALID_STEP;
static unsigned int LOST_PARTS, DELIVERED_PARTS;

static ritaEnvPtr rita;
static int outputSize;
static int populationSize = 0;
static int last_executed_individual = 0;
static unsigned long runsInGeneration = 0;

static FILE *data_file;

/* global simulation time */
static unsigned long simulation_time;

/* simulation report control vars */
static unsigned char last_invalid_step;
static unsigned int last_lost_parts, last_delivered_parts;

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void clearPart(part_infoT *pi)
{
  int j;

  for (j = 0; j < NUM_STEPS_IN_PATH; j++)
  {
    pi->path[j] = (unsigned char)START_POSITION;
  }

  pi->path_pointer = 0;
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void clearPosition(int pl)
{

  machine_info[pl].status = (unsigned char)NO_PART;
  machine_info[pl].machine_remaining_processing_time = 0;
  clearPart(&machine_info[pl].part);
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void movePartBack(int from, int to)
{

  if (from == to)
  {
    machine_info[to].machine_remaining_processing_time = 0;
    machine_info[to].part.path_pointer--;
  }
  else
  {

    /* move part around */
    machine_info[to].part = machine_info[from].part;
    machine_info[to].machine_remaining_processing_time = 0;
    machine_info[to].part.path_pointer--;
    machine_info[to].status = (unsigned char)READY;
    clearPosition(from);
  }
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void deliverPart(int from)
{

  DELIVERED_PARTS++;
  /* just remove part*/
  clearPosition(from);
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void movePart(int from, int to)
{

  if (from == to)
  {
    machine_info[to].machine_remaining_processing_time =
        machine_processing_time_const[to];
    machine_info[to].part.path_pointer++;
  }
  else if (to == FINISH_POSITION)
  {
    deliverPart(from);
    return;
  }
  else
  {
    /* move part around */
    machine_info[to].part = machine_info[from].part;
    machine_info[to].status = (unsigned char)PROCESSING;
    machine_info[to].machine_remaining_processing_time =
        machine_processing_time_const[to];
    machine_info[to].part.path_pointer++;
    clearPosition(from);
  }
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void insertPartAtStart(void)
{

  int j;
  unsigned char val;

  machine_info[START_POSITION].status = (unsigned char)READY;
  machine_info[START_POSITION].part.path_pointer = 0;

  /* set random path for part at start position */
  for (j = 0; j < NUM_STEPS_IN_PATH; j++)
  {

    if (j != (NUM_STEPS_IN_PATH - 1))
    {

      do
      {
        do
        {
          /* + 1 TO AVOID STEP TO START POSITION */
          val = (rand() % FINISH_POSITION) + 1;
        } while (val == (unsigned char)FINISH_POSITION); /* avoid premature step to finish */

        machine_info[START_POSITION].part.path[j] = val;

        /* avoid passing twice in the same machine */
      } while ((j > 0) &&
               (machine_info[START_POSITION].part.path[j] ==
                machine_info[START_POSITION].part.path[j - 1]));
    }
    else
    {

      /*last move goes to finish position */
      machine_info[START_POSITION].part.path[j] = (unsigned char)FINISH_POSITION;
    }
  }
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
int checkDeadLock(int first_pos_to_check)
{
  int i, from, to;

  from = first_pos_to_check;
  to = NEW_MACHINE_FOR_PART_AT_POS(first_pos_to_check);

  if ((from == FINISH_POSITION) ||
      (to == FINISH_POSITION) ||
      (NEW_MACHINE_FOR_PART_AT_POS(to) == FINISH_POSITION) ||
      (STATUS_AT_MACHINE(to) != NO_PART))
  {

    return 0; /* no deadlock */
  }

  /* perform step */
  movePart(from, to);

  if (checkDeadLockPerPosition(to, NEW_MACHINE_FOR_PART_AT_POS(to)))
  {

    /* move back */
    movePartBack(to, from);
    return 1;
  }

  /* move back */
  movePartBack(to, from);

  for (i = START_POSITION; i <= MACHINE_3; i++)
  {

    if (STATUS_AT_MACHINE(i) == NO_PART)
    {
      continue;
    }

    if (i == first_pos_to_check)
    {
      continue;
    }

    from = i;
    to = NEW_MACHINE_FOR_PART_AT_POS(i);

    if ((from == FINISH_POSITION) ||
        (to == FINISH_POSITION) ||
        (NEW_MACHINE_FOR_PART_AT_POS(to) == FINISH_POSITION) ||
        (STATUS_AT_MACHINE(to) != NO_PART))
    {

      return 0; /* no deadlock */
    }

    /* perform step */
    movePart(from, to);

    if (checkDeadLockPerPosition(to, NEW_MACHINE_FOR_PART_AT_POS(to)))
    {

      /* move back */
      movePartBack(to, from);
      return 1;
    }

    /* move back */
    movePartBack(to, from);
  }

  return 0; /* no deadlock */
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
int checkDeadLockPerPosition(int initial_pos, int pos_to_check)
{

  int next_pos;

  if ((initial_pos == FINISH_POSITION) ||
      (pos_to_check == FINISH_POSITION))
  {
    return 0; /* no deadlock */
  }

  if ((STATUS_AT_MACHINE(initial_pos) == NO_PART) ||
      (STATUS_AT_MACHINE(pos_to_check) == NO_PART))
  {
    return 0; /* no deadlock */
  }

  if (initial_pos == pos_to_check)
  {
    return 1; /* found dependency circularity -> deadlock */
  }

  next_pos = NEW_MACHINE_FOR_PART_AT_POS(pos_to_check);

  /* recurse */
  return checkDeadLockPerPosition(initial_pos, next_pos);
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void initialize(void)
{

  unsigned char aux;
  int i, j;

  /* initialization */

  printf("sizeof(machine_info): %lu\n", (unsigned long)sizeof(machine_info));

  /* exit(0); */

  simulation_time = 0;

  data_file = fopen(DATA_FILE_NAME, "w");
  if (!data_file)
  {
    printf("Data file initialization error!\n");
    exit(0);
  }

  fprintf(data_file, "#This file is called DATA_FILE_NAME\n");
  fprintf(data_file, "#scheduler simulation result (parts/machines)\n");
  fprintf(data_file, "#SIMULATION_TIME\tLOST_PARTS\tDELIVERED_PARTS\tINVALID_STEP\n");

  printf("Starting Rita Environment\n");
  printf("Selecting EvoProg engine\n");
  ritaEnvSetEvoEngine("EVOPROG");
  printf("ritaEnvStart(\"scheduler.rta\",\"\",FILE);\n");

  rita = ritaEnvStartFromFile(3,
                              "scheduler.rta");

  if (rita == (ritaEnvPtr)NULL)
  {
    printf("RitaEnv Initialization error...\n");
    return;
  }

  outputSize = ritaEnvGetOutputSize(rita);
  populationSize = ritaEnvGetPopulationSize(rita);

  /* environment initialization */

  LOST_PARTS = 0;
  DELIVERED_PARTS = 0;
  INVALID_STEP = 0;

  /* display control var init */
  last_invalid_step = 0;
  last_lost_parts = 0;
  last_delivered_parts = 0;

  /* set constant processing times for machines */
  machine_processing_time_const[MACHINE_0] = MACHINE_0_PROCESSING_TIME;
  machine_processing_time_const[MACHINE_1] = MACHINE_1_PROCESSING_TIME;
  machine_processing_time_const[MACHINE_2] = MACHINE_2_PROCESSING_TIME;
  machine_processing_time_const[MACHINE_3] = MACHINE_3_PROCESSING_TIME;

  for (i = START_POSITION + 1; i < FINISH_POSITION; i++)
  {
    clearPosition(i);
  }

  /* initialize start position */
  insertPartAtStart();
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void execRita(void)
{
  /** set ritaEnv input **/
  for (int individual = 0; individual < populationSize; ++individual)
  {
    /* context data (* REVIEW !*) */
    ritaEnvSetAnonCharArray(rita,
                            individual,
                            (const char *)&machine_info,
                            (unsigned int)sizeof(machine_info));

    /** simulation status **/
    ritaEnvSetNumber(rita,
                     individual,
                     LOST_PARTS,
                     "LOST_PARTS");
    ritaEnvSetNumber(rita,
                     individual,
                     INVALID_STEP,
                     "INVALID_STEP");
    ritaEnvSetNumber(rita,
                     individual,
                     DELIVERED_PARTS,
                     "DELIVERED_PARTS");
  }

  /***** exec evolutionary engine *****/
  last_executed_individual = ritaEnvRun(rita);
  runsInGeneration++;
  if (runsInGeneration >= (unsigned long)MAX_EXEC_NUM)
  {
    ritaEnvNextGeneration(rita);
    runsInGeneration = 0;
  }
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void dropPartAtMachine(int pos)
{
  clearPosition(pos);
  LOST_PARTS++;
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void execEnvironment(void)
{

  unsigned char aux;
  int i, j;
  int from, to;

  /* get ritaEnv output*/
  aux = (unsigned char)ritaEnvGetNumber(rita,
                                        last_executed_individual,
                                        "PART_TO_MOVE_MACHINE");

  /* Add new part to start position if there is none */
  if (STATUS_AT_MACHINE(START_POSITION) == NO_PART)
  {
    insertPartAtStart();
  }

  PART_TO_MOVE_MACHINE = (MACHINE)aux;

  /*PART_TO_MOVE_MACHINE = (MACHINE) rand()%NO_MOVE;*/

  /**** exec environment ****/

  simulation_time++;

  /* restart status vars */
  INVALID_STEP = 0;

  if (PART_TO_MOVE_MACHINE == NO_MOVE)
  {
    /* nothing to do */
    return;
  }

  from = PART_TO_MOVE_MACHINE;
  to = NEW_MACHINE_FOR_PART_AT_POS(PART_TO_MOVE_MACHINE);

  /* decrease processing time for machines processing parts */
  for (i = MACHINE_0; i <= MACHINE_3; i++)
  {
    if (machine_info[i].status == (unsigned char)PROCESSING)
    {
      if (machine_info[i].machine_remaining_processing_time > 0)
      {
        machine_info[i].machine_remaining_processing_time--;
      }
      else
      {
        /* change status */
        machine_info[i].status = (unsigned char)READY;
      }
    }
  }

  /* check if ritaEnv conmands are valid */
  /* out of range */
  if ((from < (unsigned char)MAX_MACHINE) &&
      /* can get part from machine? */
      (STATUS_AT_MACHINE(from) == READY) &&
      /* can put part on machine? */
      ((STATUS_AT_MACHINE(to) == NO_PART) ||
       (to == from) ||
       (to == FINISH_POSITION)))
  {

    if (to == FINISH_POSITION)
    {
      deliverPart(from);
      return;
    }

    if (checkDeadLock(from))
    {

      /* throw away offending part */
      dropPartAtMachine(from);
      INVALID_STEP = 1;
      return;
    }

    /* perform step */
    movePart(from, to);
    return;
  }
  else
  {
    INVALID_STEP = 1; /* invalid step value */
  }
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
char *status2Str(unsigned char statusCode)
{
  switch (statusCode)
  {
  case (unsigned char)READY:
    return "READY";
  case (unsigned char)NO_PART:
    return "NO PART";
  case (unsigned char)PROCESSING:
    return "PROC";
  default:
    return "UNKNOWN";
  }
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
void showResults(void)
{

  volatile int aux;
  int i, j, l, c;

  /* save data to file*/
  if ((last_invalid_step == INVALID_STEP) &&
      (last_lost_parts == LOST_PARTS) &&
      (last_delivered_parts == DELIVERED_PARTS))
  {
    /* nothing to show */
    return;
  }

  /* show new scenario */

  last_invalid_step = INVALID_STEP;
  last_lost_parts = LOST_PARTS;
  last_delivered_parts = DELIVERED_PARTS;

  fprintf(data_file,
          "%lu\t%d\t%d\t%d\n",
          (unsigned long)simulation_time,
          LOST_PARTS,
          DELIVERED_PARTS,
          INVALID_STEP);
  fflush(data_file);

  /* clear screen */
  clear_screen();

  /* show rita env named input */
  gotoxy(0, 0);
  printf("LOST:%d", LOST_PARTS);
  gotoxy(0, 16);
  printf("INVALID_STEP:%d", INVALID_STEP);
  gotoxy(0, 33);
  printf("DELIVERED:%d", DELIVERED_PARTS);
  gotoxy(0, 53);
  printf("PART_TO_MOVE_MACHINE:%d", PART_TO_MOVE_MACHINE);

  double currentScore = ritaEnvGetLastRunScore(rita);
  double bestScore = ritaEnvGetBestRunScore(rita);
  int hasBestScore = (bestScore > (-DBL_MAX / 2.0));

  gotoxy(1, 0);
  printf("SCORE:%e", currentScore);
  if (hasBestScore)
  {
    gotoxy(1, 20);
    printf("BEST_SCORE:%e", bestScore);
  }
  if (hasBestScore && outputSize > 0 && ritaEnvOutputReady(rita))
  {
    const double *bestOut = ritaEnvGetBestRunOutput(rita);
    if (bestOut != NULL)
    {
      gotoxy(1, 50);
      printf("BEST_MOVE:%d", (int)bestOut[0]);
    }
  }

  /* show parts at machines */
  l = 3;
  c = 0;

  /* show legends */
  gotoxy(l, c);
  l++;
  printf("status:");
  gotoxy(l, c);
  l++;
  printf("process_time_const");
  gotoxy(l, c);
  l++;
  printf("remaining_process_time:");

  gotoxy(l, c);
  l++;
  printf("path_pointer:");

  for (i = 0; i < NUM_STEPS_IN_PATH; i++)
  {
    gotoxy(l, c);
    l++;
    printf("path(%d):", i);
  }

  c = 25;

  for (i = START_POSITION; i < MAX_MACHINE - 1; i++)
  {
    l = 3; /* get back */
    gotoxy(l, c);
    l++;
    printf("%s", status2Str(machine_info[i].status));
    gotoxy(l, c);
    l++;
    printf("%d", machine_processing_time_const[i]);
    gotoxy(l, c);
    l++;
    printf("%d", machine_info[i].machine_remaining_processing_time);

    if (machine_info[i].status != (unsigned char)NO_PART)
    {
      gotoxy(l, c);
      l++;
      printf("%d", machine_info[i].part.path_pointer);

      for (j = 0; j < NUM_STEPS_IN_PATH; j++)
      {
        gotoxy(l, c);
        l++;
        printf("%d", machine_info[i].part.path[j]);
      }
    }
    c += 9;
  }

  fflush(stdout);

  /* for(aux=0;aux<2000000;aux++); */
}

/* ************************************************************** */
/* ************************************************************** */
/* ************************************************************** */
int main()
{

  srand((unsigned int)time(0)); /* garantee random exec every time */

  /* scheduler */
  initialize();

  while (1)
  {
    if (!(rand() % SHOW_POSIBILITY))
      showResults();

    execRita();
    execEnvironment();
  }

  printf("everything run just fine. Finishing Rita Environment\n");

  ritaEnvFinish(rita);

  return 0;
}
