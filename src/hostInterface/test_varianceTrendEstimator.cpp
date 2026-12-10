#include "doctest.h"

#include <math.h>

#include <variance.hh>

TEST_CASE("Variance trend score is neutral with insufficient samples")
{
  Variance variance;
  variance.observe(2.0);

  CHECK(variance.getTrendScore() == doctest::Approx(0.0));
}

TEST_CASE("Variance trend score maps linear trend slope to bounded score")
{
  Variance risingVariance;
  risingVariance.observe(3.0);
  risingVariance.observe(5.0);
  risingVariance.observe(7.0);
  risingVariance.observe(9.0);

  constexpr double PI = 3.14159265358979323846;
  double expected = (2.0 / PI) * atan(2.0);
  CHECK(risingVariance.getTrendScore() == doctest::Approx(expected));

  Variance fallingVariance;
  fallingVariance.observe(8.0);
  fallingVariance.observe(6.0);
  fallingVariance.observe(4.0);
  fallingVariance.observe(2.0);

  CHECK(fallingVariance.getTrendScore() == doctest::Approx(-expected));
}

TEST_CASE("Variance trend score resets with variance state")
{
  Variance variance;
  variance.observe(1.0);
  variance.observe(4.0);
  CHECK(variance.getTrendScore() > 0.0);

  variance.reset();
  CHECK(variance.getTrendScore() == doctest::Approx(0.0));
}
