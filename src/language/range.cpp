#include <memory.h>
#include <stdio.h>
#include <stdlib.h>

#include <definitions.hh>
#include <range.hh>


/* ****************************************************************************
; function: range constructor
; Description: range constructor
; *****************************************************************************/
Range::Range( double minValue,
              double maxValue) {

  /* start data members */
  if(minValue <= maxValue) {
    this->minValue = minValue;
    this->maxValue = maxValue;
  }
  else { /* user has mixed up things, let's help him out */
    this->minValue = maxValue;
    this->maxValue = minValue;
  }
}

/* ****************************************************************************
; function: rangeGetMin(Max)Value
; Description: get range elements
; *****************************************************************************/
double Range::getMinValue() { return this->minValue; }
double Range::getMaxValue() { return this->maxValue; }

