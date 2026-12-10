#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <numeric>
#include <random>
#include <type_traits>
#include <vector>

class WeighedRandomSelection
{
public:
  template <typename WeightContainer>
  static size_t pickIndex(const WeightContainer &weights)
  {
    return pickIndex(weights, [](size_t) { return false; });
  }

  template <typename WeightContainer>
  static size_t pickIndexUsingRand(const WeightContainer &weights)
  {
    return pickIndexUsingRand(weights, [](size_t) { return false; });
  }

  template <typename WeightContainer, typename ExcludedPredicate>
  static size_t pickIndex(const WeightContainer &weights,
                          ExcludedPredicate isExcluded)
  {
    std::vector<double> normalizedWeights;
    std::vector<size_t> candidateIndices;
    normalizedWeights.reserve(weights.size());
    candidateIndices.reserve(weights.size());

    for (size_t index = 0; index < weights.size(); index++)
    {
      if (isExcluded(index))
      {
        continue;
      }

      candidateIndices.push_back(index);
      normalizedWeights.push_back(normalizeWeight(weights[index]));
    }

    assert(!candidateIndices.empty());
    if (candidateIndices.empty())
    {
      return 0;
    }

    bool hasPositiveWeight = std::any_of(normalizedWeights.begin(),
                                         normalizedWeights.end(),
                                         [](double weight)
                                         { return weight > 0.0; });

    if (!hasPositiveWeight)
    {
      return candidateIndices[pickUniformIndex(candidateIndices.size())];
    }

    std::discrete_distribution<size_t> dist(normalizedWeights.begin(),
                                            normalizedWeights.end());
    return candidateIndices[dist(engine())];
  }

  template <typename WeightContainer, typename ExcludedPredicate>
  static size_t pickIndexUsingRand(const WeightContainer &weights,
                                   ExcludedPredicate isExcluded)
  {
    std::vector<size_t> candidateIndices;
    candidateIndices.reserve(weights.size());
    for (size_t index = 0; index < weights.size(); index++)
    {
      if (!isExcluded(index))
      {
        candidateIndices.push_back(index);
      }
    }

    assert(!candidateIndices.empty());
    if (candidateIndices.empty())
    {
      return 0;
    }

    using WeightT = typename WeightContainer::value_type;
    if constexpr (std::is_integral_v<WeightT>)
    {
      unsigned long long totalWeight = 0;
      for (size_t index : candidateIndices)
      {
        WeightT weight = weights[index];
        if (weight > 0)
        {
          totalWeight += static_cast<unsigned long long>(weight);
        }
      }

      if (totalWeight == 0)
      {
        return candidateIndices[rand() % candidateIndices.size()];
      }

      unsigned long long draw = static_cast<unsigned long long>(rand()) % totalWeight;
      for (size_t index : candidateIndices)
      {
        WeightT weight = weights[index];
        if (weight <= 0)
        {
          continue;
        }

        unsigned long long currentWeight = static_cast<unsigned long long>(weight);
        if (draw < currentWeight)
        {
          return index;
        }
        draw -= currentWeight;
      }
    }
    else
    {
      double totalWeight = 0.0;
      for (size_t index : candidateIndices)
      {
        double weight = normalizeWeight(weights[index]);
        totalWeight += weight;
      }

      if (totalWeight <= 0.0)
      {
        return candidateIndices[rand() % candidateIndices.size()];
      }

      double draw =
          (static_cast<double>(rand()) / (static_cast<double>(RAND_MAX) + 1.0)) *
          totalWeight;
      double cumulativeWeight = 0.0;
      size_t lastCandidate = candidateIndices.back();
      for (size_t index : candidateIndices)
      {
        cumulativeWeight += normalizeWeight(weights[index]);
        lastCandidate = index;
        if (draw <= cumulativeWeight)
        {
          return index;
        }
      }
      return lastCandidate;
    }

    return candidateIndices.back();
  }

private:
  template <typename WeightT>
  static double normalizeWeight(WeightT weight)
  {
    static_assert(std::is_arithmetic_v<WeightT>,
                  "Weights must be arithmetic.");
    double asDouble = static_cast<double>(weight);
    return asDouble > 0.0 ? asDouble : 0.0;
  }

  static size_t pickUniformIndex(size_t count)
  {
    assert(count > 0);
    std::uniform_int_distribution<size_t> dist(0, count - 1);
    return dist(engine());
  }

  static std::mt19937 &engine()
  {
    static thread_local std::mt19937 gen{std::random_device{}()};
    return gen;
  }
};
