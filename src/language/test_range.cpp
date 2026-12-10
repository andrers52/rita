#include "doctest.h"

#include <range.hh>

TEST_CASE("Range orders min and max") {
  Range range(5.0, 2.0);
  CHECK(range.getMinValue() == doctest::Approx(2.0));
  CHECK(range.getMaxValue() == doctest::Approx(5.0));
}

TEST_CASE("Range preserves ordered inputs") {
  Range range(1.0, 3.0);
  CHECK(range.getMinValue() == doctest::Approx(1.0));
  CHECK(range.getMaxValue() == doctest::Approx(3.0));
}
