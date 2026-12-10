/* **************************** RANGE ********************************* */

#pragma once

/* ****************************************************************************
; Object: range
; Description: this object represents the possible values a data element can take
;**************************************************************************** */

class Range
{
private:
  double minValue;
  double maxValue;

public:
  Range(double minValue,
        double maxValue);
  double getMinValue();
  double getMaxValue();
};
