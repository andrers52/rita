#include <math.h>

#include <variance.hh>

Variance::Variance()
{
  this->reset();
}

void Variance::reset()
{
  this->previousValue = 0.0;
  this->currentValue = 0.0;
  this->crossIndividualScore = 0.0;
  this->regressionSums = {0, 0.0, 0.0, 0.0, 0.0, 0.0};
  this->state = State::Empty;
}

void Variance::observe(double value)
{
  // Online accumulation for trend score.
  this->regressionSums.sampleCount++;
  double x = (double)this->regressionSums.sampleCount;
  this->regressionSums.sumX += x;
  this->regressionSums.sumY += value;
  this->regressionSums.sumXX += (x * x);
  this->regressionSums.sumYY += (value * value);
  this->regressionSums.sumXY += (x * value);

  if (this->state == State::Empty)
  {
    this->previousValue = value;
    this->currentValue = value;
    this->state = State::Seeded;
    return;
  }

  this->previousValue = this->currentValue;
  this->currentValue = value;
  this->state = State::Ready;
}

bool Variance::isReady() const
{
  return this->state == State::Ready;
}

double Variance::getPreviousValue() const
{
  return this->previousValue;
}

double Variance::getCurrentValue() const
{
  return this->currentValue;
}

double Variance::getTransitionScore() const
{
  return estimateTransitionScore(this->previousValue, this->currentValue);
}

bool Variance::matchesOperation(varianceOPT operation) const
{
  double transitionScore = this->getTransitionScore();
  if (operation == VARIANCE_OP_INCREASE)
    return transitionScore > 0.0;
  if (operation == VARIANCE_OP_DECREASE)
    return transitionScore < 0.0;
  return true;
}

double Variance::getTrendScore() const
{
  return normalizeSlopeToTrendScore(computeLinearRegressionSlope(this->regressionSums));
}

double Variance::getFuzzyScore(varianceOPT operation,
                               double trendWeight) const
{
  double populationRelativeScore = this->crossIndividualScore;
  double trendScore = this->getTrendScore();

  if (operation == VARIANCE_OP_DECREASE)
  {
    populationRelativeScore *= -1.0;
    trendScore *= -1.0;
  }

  double combinedScore = populationRelativeScore + (trendWeight * trendScore);
  if (combinedScore > 1.0)
    combinedScore = 1.0;
  if (combinedScore < -1.0)
    combinedScore = -1.0;

  // Reward-only semantics: variance rules may decline to reward, but do not
  // apply negative credit.
  if (combinedScore < 0.0)
    combinedScore = 0.0;
  return combinedScore;
}

double Variance::getCrossIndividualScore() const
{
  return this->crossIndividualScore;
}

void Variance::setCrossIndividualScore(double score)
{
  if (score > 1.0)
    score = 1.0;
  if (score < -1.0)
    score = -1.0;
  this->crossIndividualScore = score;
}

double Variance::estimateTransitionScore(double previousValue,
                                         double currentValue)
{
  if (currentValue > previousValue)
    return 1.0;
  if (currentValue < previousValue)
    return -1.0;
  return 0.0;
}

double Variance::computeLinearRegressionSlope(const RegressionSums &sums)
{
  if (sums.sampleCount < 2)
    return 0.0;

  double n = (double)sums.sampleCount;
  double numerator = (n * sums.sumXY) - (sums.sumX * sums.sumY);
  double denominator = (n * sums.sumXX) - (sums.sumX * sums.sumX);
  if (denominator <= 0.0)
    return 0.0;

  return numerator / denominator;
}

double Variance::normalizeSlopeToTrendScore(double slope)
{
  constexpr double PI = 3.14159265358979323846;
  double normalized = (2.0 / PI) * atan(slope);
  if (normalized > 1.0)
    normalized = 1.0;
  if (normalized < -1.0)
    normalized = -1.0;
  return normalized;
}
