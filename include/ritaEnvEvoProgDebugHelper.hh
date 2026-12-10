#pragma once

// Debug-only EvoProg instrumentation helpers for ritaEnv.
// bufferLength is the number of doubles available in outBuffer.
int ritaEnvGetEvoProgSnapshotArray(ritaEnvPtr self,
                                   double *outBuffer,
                                   unsigned int bufferLength);

int ritaEnvGetEvoProgTraceArray(ritaEnvPtr self,
                                double *outBuffer,
                                unsigned int bufferLength);
