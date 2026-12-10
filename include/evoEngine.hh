/* **************************** EVOLUTION ENGINE INTERFACE ************************************* */
// Represents a single individual in a generation.

#pragma once

#include <stdio.h>

class EvoEngine
{
public:
  virtual ~EvoEngine() {}

  /* Execute the engine on input data */
  virtual void exec(EvoEngine *self, double *inputData) = 0;

  /* Get the output of the last execution */
  virtual double *getOutput() = 0;

  /* Reproduce this engine with a mate to produce a new engine */
  virtual EvoEngine *reproduce(EvoEngine *mate) = 0;

  /* Apply mutation to this engine */
  virtual void mutate() = 0;

  /* Save engine state to file */
  virtual void save(FILE *f) = 0;

  /* Load engine state from file */
  virtual void load(FILE *f) = 0;
};

/* Typedef for pointer to EvoEngine, replacing specific pointers */
typedef EvoEngine *evoEnginePtr;
