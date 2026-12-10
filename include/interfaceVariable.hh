/* **************************** INTERFACE ELEMENT ********************************* */

#pragma once

#include <memory>
#include <string>
#include <vector>

#include <langDefs.hh>
#include <range.hh>
#include <variance.hh>

using namespace std;

/* ****************************************************************************
; Object: interface element
; Description: this object represents a single interface element
;              (INPUT/OUTPUT) to be stored by the interfaceManager
; Note: the elements are stored internally as double...
;**************************************************************************** */

class InterfaceVariable
{
private:
  string name;
  interfaceIOTypeT interfaceType;
  interfaceValueTypeT valueType;
  bool isArrayValue;
  size_t arrayLength;
  double value;
  char charValue;
  vector<double> numberArray;
  vector<char> charArray;
  /* expected range for OUTPUT values */
  std::unique_ptr<Range> rangeP; /* INPUT element should return values inside minValue and maxValue too!!! */
  Variance variance;

  double clampToRange(double valueToClamp) const;
  bool isNumericType() const;
  double coerceNumericValue(double valueToCoerce) const;
  void updateVarianceRange(double valueToSet);

public:
  /* ********************** FUNCTIONS ******************** */
  bool isRanged() const;
  double getRangeMin() const;
  double getRangeMax() const;
  bool isVarianceReady() const;
  double getVariancePrevious() const;
  double getVarianceCurrent() const;
  double getVarianceTransitionScore() const;
  bool matchesVarianceOperation(varianceOPT operation) const;
  double getVarianceTrendScore() const;
  double getVarianceFuzzyScore(varianceOPT operation,
                               double trendWeight) const;
  double getCrossIndividualScore() const;
  void setCrossIndividualScore(double score);
  bool isArray() const;
  size_t getArrayLength() const;
  size_t getElementCount() const;
  interfaceValueTypeT getValueType() const;
  string getName();
  double getValue();
  double getNumericValueAt(size_t index) const;
  char getCharValue() const;
  const vector<double> &getNumberArray() const;
  const vector<char> &getCharArray() const;
  interfaceIOTypeT getType();
  void restartVariance();
  InterfaceVariable(string name,
                    interfaceValueTypeT valueType,
                    interfaceIOTypeT interfaceType,
                    std::unique_ptr<Range> rangeP,
                    size_t arrayLength = 0);
  InterfaceVariable(string name,
                    interfaceValueTypeT valueType,
                    interfaceIOTypeT interfaceType,
                    Range *rangeP,
                    size_t arrayLength = 0);
  ~InterfaceVariable();
  void setValue(double valueToSet);
  void setNumericValueAt(size_t index, double valueToSet);
  void setCharValue(char valueToSet);
  void setCharValueAt(size_t index, char valueToSet);
  void setNumberArray(const double *values, size_t valueCount);
  void setCharArray(const char *values, size_t valueCount);
  double convertValue(void *dataBag);
  void *getConvertedValueAddress();
  double getConvertedValue();
};
