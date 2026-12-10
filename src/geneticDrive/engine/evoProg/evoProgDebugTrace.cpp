#ifndef NDEBUG

#include <assert.h>
#include <stdlib.h>

#include <algorithm>
#include <mutex>
#include <vector>

#include <evoProg.hh>
#include <evoProgDebugTrace.hh>
#include <instruction.hh>
#include <ritaConfig.hh>

namespace {
constexpr int kTraceVersion = 1;
constexpr int kTraceHeaderSize = 4;
constexpr int kTraceFieldsPerEvent = 12;
constexpr size_t kDefaultTraceCapacity = 50000;

struct EvoProgTraceEvent {
  int individual = -1;
  int pc = 0;
  int instructionType = 0;
  int input0Buffer = -1;
  int input0Pos = 0;
  double input0Value = 0.0;
  int input1Buffer = -1;
  int input1Pos = 0;
  double input1Value = 0.0;
  int outputBuffer = -1;
  int outputPos = 0;
  double outputValue = 0.0;
};

std::vector<EvoProgTraceEvent> g_traceBuffer;
size_t g_traceCapacity = 0;
size_t g_traceHead = 0;
size_t g_traceCount = 0;
size_t g_traceDropped = 0;
size_t g_traceConfiguredCapacity = 0;
thread_local int g_currentIndividual = -1;
std::mutex g_traceMutex;

size_t readTraceCapacity() {
  if (g_traceConfiguredCapacity > 0) {
    return g_traceConfiguredCapacity;
  }

  ritaEnvConfig config = RitaConfig::fromEnvironment();
  if (config.evoProgTraceMaxEvents > 0) {
    return (size_t)config.evoProgTraceMaxEvents;
  }
  return kDefaultTraceCapacity;
}

void ensureTraceBuffer() {
  if (!g_traceBuffer.empty()) {
    return;
  }
  g_traceCapacity = readTraceCapacity();
  g_traceBuffer.resize(g_traceCapacity);
}

void pushTraceEvent(const EvoProgTraceEvent &event) {
  std::lock_guard<std::mutex> lock(g_traceMutex);
  ensureTraceBuffer();
  g_traceBuffer[g_traceHead] = event;
  g_traceHead = (g_traceHead + 1) % g_traceCapacity;
  if (g_traceCount < g_traceCapacity) {
    g_traceCount++;
  } else {
    g_traceDropped++;
  }
}

size_t getOldestIndex() {
  if (g_traceCount == 0) {
    return g_traceHead;
  }
  return (g_traceHead + g_traceCapacity - g_traceCount) % g_traceCapacity;
}
} // namespace

void evoProgDebugTraceSetIndividual(int individual) {
  g_currentIndividual = individual;
}

void evoProgDebugTraceSetMaxEvents(unsigned int maxEvents) {
  std::lock_guard<std::mutex> lock(g_traceMutex);
  if (maxEvents == 0) {
    g_traceConfiguredCapacity = 0;
  } else {
    g_traceConfiguredCapacity = (size_t)maxEvents;
  }

  g_traceBuffer.clear();
  g_traceCapacity = 0;
  g_traceHead = 0;
  g_traceCount = 0;
  g_traceDropped = 0;
}

void evoProgDebugTraceRecord(const EvoProg *prog,
                             const Instruction *instr,
                             int pc,
                             double input0Value,
                             double input1Value,
                             double outputValue) {
  assert(prog != nullptr && "evoProgDebugTraceRecord: prog must not be null");
  assert(instr != nullptr && "evoProgDebugTraceRecord: instr must not be null");
  assert(g_currentIndividual >= 0 &&
         "evoProgDebugTraceRecord: individual not set");

  EvoProgTraceEvent event;
  event.individual = g_currentIndividual;
  event.pc = pc;
  event.instructionType = static_cast<int>(instr->getInstructionType());
  event.input0Buffer = prog->debugGetInputArrayIndex(instr->getInputArray0());
  event.input0Pos = static_cast<int>(instr->getInputArray0Pos());
  event.input0Value = input0Value;
  event.input1Buffer = prog->debugGetInputArrayIndex(instr->getInputArray1());
  event.input1Pos = static_cast<int>(instr->getInputArray1Pos());
  event.input1Value = input1Value;
  event.outputBuffer = prog->debugGetOutputArrayIndex(instr->getOutputArray());
  event.outputPos = static_cast<int>(instr->getOutputArrayPos());
  event.outputValue = outputValue;

  assert(event.input0Buffer >= 0 &&
         "evoProgDebugTraceRecord: invalid input0 buffer");
  assert(event.input1Buffer >= 0 &&
         "evoProgDebugTraceRecord: invalid input1 buffer");
  assert(event.outputBuffer >= 0 &&
         "evoProgDebugTraceRecord: invalid output buffer");

  pushTraceEvent(event);
}

int evoProgDebugTraceRead(double *outBuffer, unsigned int bufferLength) {
  assert(outBuffer != nullptr && "evoProgDebugTraceRead: outBuffer must not be null");
  assert(bufferLength >= kTraceHeaderSize &&
         "evoProgDebugTraceRead: bufferLength too small");
  std::lock_guard<std::mutex> lock(g_traceMutex);

  const size_t maxEvents =
      (bufferLength - kTraceHeaderSize) / kTraceFieldsPerEvent;
  const size_t eventsToWrite = std::min(g_traceCount, maxEvents);

  outBuffer[0] = static_cast<double>(kTraceVersion);
  outBuffer[1] = static_cast<double>(eventsToWrite);
  outBuffer[2] = static_cast<double>(kTraceFieldsPerEvent);
  outBuffer[3] = static_cast<double>(g_traceDropped);

  size_t cursor = kTraceHeaderSize;
  size_t index = getOldestIndex();
  for (size_t i = 0; i < eventsToWrite; ++i) {
    const EvoProgTraceEvent &event = g_traceBuffer[index];
    outBuffer[cursor++] = static_cast<double>(event.individual);
    outBuffer[cursor++] = static_cast<double>(event.pc);
    outBuffer[cursor++] = static_cast<double>(event.instructionType);
    outBuffer[cursor++] = static_cast<double>(event.input0Buffer);
    outBuffer[cursor++] = static_cast<double>(event.input0Pos);
    outBuffer[cursor++] = event.input0Value;
    outBuffer[cursor++] = static_cast<double>(event.input1Buffer);
    outBuffer[cursor++] = static_cast<double>(event.input1Pos);
    outBuffer[cursor++] = event.input1Value;
    outBuffer[cursor++] = static_cast<double>(event.outputBuffer);
    outBuffer[cursor++] = static_cast<double>(event.outputPos);
    outBuffer[cursor++] = event.outputValue;

    index = (index + 1) % g_traceCapacity;
  }

  g_traceCount -= eventsToWrite;
  if (g_traceCount == 0) {
    g_traceHead = index;
    g_traceDropped = 0;
  }

  return static_cast<int>(cursor);
}
#endif
