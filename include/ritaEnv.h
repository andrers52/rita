/* **************************** RITA ENVIRONMENT ************************************* */

#pragma once

#include <definitions.hh>
#include <ritaConfig.h>
#ifdef __cplusplus
#include <memory>
#include <vector>
#include <interfaceVariable.hh>
#include <interfaceManager.hh>
#include <ffNet.hh>
#include <expressionNode.hh>
#include <clauseNode.hh>
#include <ruleNode.hh>
#include <evaluator.hh>
#include <evolver.hh>
#endif //__cplusplus
#include <stdbool.h>

/* ****************************************************************************
; Object: ritaEnv
; Description: instance of rita system. This object provides the rita interface
;              to external applications.
;**************************************************************************** */
#ifdef __cplusplus
typedef struct
{

  interfaceManagerPtr interfaceManager;
  std::unique_ptr<Evolver> evolver;
  evaluatorPtr evaluator;
  ritaEnvConfig runtimeConfig;
  std::vector<std::unique_ptr<InterfaceManager>> interfaceManagers;
  std::vector<std::unique_ptr<Evaluator>> evaluators;
#ifndef NDEBUG
  // Debug-only guard: each individual must have staged inputs before ritaEnvRun().
  std::vector<bool> debugInputStagedForRun;
#endif

} ritaEnv;
#endif //__cplusplus
#ifndef __cplusplus
struct ritaEnvS;
typedef struct ritaEnvS ritaEnv;
#endif //__cplusplus

typedef ritaEnv *ritaEnvPtr;

/* ********************** FUNCTIONS ******************** */
#ifdef __cplusplus
extern "C"
{
#endif

  ritaEnvPtr ritaEnvStart(unsigned int reasoningLevel,
                          char const *ritaProgFileName,
                          char const *ritaProgContents,
                          inputT inputType);
  ritaEnvPtr ritaEnvStartWithConfig(unsigned int reasoningLevel,
                                    char const *ritaProgFileName,
                                    char const *ritaProgContents,
                                    inputT inputType,
                                    const ritaEnvConfig *config);

  ritaEnvPtr ritaEnvStartFromFile(unsigned int reasoningLevel,
                                  char *ritaProgFileName);
  ritaEnvPtr ritaEnvStartFromFileWithConfig(unsigned int reasoningLevel,
                                            char *ritaProgFileName,
                                            const ritaEnvConfig *config);

  void ritaEnvSetEvoEngine(const char *engineName);

  void ritaEnvFinish(ritaEnvPtr self);

  int ritaEnvRun(ritaEnvPtr self);

  void ritaEnvSetNumber(ritaEnvPtr self,
                        int individualIndex,
                        double inputVariableValue,
                        const char *inputVariableName);
  void ritaEnvSetChar(ritaEnvPtr self,
                      int individualIndex,
                      char inputVariableValue,
                      const char *inputVariableName);
  void ritaEnvSetNumberArray(ritaEnvPtr self,
                             int individualIndex,
                             const double *inputVariableValue,
                             unsigned int inputValueLength,
                             const char *inputVariableName);
  void ritaEnvSetCharArray(ritaEnvPtr self,
                           int individualIndex,
                           const char *inputVariableValue,
                           unsigned int inputValueLength,
                           const char *inputVariableName);
  void ritaEnvSetAnonNumberArray(ritaEnvPtr self,
                                 int individualIndex,
                                 const double *inputVariableValue,
                                 unsigned int inputValueLength);
  void ritaEnvSetAnonCharArray(ritaEnvPtr self,
                               int individualIndex,
                               const char *inputVariableValue,
                               unsigned int inputValueLength);
  double ritaEnvGetNumber(ritaEnvPtr self,
                          int individualIndex,
                          const char *outputVariableName);
  bool ritaEnvOutputReady(ritaEnvPtr self);
  void ritaEnvGetChar(ritaEnvPtr self,
                      int individualIndex,
                      const char *outputVariableName,
                      char *outputVariableValue);
  void ritaEnvGetNumberArray(ritaEnvPtr self,
                             int individualIndex,
                             const char *outputVariableName,
                             double *outputVariableValue,
                             unsigned int outputValueLength);
  void ritaEnvGetCharArray(ritaEnvPtr self,
                           int individualIndex,
                           const char *outputVariableName,
                           char *outputVariableValue,
                           unsigned int outputValueLength);
  int ritaEnvGetOutputSize(ritaEnvPtr self);
  int ritaEnvGetPopulationSize(ritaEnvPtr self);
  int ritaEnvGetLastExecutedIndividual(ritaEnvPtr self);
  int ritaEnvGetCurrentIndividual(ritaEnvPtr self);
  const double *ritaEnvGetBestRunOutput(ritaEnvPtr self);
  double ritaEnvGetBestRunScore(ritaEnvPtr self);
  double ritaEnvGetLastRunScore(ritaEnvPtr self);
  double ritaEnvGetIndividualCredit(ritaEnvPtr self, int individualIndex);
  double ritaEnvNextGeneration(ritaEnvPtr self);

  /* Individual export/import for deployment: writes/reads the evolved
     program of one individual as a versioned text genome file. 0 on
     success, -1 on error (bad arguments, unknown individual, file or
     format problem). */
  int ritaEnvExportIndividual(ritaEnvPtr self,
                              int individualIndex,
                              const char *filePath);
  int ritaEnvImportIndividual(ritaEnvPtr self,
                              int individualIndex,
                              const char *filePath);

#ifndef NDEBUG
#include <ritaEnvEvoProgDebugHelper.hh>
#endif
#ifdef __cplusplus
}
#endif
