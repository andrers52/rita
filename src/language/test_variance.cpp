#include "doctest.h"

#include <clauseNode.hh>
#include <interfaceVariable.hh>

TEST_CASE("Variance operator maps last-to-current direction") {
  InterfaceVariable value("result", VALUE_NUMBER, INPUT, nullptr);
  ClauseNode increaseNode;
  ClauseNode decreaseNode;

  increaseNode.startVariance(VARIANCE_OP_INCREASE, &value);
  decreaseNode.startVariance(VARIANCE_OP_DECREASE, &value);

  value.setValue(2.0);  // seed
  value.setValue(8.0);  // up
  value.setCrossIndividualScore(1.0);

  CHECK(increaseNode.fuzzyLogicRun() == doctest::Approx(1.0));
  CHECK(decreaseNode.fuzzyLogicRun() == doctest::Approx(0.0));

  value.restartVariance();
  value.setValue(8.0);  // seed
  value.setValue(8.0);  // flat
  value.setCrossIndividualScore(0.0);
  CHECK(increaseNode.fuzzyLogicRun() == doctest::Approx(0.0));
  CHECK(decreaseNode.fuzzyLogicRun() == doctest::Approx(0.0));

  value.restartVariance();
  value.setValue(8.0);  // seed
  value.setValue(5.0);  // down
  value.setCrossIndividualScore(-1.0);
  CHECK(increaseNode.fuzzyLogicRun() == doctest::Approx(0.0));
  CHECK(decreaseNode.fuzzyLogicRun() == doctest::Approx(1.0));
}

TEST_CASE("Variance operator is neutral until there is history") {
  InterfaceVariable value("result", VALUE_NUMBER, INPUT, nullptr);
  ClauseNode increaseNode;

  increaseNode.startVariance(VARIANCE_OP_INCREASE, &value);
  CHECK(increaseNode.fuzzyLogicRun() == doctest::Approx(0.0));
  value.setValue(4.2);

  CHECK(increaseNode.fuzzyLogicRun() == doctest::Approx(0.0));
}

TEST_CASE("Variance transition resets per generation") {
  InterfaceVariable value("result", VALUE_NUMBER, INPUT, nullptr);
  ClauseNode increaseNode;

  increaseNode.startVariance(VARIANCE_OP_INCREASE, &value);
  value.setValue(1.0);
  value.setValue(3.0);
  value.setCrossIndividualScore(1.0);
  CHECK(increaseNode.fuzzyLogicRun() == doctest::Approx(1.0));

  value.restartVariance();
  value.setValue(2.0);

  CHECK(increaseNode.fuzzyLogicRun() == doctest::Approx(0.0));
}

TEST_CASE("Variance fuzzy follows population relative score when aligned") {
  InterfaceVariable value("result", VALUE_NUMBER, INPUT, nullptr);
  ClauseNode increaseNode;
  ClauseNode decreaseNode;

  increaseNode.startVariance(VARIANCE_OP_INCREASE, &value);
  decreaseNode.startVariance(VARIANCE_OP_DECREASE, &value);

  value.setValue(4.0);   // seed
  value.setValue(4.0);   // local direction is ignored
  value.setCrossIndividualScore(1.0);  // top-ranked in population

  CHECK(increaseNode.fuzzyLogicRun() == doctest::Approx(1.0));
  CHECK(decreaseNode.fuzzyLogicRun() == doctest::Approx(0.0));
}

TEST_CASE("Variance fuzzy uses trend as secondary when population score ties") {
  InterfaceVariable value("result", VALUE_NUMBER, INPUT, nullptr);
  ClauseNode increaseNode;
  ClauseNode decreaseNode;

  increaseNode.startVariance(VARIANCE_OP_INCREASE, &value);
  decreaseNode.startVariance(VARIANCE_OP_DECREASE, &value);

  value.setValue(1.0);
  value.setValue(4.0);
  value.setValue(4.0);  // local history contributes as a small secondary term
  value.setCrossIndividualScore(0.0);

  CHECK(increaseNode.fuzzyLogicRun() > 0.0);
  CHECK(increaseNode.fuzzyLogicRun() < 0.1);
  CHECK(decreaseNode.fuzzyLogicRun() == doctest::Approx(0.0));
}
