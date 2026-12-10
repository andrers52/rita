#include <assert.h>
#include <cmath>
#include <memory.h>
#include <stdlib.h>
#include <stdio.h>
#include <memory>

#include <definitions.hh>
#include <range.hh>
#include <interfaceVariable.hh>
#include <interfaceManager.hh>
#include <expressionNode.hh>
#include <clauseNode.hh>

/******************************************************************************/
ClauseNode::ClauseNode()
{

  this->isDontCare = false;
  this->isVariance = false;
  this->isBooleanValue = false;

  this->varianceOP = VARIANCE_NOP;
  this->IEToCheckVariance = (InterfaceVariable *)NULL;
  this->boolVariable = (InterfaceVariable *)NULL;
  this->boolVariableHasIndex = false;
  this->boolVariableIndex = 0;
  this->isNegated = false;

  this->isStringComparison = false;
  this->isContainsComparison = false;

  this->nextClauseLogicConnectType = NEXT_NULL;
}

/******************************************************************************/
clauseNodePtr ClauseNode::startDontCare()
{
  this->isDontCare = true;
  return this;
}

/******************************************************************************/
clauseNodePtr ClauseNode::startVariance(
    varianceOPT varianceOP,
    InterfaceVariable *IEToCheckVariance)
{

  if (IEToCheckVariance == nullptr ||
      IEToCheckVariance->getValueType() == VALUE_CHAR ||
      IEToCheckVariance->getValueType() == VALUE_BOOL ||
      IEToCheckVariance->isArray())
  {
    assert(false && "Variance operators only support real and int scalars.");
  }

  this->isVariance = true;

  this->varianceOP = varianceOP;
  this->IEToCheckVariance = IEToCheckVariance;
  return this;
}

/******************************************************************************/
clauseNodePtr ClauseNode::startBooleanValue(
    InterfaceVariable *boolVariable,
    bool hasIndex,
    size_t index)
{
  assert(boolVariable != nullptr);
  assert(boolVariable->getValueType() == VALUE_BOOL);
  this->isBooleanValue = true;
  this->boolVariable = boolVariable;
  this->boolVariableHasIndex = hasIndex;
  this->boolVariableIndex = index;
  this->isStringComparison = false;
  this->isContainsComparison = false;
  return this;
}

/******************************************************************************/
clauseNodePtr ClauseNode::startComparison(
    expressionNodePtr expressionA,
    expressionNodePtr expressionB,
    compareOperatorT compareOperator)
{

  this->expressionA.reset(expressionA);
  this->expressionB.reset(expressionB);

  this->compareOperator = compareOperator;
  this->isStringComparison = false;
  this->isContainsComparison = false;

  return this;
}

/******************************************************************************/
clauseNodePtr ClauseNode::startStringComparison(
    const StringOperand &expressionA,
    const StringOperand &expressionB,
    compareOperatorT compareOperator)
{
  this->stringOperandA = expressionA;
  this->stringOperandB = expressionB;
  this->compareOperator = compareOperator;
  this->isStringComparison = true;
  this->isContainsComparison = false;

  return this;
}

/******************************************************************************/
clauseNodePtr ClauseNode::startContains(
    const StringOperand &haystack,
    const StringOperand &needle)
{
  this->stringOperandA = haystack;
  this->stringOperandB = needle;
  this->isStringComparison = true;
  this->isContainsComparison = true;
  this->compareOperator = OPERATOR_EQUAL;
  return this;
}

/******************************************************************************/
ClauseNode::~ClauseNode()
{
}

/******************************************************************************/
clauseNodePtr ClauseNode::setIsNegated(bool boolValue)
{
  this->isNegated = boolValue;
  return this;
}

/* ****************************************************************************
; Checks correctedness of and assertion in terms of true or false
; *****************************************************************************/
bool ClauseNode::binLogicRun()
{
  bool selfClauseNodeResult;

  if (this->isDontCare)
    return true;

  /* is the var changing as expected? */
  if (this->isVariance)
  {
    if (!this->IEToCheckVariance->isVarianceReady())
      return true;

    if (this->varianceOP == VARIANCE_OP_INCREASE ||
        this->varianceOP == VARIANCE_OP_DECREASE)
      return this->IEToCheckVariance->matchesVarianceOperation(this->varianceOP);

    return true;
  }

  if (this->isBooleanValue)
  {
    double boolValue =
        this->boolVariable->getNumericValueAt(this->boolVariableHasIndex ? this->boolVariableIndex : 0);
    assert((boolValue == 0.0 || boolValue == 1.0) &&
           "Bool clauses require interface-coerced values (0.0 or 1.0).");
    selfClauseNodeResult = (boolValue == 1.0);
    if (this->isNegated)
      selfClauseNodeResult = !selfClauseNodeResult;

    if (this->nextClauseLogicConnectType == NEXT_AND)
      selfClauseNodeResult = selfClauseNodeResult &&
                             this->next->binLogicRun();
    else if (this->nextClauseLogicConnectType == NEXT_OR)
      selfClauseNodeResult = selfClauseNodeResult ||
                             this->next->binLogicRun();

    return selfClauseNodeResult;
  }

  /* comparison clause */
  selfClauseNodeResult =
      this->binCompare();

  /* neg? */
  if (this->isNegated)
    selfClauseNodeResult = !selfClauseNodeResult;

#ifdef DEBUG_EVAL_LEVEL_4
  printf("input clause evaluation (so far): %d\n", selfClauseNodeResult);
#endif

  /* check clause continuation */
  if (this->nextClauseLogicConnectType == NEXT_AND)
    selfClauseNodeResult = selfClauseNodeResult &&
                           this->next->binLogicRun();
  else if (this->nextClauseLogicConnectType == NEXT_OR)
    selfClauseNodeResult = selfClauseNodeResult ||
                           this->next->binLogicRun();

  return selfClauseNodeResult;
}

/* ****************************************************************************
; Check the clause using Fuzzy logic for the == operator
; Note:        a correct output assertion is 1.0 -> all bits are the same
;                                            (1.0,0.0) -> everything in the middle
;                                            0.0 -> no bits are the same
; Note2:      each output clause generates a value. The values are "ANDed" and
;             "ORed" according to the rule formation, using fuzzy logic.
; Note3:     >,<,=<,=> produce binary values.
; *****************************************************************************/
double ClauseNode::fuzzyLogicRun()
{
  // Secondary convergence signal: population score stays primary, trend only
  // nudges ties/near-ties toward consistently improving individuals.
  constexpr double VARIANCE_TREND_WEIGHT = 0.1;
  double selfClauseNodeResult, nextClauseNodeResult;

  if (this->isDontCare)
    return 1.0;

  /* pure variance clause (increase, decrease) */
  if (this->isVariance)
  {
    if (!this->IEToCheckVariance->isVarianceReady())
      return 0.0;

    return this->IEToCheckVariance->getVarianceFuzzyScore(
        this->varianceOP,
        VARIANCE_TREND_WEIGHT);
  }

  if (this->isBooleanValue)
  {
    double boolValue =
        this->boolVariable->getNumericValueAt(this->boolVariableHasIndex ? this->boolVariableIndex : 0);
    assert((boolValue == 0.0 || boolValue == 1.0) &&
           "Bool clauses require interface-coerced values (0.0 or 1.0).");
    selfClauseNodeResult =
        boolValue == 1.0
            ? 1.0
            : 0.0;

    if (this->isNegated)
      selfClauseNodeResult = 1.0 - selfClauseNodeResult;

    if (this->nextClauseLogicConnectType == NEXT_AND)
    {
      nextClauseNodeResult = this->next->fuzzyLogicRun();
      selfClauseNodeResult =
          (selfClauseNodeResult < nextClauseNodeResult) ? selfClauseNodeResult : nextClauseNodeResult;
    }
    else if (this->nextClauseLogicConnectType == NEXT_OR)
    {
      nextClauseNodeResult = this->next->fuzzyLogicRun();
      selfClauseNodeResult =
          (selfClauseNodeResult > nextClauseNodeResult) ? selfClauseNodeResult : nextClauseNodeResult;
    }

    return selfClauseNodeResult;
  }

  /* clause is a comparison of two expressions... continue... */

#ifdef DEBUG_EVAL_LEVEL_3
  printf("comparing operands...\n");
#endif

  /* comparison clause */
  selfClauseNodeResult =
      this->fuzzyCompare();

  /* neg? */
  if (this->isNegated)
  {
    selfClauseNodeResult = 1.0 - selfClauseNodeResult;

#ifdef DEBUG_EVAL_LEVEL_3
    printf("clause is negated, this clause result (so far) is:  %f\n",
           selfClauseNodeResult);
#endif
  }

  /* check clause continuation */
  if (this->nextClauseLogicConnectType == NEXT_AND)
  {

    nextClauseNodeResult = this->next->fuzzyLogicRun();

    selfClauseNodeResult =
        (selfClauseNodeResult < nextClauseNodeResult) ? selfClauseNodeResult : nextClauseNodeResult;
  }
  else
  {

    if (this->nextClauseLogicConnectType == NEXT_OR)
    {

      nextClauseNodeResult = this->next->fuzzyLogicRun();

      selfClauseNodeResult =
          (selfClauseNodeResult > nextClauseNodeResult) ? selfClauseNodeResult : nextClauseNodeResult;
    }
  }

  return selfClauseNodeResult;
}

/******************************************************************************/
void ClauseNode::collectReferencedVariables(
    std::unordered_set<InterfaceVariable *> &variables) const
{
  if (this->isVariance && this->IEToCheckVariance != nullptr)
  {
    variables.insert(this->IEToCheckVariance);
  }

  if (this->isBooleanValue && this->boolVariable != nullptr)
  {
    variables.insert(this->boolVariable);
  }

  if (this->expressionA)
  {
    this->expressionA->collectReferencedVariables(variables);
  }

  if (this->expressionB)
  {
    this->expressionB->collectReferencedVariables(variables);
  }

  if (this->isStringComparison)
  {
    if (this->stringOperandA.interfaceVariable != nullptr)
    {
      variables.insert(this->stringOperandA.interfaceVariable);
    }
    if (this->stringOperandB.interfaceVariable != nullptr)
    {
      variables.insert(this->stringOperandB.interfaceVariable);
    }
  }

  if (this->next)
  {
    this->next->collectReferencedVariables(variables);
  }
}

/******************************************************************************/
clauseNodePtr ClauseNode::addNodeAND(clauseNodePtr nextNode)
{
  this->next.reset(nextNode);
  this->nextClauseLogicConnectType = NEXT_AND;
  return this;
}

/******************************************************************************/
clauseNodePtr ClauseNode::addNodeOR(clauseNodePtr nextNode)
{
  this->next.reset(nextNode);
  this->nextClauseLogicConnectType = NEXT_OR;
  return this;
}

/* ****************************************************************************
; Check relationship between two numbers
; return: a, with respect to b, is: equal, greater or less.
; *****************************************************************************/
bool ClauseNode::binCompare()
{

  if (this->isStringComparison)
  {
    string a = resolveStringOperand(this->stringOperandA);
    string b = resolveStringOperand(this->stringOperandB);

    if (this->isContainsComparison)
      return a.find(b) != string::npos;

    if (this->compareOperator != OPERATOR_EQUAL)
      return false;

    return a == b;
  }

  double dA, dB, diff;

  dA = this->expressionA->eval();
  dB = this->expressionB->eval();

  diff = dA - dB;

  switch (this->compareOperator)
  {
  case OPERATOR_EQUAL:
    return (!diff);
  case OPERATOR_GREATER_THAN:
    return (diff > (double)0.0);
  case OPERATOR_LESS_THAN:
    return (diff < (double)0.0);
  case OPERATOR_GREATER_OR_EQUAL:
    return (diff >= (double)0.0);
  case OPERATOR_LESS_OR_EQUAL:
    return (diff <= (double)0.0);
  }
  return false; /* SHOULD NEVER GET HERE... */
}

/* ****************************************************************************
; Check relationship between data elements
; return: a, with respect to b, is: equal, greater or less.
; Note: 0 -> total failure - to - 1 -> total success
; *****************************************************************************/
double ClauseNode::fuzzyCompare()
{

  if (this->isStringComparison)
  {
    string a = resolveStringOperand(this->stringOperandA);
    string b = resolveStringOperand(this->stringOperandB);

    if (this->isContainsComparison)
      return a.find(b) != string::npos ? 1.0 : 0.0;

    if (this->compareOperator != OPERATOR_EQUAL)
      return 0.0;

    return a == b ? 1.0 : 0.0;
  }

  double a = this->expressionA->eval();
  double b = this->expressionB->eval();
  double diff = a - b;
  double violation = 0.0;

  switch (this->compareOperator)
  {
  case OPERATOR_EQUAL:
    if (diff == 0.0)
      return 1.0;
    // Equality violation is plain distance from the target value.
    violation = std::fabs(diff);
    break;
  case OPERATOR_GREATER_THAN:
    if (diff > 0.0)
      return 1.0;
    /* ***************************************** */
    /* strict '>' fuzzy profile (diff = a - b):  */
    /*                                           */
    /* diff > 0.0  -> full success (1.0)         */
    /* diff = 0.0  -> boundary score             */
    /*               1/(1+STRICT_MARGIN)         */
    /* diff < 0.0  -> monotonic decay to 0.0     */
    /*                                           */
    /* score                                     */
    /* 1.0  ***************                      */
    /*      * pass area *                        */
    /*      ***************|                     */
    /*                    diff=0 (boundary)      */
    /* 0.0 ----------------+----------------->    */
    /*                      increasing violation  */
    /* ***************************************** */
    // Strict operators add a unit margin so the boundary (a == b) is not
    // over-rewarded; this keeps strict failures below full credit.
    violation = (-diff) + STRICT_INEQUALITY_BOUNDARY_MARGIN;
    break;
  case OPERATOR_LESS_THAN:
    if (diff < 0.0)
      return 1.0;
    // Symmetric strict-distance formula for the '<' operator.
    violation = diff + STRICT_INEQUALITY_BOUNDARY_MARGIN;
    break;
  case OPERATOR_GREATER_OR_EQUAL:
    if (diff >= 0.0)
      return 1.0;
    // Non-strict operators use only distance to threshold since equality is
    // already accepted in the full-credit branch above.
    violation = -diff;
    break;
  case OPERATOR_LESS_OR_EQUAL:
    if (diff <= 0.0)
      return 1.0;
    // Symmetric non-strict-distance formula for the '<=' operator.
    violation = diff;
    break;
  default:
    assert(false && "ClauseNode::fuzzyCompare: invalid compare operator");
    return 0.0;
  }

  if (violation < 0.0)
    violation = 0.0;

  /* ***************************************** */
  /* smooth bounded decay from violation:       */
  /*                                           */
  /* score = 1 / (1 + violation)               */
  /*                                           */
  /* violation = 0   -> score = 1.0            */
  /* violation grows -> score -> 0.0           */
  /*                                           */
  /* score                                     */
  /* 1.0 *                                     */
  /*     *\                                    */
  /*      *\                                   */
  /*       *\_____                              */
  /* 0.0 -----------\---------------------->    */
  /*                 violation                  */
  /* ***************************************** */
  // Smooth bounded mapping: score=1 at zero violation, then decays
  // monotonically toward 0 as violation grows, without overflow/NaN risks.
  double score = 1.0 / (1.0 + violation);

  assert(std::isfinite(score));
  assert(score >= 0.0 && score <= 1.0);

  return score;
}

/* ****************************************************************************
; Verify how much bits are equal in two data elements
; return: bit similarity: 0 bits -> 0.0 , all bits -> 1.0
; *****************************************************************************/
double ClauseNode::checkBitSimilarity(double a, double b)
{

  int byteCount, bitCount;
  int sizeToCheck = sizeof(double);
  int numCommonBits = 0;

  /* gather bytes */
  for (byteCount = 0; byteCount < sizeToCheck; byteCount++)
  {

    unsigned char aByteRead = *((unsigned char *)(&a) + byteCount);
    unsigned char bByteRead = *((unsigned char *)(&b) + byteCount);

    /* check bits */
    for (bitCount = 0; bitCount < NUM_BITS_IN_BYTE; bitCount++)
    {
#ifdef DEBUG_EVAL_LEVEL_5
      printf("verifying bytes: a->%d, b->%d \n", aByteRead, bByteRead);
#endif
      if ((aByteRead & BIT_0) == (bByteRead & BIT_0))
      {
        numCommonBits++;
#ifdef DEBUG_EVAL_LEVEL_5
        printf("bit %d is the same \n", bitCount);
#endif
      }
      aByteRead = aByteRead >> 1;
      bByteRead = bByteRead >> 1;
    } /* for bitCount */
  } /* for byteCount */

  /* check bits similarity


  similarity = numCommonBits
  -----------------------------
  sizeToCheck * NUM_BITS_IN_BYTE
  */

#ifdef DEBUG_EVAL_LEVEL_4
  printf("bit similarity found is(numCommonBits/sizeToCheck): %f\n",
         (numCommonBits) /
             (double)(sizeToCheck * NUM_BITS_IN_BYTE));
  printf("numCommonBits: %d\n", (numCommonBits));
  printf("sizeToCheck (in bits): %d\n", (sizeToCheck * NUM_BITS_IN_BYTE));
#endif

  return (double)(numCommonBits) / (sizeToCheck * NUM_BITS_IN_BYTE);
}

string ClauseNode::resolveStringOperand(const StringOperand &operand) const
{
  if (operand.isLiteral)
    return operand.literal;

  if (operand.interfaceVariable == nullptr)
    return "";

  if (operand.interfaceVariable->getValueType() != VALUE_CHAR)
    return "";

  if (!operand.interfaceVariable->isArray())
  {
    char value = operand.interfaceVariable->getCharValue();
    return string(1, value);
  }

  const vector<char> &chars = operand.interfaceVariable->getCharArray();
  size_t start = operand.hasSlice ? (size_t)operand.sliceStart : 0;
  size_t end = operand.hasSlice ? (size_t)operand.sliceEnd : chars.size();
  if (start > chars.size())
    start = chars.size();
  if (end > chars.size())
    end = chars.size();
  if (end < start)
    end = start;

  string result(chars.begin() + start, chars.begin() + end);
  size_t nullPos = result.find('\0');
  if (nullPos != string::npos)
    result.erase(nullPos);
  return result;
}
