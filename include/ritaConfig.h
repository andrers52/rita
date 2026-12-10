/*
 * C-facing Rita configuration contract.
 * Keep this header C-compatible (plain enums/structs/C-callable functions)
 * so C code and language bindings can include it directly.
 *
 * The C++ helper API lives in ritaConfig.hh and builds/sanitizes
 * these same ritaEnvConfig values.
 */
/* **************************** RITA CONFIG ************************************* */

#pragma once

#include <stdbool.h>

typedef enum
{
  RITA_ENGINE_AUTO = 0,
  RITA_ENGINE_FFNET = 1,
  RITA_ENGINE_EVOPROG = 2
} ritaEngineSelectionT;

typedef struct
{
  unsigned int inputRead;
  unsigned int memRead;
  unsigned int blackboardRead;
  unsigned int constantsRead;
  unsigned int outputWrite;
  unsigned int memWrite;
  unsigned int blackboardWrite;
} ritaEvoProgIOWeightsConfig;

typedef struct
{
  unsigned int addInstruction;
  unsigned int removeInstruction;
  unsigned int substituteInstructionByNewOne;
  unsigned int mutateInstruction;
  unsigned int reorderInstruction;
  unsigned int addMem;
  unsigned int removeMem;
} ritaEvoProgMutationWeightsConfig;

typedef struct
{
  ritaEngineSelectionT engineSelection;

  /* 0 means auto-detect/calculate default. */
  unsigned int execWorkers;
  /* 0 falls back to the compile-time ceiling. */
  unsigned int populationSize;

  bool execTimingEnabled;

  /* 0 falls back to default report cadence. */
  unsigned int execTimingEvery;

  /* 0 keeps MIN_INITIAL_NUM_INSTRUCTIONS * reasoningLevel. */
  unsigned int evoProgNumInstructions;

  bool evoProgDisableAuxBuffers;

  ritaEvoProgIOWeightsConfig evoProgIOWeights;
  ritaEvoProgMutationWeightsConfig evoProgMutationWeights;

  /* Debug trace ring buffer capacity. */
  unsigned int evoProgTraceMaxEvents;
} ritaEnvConfig;

#ifdef __cplusplus
extern "C"
{
#endif

  void ritaEnvConfigInitDefaults(ritaEnvConfig *config);
  void ritaEnvConfigLoadFromEnv(ritaEnvConfig *config);

#ifdef __cplusplus
}
#endif
