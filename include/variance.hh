/* **************************** VARIANCE ********************************* */

#pragma once

#include <langDefs.hh>

/* ****************************************************************************
; Object: variance
; Description: stores variance history for one scalar signal and provides
;              transition and trend scores used by variance operators.
;**************************************************************************** */
class Variance
{
public:
  Variance();

  void reset();
  void observe(double value);

  bool isReady() const;
  double getPreviousValue() const;
  double getCurrentValue() const;

  // Transition score from latest previous/current window:
  // +1 increase, 0 flat, -1 decrease.
  double getTransitionScore() const;
  bool matchesOperation(varianceOPT operation) const;

  // Trend score from full observed history, bounded to [-1, 1].
  double getTrendScore() const;
  // Combined fuzzy score: population-relative score (primary) and trend score
  // (secondary weighted term), adjusted by operation direction and clamped to
  // reward-only range [0, 1].
  double getFuzzyScore(varianceOPT operation,
                       double trendWeight) const;

  double getCrossIndividualScore() const;
  void setCrossIndividualScore(double score);

private:
  struct RegressionSums
  {
    unsigned int sampleCount;
    double sumX;
    double sumY;
    double sumXX;
    double sumYY;
    double sumXY;
  };

  enum class State
  {
    Empty,
    Seeded,
    Ready
  };

  double previousValue;
  double currentValue;
  double crossIndividualScore;
  RegressionSums regressionSums;
  State state;

  static double estimateTransitionScore(double previousValue,
                                        double currentValue);
  static double computeLinearRegressionSlope(const RegressionSums &sums);
  static double normalizeSlopeToTrendScore(double slope);
};
