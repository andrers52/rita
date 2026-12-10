#pragma once

#ifndef NDEBUG

#include <cstddef>

class EvoProg;
class Instruction;

void evoProgDebugTraceSetIndividual(int individual);
void evoProgDebugTraceSetMaxEvents(unsigned int maxEvents);
void evoProgDebugTraceRecord(const EvoProg *prog,
                             const Instruction *instr,
                             int pc,
                             double input0Value,
                             double input1Value,
                             double outputValue);
int evoProgDebugTraceRead(double *outBuffer, unsigned int bufferLength);

#endif
