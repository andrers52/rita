#ifndef NDEBUG
// Debug-only EvoProg instrumentation helpers for ritaEnv.
#include <assert.h>

#include <vector>

#include <evoProg.hh>
#include <evoProgDebugTrace.hh>
#include <ritaEnv.h>

namespace
{
EvoProg *getEvoProgForIndividual(ritaEnvPtr self, int individualIndex)
{
  return dynamic_cast<EvoProg *>(self->evolver->getEngine(individualIndex));
}
} // namespace

int ritaEnvGetEvoProgSnapshotArray(ritaEnvPtr self,
                                   double *outBuffer,
                                   unsigned int bufferLength) {
  if (self == NULL || outBuffer == NULL || bufferLength == 0) {
    return 0;
  }

  int population = self->evolver->getPopulationSize();
  int activeIndividual = self->evolver->getLastExecutedIndividual();
  if (activeIndividual < 0)
  {
    activeIndividual = self->evolver->getCurrentIndividual();
  }
  if (activeIndividual < 0 || activeIndividual >= population) {
    return 0;
  }

  EvoProg *activeProg = getEvoProgForIndividual(self, activeIndividual);
  if (activeProg == nullptr) {
    return 0;
  }

  size_t inputSize = activeProg->getInputSize();
  size_t memSize = activeProg->getMemSize();
  size_t blackboardSize = EvoProg::getBlackboardSize();
  size_t constantsSize = EvoProg::getConstantsSize();
  size_t outputSize = activeProg->getOutputSize();

  size_t required = 9;
  for (int i = 0; i < population; ++i) {
    EvoProg *prog = getEvoProgForIndividual(self, i);
    if (prog == nullptr) {
      return 0;
    }
    required += 1 + prog->getInstructionCount();
  }
  required += inputSize + memSize + blackboardSize + constantsSize + outputSize;

  if (bufferLength < required) {
    return 0;
  }

  size_t cursor = 0;
  outBuffer[cursor++] = 1.0;
  outBuffer[cursor++] = static_cast<double>(population);
  outBuffer[cursor++] = static_cast<double>(self->evolver->getGeneration());
  outBuffer[cursor++] = static_cast<double>(activeIndividual);
  outBuffer[cursor++] = static_cast<double>(inputSize);
  outBuffer[cursor++] = static_cast<double>(blackboardSize);
  outBuffer[cursor++] = static_cast<double>(constantsSize);
  outBuffer[cursor++] = static_cast<double>(memSize);
  outBuffer[cursor++] = static_cast<double>(outputSize);

  for (int i = 0; i < population; ++i) {
    EvoProg *prog = getEvoProgForIndividual(self, i);
    size_t instructionCount = prog->getInstructionCount();
    outBuffer[cursor++] = static_cast<double>(instructionCount);
    if (instructionCount == 0) {
      continue;
    }
    std::vector<int> types(instructionCount, -1);
    prog->copyInstructionTypes(types.data(), instructionCount);
    for (size_t idx = 0; idx < instructionCount; ++idx) {
      outBuffer[cursor++] = static_cast<double>(types[idx]);
    }
  }

  if (inputSize > 0) {
    activeProg->copyInput(outBuffer + cursor, inputSize);
    cursor += inputSize;
  }
  if (memSize > 0) {
    activeProg->copyMem(outBuffer + cursor, memSize);
    cursor += memSize;
  }
  if (blackboardSize > 0) {
    EvoProg::copyBlackboard(outBuffer + cursor, blackboardSize);
    cursor += blackboardSize;
  }
  if (constantsSize > 0) {
    EvoProg::copyConstants(outBuffer + cursor, constantsSize);
    cursor += constantsSize;
  }
  if (outputSize > 0) {
    activeProg->copyOutput(outBuffer + cursor, outputSize);
    cursor += outputSize;
  }

  if (cursor != required) {
    return 0;
  }
  return static_cast<int>(cursor);
}

int ritaEnvGetEvoProgTraceArray(ritaEnvPtr self,
                                double *outBuffer,
                                unsigned int bufferLength) {
  assert(self != NULL && "ritaEnvGetEvoProgTraceArray: self must not be null");
  assert(outBuffer != NULL && "ritaEnvGetEvoProgTraceArray: outBuffer must not be null");
  assert(bufferLength > 0 && "ritaEnvGetEvoProgTraceArray: bufferLength too small");

  return evoProgDebugTraceRead(outBuffer, bufferLength);
}
#endif
