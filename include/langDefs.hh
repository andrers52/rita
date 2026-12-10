/*
# Copyright 2019,  Andre Rodrigues da Silva
# This file is part of the Rita Language Interpreter.
*/

#pragma once

/* ***************** LANGUAGE DEFINITIONS *********** */
/* variance operators */
typedef enum
{
  VARIANCE_OP_INCREASE,
  VARIANCE_OP_DECREASE,
  VARIANCE_NOP /* USE THIS WHEN NOT USING VARIANCE */
} varianceOPT;

typedef enum
{
  OPERATOR_PLUS,
  OPERATOR_MINUS,
  OPERATOR_TIMES,
  OPERATOR_DIVISION,
  OPERATOR_NO_ARITHMETIC_OP
} arithmeticOperatorT;

/* compare sign used to express value */
typedef enum
{
  OPERATOR_EQUAL,
  OPERATOR_GREATER_THAN,
  OPERATOR_LESS_THAN,
  OPERATOR_GREATER_OR_EQUAL,
  OPERATOR_LESS_OR_EQUAL
} compareOperatorT;

/* interface type */
typedef enum
{
  INPUT,
  OUTPUT
} interfaceIOTypeT;

typedef enum
{
  VALUE_REAL,
  VALUE_NUMBER = VALUE_REAL,
  VALUE_INT,
  VALUE_BOOL,
  VALUE_CHAR
} interfaceValueTypeT;
