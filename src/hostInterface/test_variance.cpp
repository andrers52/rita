#include "doctest.h"

#include <variance.hh>

TEST_CASE("Variance tracks readiness and latest transition window")
{
  Variance variance;

  CHECK_FALSE(variance.isReady());
  CHECK(variance.getPreviousValue() == doctest::Approx(0.0));
  CHECK(variance.getCurrentValue() == doctest::Approx(0.0));

  variance.observe(2.0);
  CHECK_FALSE(variance.isReady());
  CHECK(variance.getPreviousValue() == doctest::Approx(2.0));
  CHECK(variance.getCurrentValue() == doctest::Approx(2.0));

  variance.observe(5.0);
  CHECK(variance.isReady());
  CHECK(variance.getPreviousValue() == doctest::Approx(2.0));
  CHECK(variance.getCurrentValue() == doctest::Approx(5.0));

  variance.observe(1.0);
  CHECK(variance.getPreviousValue() == doctest::Approx(5.0));
  CHECK(variance.getCurrentValue() == doctest::Approx(1.0));
}

TEST_CASE("Variance reset clears readiness and scores")
{
  Variance variance;
  variance.observe(1.0);
  variance.observe(4.0);
  variance.setCrossIndividualScore(0.6);

  CHECK(variance.isReady());
  CHECK(variance.getTransitionScore() == doctest::Approx(1.0));
  CHECK(variance.getTrendScore() > 0.0);
  CHECK(variance.getCrossIndividualScore() == doctest::Approx(0.6));

  variance.reset();
  CHECK_FALSE(variance.isReady());
  CHECK(variance.getPreviousValue() == doctest::Approx(0.0));
  CHECK(variance.getCurrentValue() == doctest::Approx(0.0));
  CHECK(variance.getTransitionScore() == doctest::Approx(0.0));
  CHECK(variance.getTrendScore() == doctest::Approx(0.0));
  CHECK(variance.getCrossIndividualScore() == doctest::Approx(0.0));
}

TEST_CASE("Variance cross-individual score is clamped to [-1, 1]")
{
  Variance variance;

  variance.setCrossIndividualScore(3.5);
  CHECK(variance.getCrossIndividualScore() == doctest::Approx(1.0));

  variance.setCrossIndividualScore(-2.1);
  CHECK(variance.getCrossIndividualScore() == doctest::Approx(-1.0));

  variance.setCrossIndividualScore(0.25);
  CHECK(variance.getCrossIndividualScore() == doctest::Approx(0.25));
}

TEST_CASE("Variance fuzzy score combines population and trend with direction")
{
  Variance variance;
  variance.observe(1.0);
  variance.observe(3.0);
  variance.observe(5.0);
  variance.setCrossIndividualScore(0.5);

  double increaseScore = variance.getFuzzyScore(VARIANCE_OP_INCREASE, 0.1);
  double decreaseScore = variance.getFuzzyScore(VARIANCE_OP_DECREASE, 0.1);

  CHECK(increaseScore > 0.5);
  CHECK(increaseScore <= 1.0);
  CHECK(decreaseScore == doctest::Approx(0.0));
}
