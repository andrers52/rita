#include "doctest.h"

#include <interfaceVariable.hh>
#include <range.hh>

TEST_CASE("InterfaceVariable clamps input values to range") {
  InterfaceVariable var("in", VALUE_NUMBER, INPUT, new Range(0.0, 10.0));

  var.setValue(12.0);

  CHECK(var.getValue() == doctest::Approx(10.0));
}

TEST_CASE("InterfaceVariable clamps output values into range") {
  InterfaceVariable var("out", VALUE_NUMBER, OUTPUT, new Range(0.0, 1.0));

  var.setValue(5.0);

  CHECK(var.getValue() >= 0.0);
  CHECK(var.getValue() <= 1.0);
}

TEST_CASE("InterfaceVariable soft-squashes output monotonically into range") {
  InterfaceVariable var("out", VALUE_NUMBER, OUTPUT, new Range(0.0, 1.0));

  var.setValue(-1000.0);
  const double veryLow = var.getValue();
  var.setValue(-2.0);
  const double low = var.getValue();
  var.setValue(0.5);
  const double mid = var.getValue();
  var.setValue(2.0);
  const double high = var.getValue();
  var.setValue(1000.0);
  const double veryHigh = var.getValue();

  CHECK(veryLow >= 0.0);
  CHECK(veryHigh <= 1.0);
  CHECK(veryLow < low);
  CHECK(low < mid);
  CHECK(mid < high);
  CHECK(high < veryHigh);
  CHECK(mid == doctest::Approx(0.5));
}

TEST_CASE("InterfaceVariable soft-squash respects asymmetric ranges") {
  InterfaceVariable var("out", VALUE_NUMBER, OUTPUT, new Range(-2.0, 4.0));

  var.setValue(1.0);
  CHECK(var.getValue() == doctest::Approx(1.0));

  var.setValue(1e9);
  CHECK(var.getValue() <= 4.0);
  CHECK(var.getValue() > 3.9);

  var.setValue(-1e9);
  CHECK(var.getValue() >= -2.0);
  CHECK(var.getValue() < -1.9);
}

TEST_CASE("InterfaceVariable tracks last-to-current variance transition") {
  InterfaceVariable var("v", VALUE_NUMBER, INPUT, nullptr);

  CHECK_FALSE(var.isVarianceReady());
  var.setValue(2.0);
  CHECK_FALSE(var.isVarianceReady());
  var.setValue(5.0);

  CHECK(var.isVarianceReady());
  CHECK(var.getVariancePrevious() == doctest::Approx(2.0));
  CHECK(var.getVarianceCurrent() == doctest::Approx(5.0));
  CHECK(var.getVarianceTransitionScore() == doctest::Approx(1.0));
  var.setValue(1.0);
  CHECK(var.getVariancePrevious() == doctest::Approx(5.0));
  CHECK(var.getVarianceCurrent() == doctest::Approx(1.0));
  CHECK(var.getVarianceTransitionScore() == doctest::Approx(-1.0));

  var.setCrossIndividualScore(0.7);
  CHECK(var.getCrossIndividualScore() == doctest::Approx(0.7));

  var.restartVariance();
  CHECK_FALSE(var.isVarianceReady());
  CHECK(var.getCrossIndividualScore() == doctest::Approx(0.0));
}

TEST_CASE("InterfaceVariable fills numeric arrays") {
  InterfaceVariable var("arr", VALUE_NUMBER, INPUT, nullptr, 3);
  double values[2] = {1.0, 2.0};

  var.setNumberArray(values, 2);

  CHECK(var.getNumberArray()[0] == doctest::Approx(1.0));
  CHECK(var.getNumberArray()[1] == doctest::Approx(2.0));
  CHECK(var.getNumberArray()[2] == doctest::Approx(0.0));
}

TEST_CASE("InterfaceVariable rounds int values at the interface boundary") {
  InterfaceVariable var("count", VALUE_INT, INPUT, new Range(0.0, 10.0));

  var.setValue(3.6);
  CHECK(var.getValue() == doctest::Approx(4.0));

  var.setValue(10.8);
  CHECK(var.getValue() == doctest::Approx(10.0));
}

TEST_CASE("InterfaceVariable rounds int arrays element-wise") {
  InterfaceVariable var("indices", VALUE_INT, INPUT, new Range(0.0, 5.0), 3);
  double values[3] = {0.49, 1.5, 9.0};

  var.setNumberArray(values, 3);

  CHECK(var.getNumberArray()[0] == doctest::Approx(0.0));
  CHECK(var.getNumberArray()[1] == doctest::Approx(2.0));
  CHECK(var.getNumberArray()[2] == doctest::Approx(5.0));
}

TEST_CASE("InterfaceVariable coerces bool values to zero or one") {
  InterfaceVariable var("flag", VALUE_BOOL, INPUT, nullptr);

  var.setValue(0.49);
  CHECK(var.getValue() == doctest::Approx(0.0));

  var.setValue(0.5);
  CHECK(var.getValue() == doctest::Approx(1.0));

  var.setValue(17.0);
  CHECK(var.getValue() == doctest::Approx(1.0));
}
