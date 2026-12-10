#include "doctest.h"

#include <array>
#include <cstdlib>
#include <vector>

#include <weighedRandomSelection.hh>

namespace
{
int findBurnCountForNextRandModulo(int modulo, int expectedValue)
{
  srand(0);
  for (int burnCount = 0; burnCount < 2000000; ++burnCount)
  {
    if ((rand() % modulo) == expectedValue)
    {
      return burnCount;
    }
  }
  return -1;
}

void resetRandAndBurn(int burnCount)
{
  srand(0);
  for (int i = 0; i < burnCount; ++i)
  {
    (void)rand();
  }
}
} // namespace

TEST_CASE("WeighedRandomSelection discrete picker ignores zero weights")
{
  const std::array<double, 3> weights = {0.0, 5.0, 0.0};

  for (int attempt = 0; attempt < 64; ++attempt)
  {
    CHECK(WeighedRandomSelection::pickIndex(weights) == 1);
  }
}

TEST_CASE("WeighedRandomSelection discrete picker respects exclusions")
{
  const std::array<double, 3> weights = {3.0, 7.0, 0.0};

  for (int attempt = 0; attempt < 64; ++attempt)
  {
    size_t index = WeighedRandomSelection::pickIndex(
        weights,
        [](size_t currentIndex)
        {
          return currentIndex == 1;
        });
    CHECK(index == 0);
  }
}

TEST_CASE("WeighedRandomSelection rand picker matches legacy integral weighted draw")
{
  const std::array<size_t, 3> weights = {1, 4, 2};
  const int totalWeight = 7;
  const int burnCount = findBurnCountForNextRandModulo(totalWeight, 5);
  REQUIRE(burnCount >= 0);

  resetRandAndBurn(burnCount);
  CHECK((rand() % totalWeight) == 5);

  resetRandAndBurn(burnCount);
  CHECK(WeighedRandomSelection::pickIndexUsingRand(weights) == 2);
}

TEST_CASE("WeighedRandomSelection rand picker falls back to uniform among non-excluded candidates")
{
  const std::vector<double> weights = {0.0, 0.0, 0.0};
  const int burnCount = findBurnCountForNextRandModulo(2, 1);
  REQUIRE(burnCount >= 0);

  resetRandAndBurn(burnCount);
  CHECK((rand() % 2) == 1);

  resetRandAndBurn(burnCount);
  size_t index = WeighedRandomSelection::pickIndexUsingRand(
      weights,
      [](size_t currentIndex)
      {
        return currentIndex == 1;
      });
  CHECK(index == 2);
}
