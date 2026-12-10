/*
# Copyright 2019,  Andre Rodrigues da Silva
# This file is part of the Rita Language Interpreter.
*/

#pragma once

/* ***************** DEFINITIONS *********** */
/* programming */
#define NUM_BITS_IN_BYTE 8

/* API */

/* rita program input type */
typedef enum
{
  STRING_INPUT,
  FILE_INPUT
} inputT;

enum
{
  BIT_0 = 1,
  BIT_1 = 2,
  BIT_2 = 4,
  BIT_3 = 8,
  BIT_4 = 16,
  BIT_5 = 32,
  BIT_6 = 64,
  BIT_7 = 128
};

/* ******* debug control *******
   Note: greater level means
         greater detail.
*/

/* ** general troubleshooting ** */
#define ERROR_WARNING_LEVEL_1

/* ** micromachine debug ** */
/* #define DEBUG_MM_LEVEL_1 */
/* #define DEBUG_MM_LEVEL_2 */
/* #define DEBUG_MM_LEVEL_3 */

/* ** evaluator debug ** */
/* #define DEBUG_EVAL_LEVEL_1 */
/* #define DEBUG_EVAL_LEVEL_2 */
/* #define DEBUG_EVAL_LEVEL_3 */
/* #define DEBUG_EVAL_LEVEL_4 */
/* #define DEBUG_EVAL_LEVEL_5 */

/* ** evolver debug ** */
/* #define DEBUG_EVOLV_LEVEL_1 */

/* ** parser debug ** */
/* #define DEBUG_PARSER_LEVEL_1 */
/* #define DEBUG_PARSER_LEVEL_2 */

/* ** interface manager debug ** */
/* #define DEBUG_INTERFACE_MANAGER_LEVEL_1 */

/* configurable parameters */

/* number of population passes per generation */
#define MAX_EXEC_NUM 11
