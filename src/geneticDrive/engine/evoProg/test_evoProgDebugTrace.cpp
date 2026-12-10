#include "doctest.h"

#ifndef NDEBUG
#include <evoProg.hh>
#include <evoProgDebugTrace.hh>

TEST_CASE("EvoProg debug trace records and reads events") {
  EvoProg prog(1, 1, 1);
  evoProgDebugTraceSetIndividual(0);

  Instruction *instr = prog.getInstructions()->at(0).get();
  REQUIRE(instr != nullptr);

  evoProgDebugTraceRecord(&prog, instr, 0, 1.0, 2.0, 3.0);

  double buffer[128] = {0.0};
  int written = evoProgDebugTraceRead(buffer, 128);

  CHECK(written >= 4);
  CHECK(buffer[0] == doctest::Approx(1.0));
}
#endif
