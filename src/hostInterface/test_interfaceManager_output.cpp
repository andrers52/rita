#include "doctest.h"

#include <interfaceManager.hh>
#include <interfaceVariable.hh>

TEST_CASE("InterfaceManager reads and writes raw output") {
  InterfaceManager manager;
  InterfaceVariable *outVar = new InterfaceVariable("out", VALUE_REAL, OUTPUT, nullptr);
  CHECK(manager.addElement(outVar));

  double outputData[1] = {2.5};
  manager.setRawOutput(outputData);

  CHECK(manager.getNumber("out") == doctest::Approx(2.5));

  double rawOut[1] = {0.0};
  manager.getRawOutput(rawOut, 1);
  CHECK(rawOut[0] == doctest::Approx(2.5));
}

TEST_CASE("InterfaceManager exposes int outputs as rounded numeric values") {
  InterfaceManager manager;
  InterfaceVariable *outVar = new InterfaceVariable("out", VALUE_INT, OUTPUT, new Range(0.0, 5.0));
  CHECK(manager.addElement(outVar));

  double outputData[1] = {2.6};
  manager.setRawOutput(outputData);

  CHECK(manager.getNumber("out") == doctest::Approx(3.0));

  double rawOut[1] = {0.0};
  manager.getRawOutput(rawOut, 1);
  CHECK(rawOut[0] == doctest::Approx(3.0));
}

TEST_CASE("InterfaceManager exposes bool outputs as zero or one") {
  InterfaceManager manager;
  InterfaceVariable *outVar = new InterfaceVariable("out", VALUE_BOOL, OUTPUT, nullptr);
  CHECK(manager.addElement(outVar));

  double outputData[1] = {0.6};
  manager.setRawOutput(outputData);
  CHECK(manager.getNumber("out") == doctest::Approx(1.0));

  outputData[0] = 0.2;
  manager.setRawOutput(outputData);
  CHECK(manager.getNumber("out") == doctest::Approx(0.0));
}
