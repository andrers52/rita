#include <memory.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <cmath>
#include <memory>

#include <definitions.hh>
#include <range.hh>
#include <interfaceVariable.hh>

/* ****************************************************************************
; function: interfaceVariableStart
; Description: interface element constructor
; *****************************************************************************/
InterfaceVariable::InterfaceVariable(
    const string name,
    interfaceValueTypeT valueType,
    interfaceIOTypeT interfaceType,
    std::unique_ptr<Range> rangeP,
    size_t arrayLength) : name(name), rangeP(std::move(rangeP))
{

  this->interfaceType = interfaceType;
  this->valueType = valueType;
  this->isArrayValue = arrayLength > 0;
  this->arrayLength = this->isArrayValue ? arrayLength : 0;

  /* config value */
  this->value = 0.0;
  this->charValue = '\0';
  this->variance.reset();

  if (this->isArrayValue)
  {
    if (this->valueType == VALUE_REAL ||
        this->valueType == VALUE_INT ||
        this->valueType == VALUE_BOOL)
      this->numberArray.assign(this->arrayLength, 0.0);
    else
      this->charArray.assign(this->arrayLength, '\0');
  }
}

/* ****************************************************************************
; function: interfaceVariableStart
; Description: compatibility constructor for raw range ownership transfer
; *****************************************************************************/
InterfaceVariable::InterfaceVariable(
    const string name,
    interfaceValueTypeT valueType,
    interfaceIOTypeT interfaceType,
    Range *rangeP,
    size_t arrayLength)
    : InterfaceVariable(name,
                        valueType,
                        interfaceType,
                        std::unique_ptr<Range>(rangeP),
                        arrayLength)
{
}

/* ****************************************************************************
; function: interfaceVariableFinish
; Description: interface element destructor
; *****************************************************************************/
InterfaceVariable::~InterfaceVariable()
{
}

/* ****************************************************************************
; function: this->
; Description: check if interface element is of type ranged
; *****************************************************************************/
bool InterfaceVariable::isRanged() const
{
  return (this->rangeP != nullptr);
}

double InterfaceVariable::getRangeMin() const
{
  return this->rangeP ? this->rangeP->getMinValue() : 0.0;
}

double InterfaceVariable::getRangeMax() const
{
  return this->rangeP ? this->rangeP->getMaxValue() : 0.0;
}

bool InterfaceVariable::isVarianceReady() const
{
  return this->variance.isReady();
}

double InterfaceVariable::getVariancePrevious() const
{
  return this->variance.getPreviousValue();
}

double InterfaceVariable::getVarianceCurrent() const
{
  return this->variance.getCurrentValue();
}

double InterfaceVariable::getVarianceTransitionScore() const
{
  return this->variance.getTransitionScore();
}

bool InterfaceVariable::matchesVarianceOperation(varianceOPT operation) const
{
  return this->variance.matchesOperation(operation);
}

double InterfaceVariable::getVarianceTrendScore() const
{
  return this->variance.getTrendScore();
}

double InterfaceVariable::getVarianceFuzzyScore(varianceOPT operation,
                                                double trendWeight) const
{
  return this->variance.getFuzzyScore(operation, trendWeight);
}

double InterfaceVariable::getCrossIndividualScore() const
{
  return this->variance.getCrossIndividualScore();
}

void InterfaceVariable::setCrossIndividualScore(double score)
{
  this->variance.setCrossIndividualScore(score);
}

bool InterfaceVariable::isArray() const
{
  return this->isArrayValue;
}

size_t InterfaceVariable::getArrayLength() const
{
  return this->arrayLength;
}

size_t InterfaceVariable::getElementCount() const
{
  return this->isArrayValue ? this->arrayLength : 1;
}

interfaceValueTypeT InterfaceVariable::getValueType() const
{
  return this->valueType;
}

/* ****************************************************************************
; function: getName
; Description: get interface element name
; *****************************************************************************/
string InterfaceVariable::getName()
{
  return this->name;
}

/* ****************************************************************************
; function: getValue
; Description: get interface element value (numeric view)
; *****************************************************************************/
double InterfaceVariable::getValue()
{
  return getNumericValueAt(0);
}

double InterfaceVariable::getNumericValueAt(size_t index) const
{
  if (this->isArrayValue)
    return this->numberArray[index];
  return this->value;
}

char InterfaceVariable::getCharValue() const
{
  return this->charValue;
}

const vector<double> &InterfaceVariable::getNumberArray() const
{
  return this->numberArray;
}

const vector<char> &InterfaceVariable::getCharArray() const
{
  return this->charArray;
}

/* ****************************************************************************
; function: getType
; Description: get interface element type
; *****************************************************************************/
interfaceIOTypeT InterfaceVariable::getType()
{
  return this->interfaceType;
}
/* ****************************************************************************
; function: restartVariance
; Description: interface element variance range reinitialization
; *****************************************************************************/
void InterfaceVariable::restartVariance()
{
  this->variance.reset();
}

double InterfaceVariable::clampToRange(double valueToClamp) const
{
  if (!this->isRanged())
    return valueToClamp;

  double min = this->rangeP->getMinValue();
  double max = this->rangeP->getMaxValue();

  if (this->interfaceType == OUTPUT)
  {
    if (max <= min)
      return min;

    /* ***************************************** */
    /* soft monotonic squash (no folding):       */
    /*                                           */
    /* x in (-inf, +inf) -> tanh(z) in (-1, +1) */
    /* then remap to [min, max]                 */
    /*                                           */
    /* output                                   */
    /* max |                    _________        */
    /*     |                 __/                 */
    /*     |               _/                    */
    /* mid |------------__*-------------------   */
    /*     |         __/                         */
    /*     |      __/                            */
    /* min |_____/                               */
    /*      --------------------------------->   */
    /*              raw output value             */
    /* ***************************************** */
    // Soft monotonic squash for outputs:
    // 1) center = midpoint of the allowed range.
    // 2) halfRange = half span of the allowed range.
    // 3) normalized = distance from center measured in half-ranges.
    // 4) tanh(normalized) maps any real input to (-1, 1) monotonically.
    // 5) Re-scale back to [min, max]:
    //    result = center + halfRange * tanh(normalized).
    // This keeps values bounded and ordered while avoiding periodic folding.
    const double center = (min + max) * 0.5;
    const double halfRange = (max - min) * 0.5;
    const double normalized = (valueToClamp - center) / halfRange;
    const double squashed =
        center + (halfRange * std::tanh(normalized));

    // Numerical safety in case of platform edge effects.
    if (!std::isfinite(squashed))
      return center;
    if (squashed > max)
      return max;
    if (squashed < min)
      return min;
    return squashed;
  }

  if ((valueToClamp <= max) && (valueToClamp >= min))
    return valueToClamp;

  if (valueToClamp > max)
    return max;
  if (valueToClamp < min)
    return min;
  return valueToClamp;
}

bool InterfaceVariable::isNumericType() const
{
  return this->valueType == VALUE_REAL ||
         this->valueType == VALUE_INT ||
         this->valueType == VALUE_BOOL;
}

double InterfaceVariable::coerceNumericValue(double valueToCoerce) const
{
  double coercedValue = clampToRange(valueToCoerce);
  if (this->valueType == VALUE_BOOL)
    return coercedValue >= 0.5 ? 1.0 : 0.0;
  if (this->valueType == VALUE_INT)
    coercedValue = std::round(coercedValue);
  return coercedValue;
}

void InterfaceVariable::updateVarianceRange(double valueToSet)
{
  this->variance.observe(valueToSet);
}

/* ****************************************************************************
; function: setValue
; Description: define interface element value (numeric view)
; *****************************************************************************/
void InterfaceVariable::setValue(double valueToSet)
{
  setNumericValueAt(0, valueToSet);
}

void InterfaceVariable::setNumericValueAt(size_t index, double valueToSet)
{
  if (this->isArrayValue)
  {
    this->numberArray[index] = coerceNumericValue(valueToSet);
    return;
  }

  this->value = coerceNumericValue(valueToSet);
  this->updateVarianceRange(this->value);
}

void InterfaceVariable::setCharValue(char valueToSet)
{
  this->charValue = valueToSet;
}

void InterfaceVariable::setCharValueAt(size_t index, char valueToSet)
{
  this->charArray[index] = valueToSet;
}

void InterfaceVariable::setNumberArray(const double *values, size_t valueCount)
{
  size_t count = valueCount < this->arrayLength ? valueCount : this->arrayLength;
  for (size_t i = 0; i < this->arrayLength; i++)
  {
    double nextValue = (i < count) ? values[i] : 0.0;
    this->numberArray[i] = coerceNumericValue(nextValue);
  }
}

void InterfaceVariable::setCharArray(const char *values, size_t valueCount)
{
  size_t count = valueCount < this->arrayLength ? valueCount : this->arrayLength;
  for (size_t i = 0; i < this->arrayLength; i++)
  {
    char nextValue = (i < count) ? values[i] : '\0';
    this->charArray[i] = nextValue;
  }
}
