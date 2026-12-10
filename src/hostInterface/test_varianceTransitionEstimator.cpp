#include "doctest.h"

#include <variance.hh>

TEST_CASE("Variance transition score tracks direction")
{
  Variance increasingVariance;
  increasingVariance.observe(2.0);
  increasingVariance.observe(5.0);
  CHECK(increasingVariance.getTransitionScore() == doctest::Approx(1.0));

  Variance flatVariance;
  flatVariance.observe(3.0);
  flatVariance.observe(3.0);
  CHECK(flatVariance.getTransitionScore() == doctest::Approx(0.0));

  Variance decreasingVariance;
  decreasingVariance.observe(5.0);
  decreasingVariance.observe(2.0);
  CHECK(decreasingVariance.getTransitionScore() == doctest::Approx(-1.0));
}

TEST_CASE("Variance transition matches variance operators")
{
  Variance increasingVariance;
  increasingVariance.observe(2.0);
  increasingVariance.observe(5.0);
  CHECK(increasingVariance.matchesOperation(VARIANCE_OP_INCREASE));
  CHECK_FALSE(increasingVariance.matchesOperation(VARIANCE_OP_DECREASE));

  Variance flatVariance;
  flatVariance.observe(3.0);
  flatVariance.observe(3.0);
  CHECK_FALSE(flatVariance.matchesOperation(VARIANCE_OP_INCREASE));
  CHECK_FALSE(flatVariance.matchesOperation(VARIANCE_OP_DECREASE));
  CHECK(flatVariance.matchesOperation(VARIANCE_NOP));

  Variance decreasingVariance;
  decreasingVariance.observe(5.0);
  decreasingVariance.observe(2.0);
  CHECK_FALSE(decreasingVariance.matchesOperation(VARIANCE_OP_INCREASE));
  CHECK(decreasingVariance.matchesOperation(VARIANCE_OP_DECREASE));
  CHECK(decreasingVariance.matchesOperation(VARIANCE_NOP));
}

TEST_CASE("Variance transition handles tiny signed deltas")
{
  Variance tinyIncreaseVariance;
  tinyIncreaseVariance.observe(1.0);
  tinyIncreaseVariance.observe(1.0000001);
  CHECK(tinyIncreaseVariance.getTransitionScore() == doctest::Approx(1.0));

  Variance tinyDecreaseVariance;
  tinyDecreaseVariance.observe(1.0);
  tinyDecreaseVariance.observe(0.9999999);
  CHECK(tinyDecreaseVariance.getTransitionScore() == doctest::Approx(-1.0));
}
