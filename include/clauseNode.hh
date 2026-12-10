#pragma once

#include <definitions.hh>
#include <expressionNode.hh>
#include <interfaceVariable.hh>
#include <memory>
#include <string>
#include <unordered_set>

/* ****************************************************************************
; Object: clause node
; Description: this object represents a clause Node.
;              The clause nodes form a list, which represents a clause
;              (input or output).
;              A rule is formed by a list of input and output clause
;              nodes.
;**************************************************************************** */

/* next clause node connection ("and" or "or")
   or null if there is no next clause */
typedef enum
{
  NEXT_AND,
  NEXT_OR,
  NEXT_NULL
} nextClauseLogicConnectT;

// Forward declaration
class ClauseNode;

typedef ClauseNode *clauseNodePtr;
class ClauseNode
{
public:
  // Tuning knob for strict comparisons (>, <):
  // at the exact boundary (a == b), strict-clause fuzzy score is
  // 1 / (1 + STRICT_INEQUALITY_BOUNDARY_MARGIN).
  static constexpr double STRICT_INEQUALITY_BOUNDARY_MARGIN = 1.0;

  struct StringOperand
  {
    bool isLiteral = false;
    std::string literal;
    InterfaceVariable *interfaceVariable = nullptr;
    bool hasSlice = false;
    int sliceStart = 0;
    int sliceEnd = 0;
  };

private:
  /* null clause? */
  bool isDontCare;

  /* is based on variation? */
  bool isVariance;
  bool isBooleanValue;

  varianceOPT varianceOP;
  InterfaceVariable *IEToCheckVariance;
  InterfaceVariable *boolVariable;
  bool boolVariableHasIndex;
  size_t boolVariableIndex;

  /* this part of a negated clause? */
  bool isNegated;

  /* expressions to compare (for comparison clause) */
  std::unique_ptr<ExpressionNode> expressionA;
  std::unique_ptr<ExpressionNode> expressionB;

  /* comparison type */
  compareOperatorT compareOperator;

  bool isStringComparison;
  bool isContainsComparison;
  StringOperand stringOperandA;
  StringOperand stringOperandB;

  /* define if next clause is connected by "and"
     or "or" */
  nextClauseLogicConnectT nextClauseLogicConnectType;

  /* next clause to execute */
  std::unique_ptr<ClauseNode> next;

public:
  ClauseNode();
  clauseNodePtr startDontCare();
  clauseNodePtr startVariance(varianceOPT varianceOP,
                              InterfaceVariable *IEToCheckVariance);
  clauseNodePtr startBooleanValue(InterfaceVariable *boolVariable,
                                  bool hasIndex = false,
                                  size_t index = 0);
  clauseNodePtr startComparison(
      expressionNodePtr expressionA,
      expressionNodePtr expressionB,
      compareOperatorT compareOperator);
  clauseNodePtr startStringComparison(
      const StringOperand &expressionA,
      const StringOperand &expressionB,
      compareOperatorT compareOperator);
  clauseNodePtr startContains(
      const StringOperand &haystack,
      const StringOperand &needle);
  ~ClauseNode();

  clauseNodePtr setIsNegated(bool boolValue);
  bool binLogicRun();
  double fuzzyLogicRun();
  clauseNodePtr addNodeAND(clauseNodePtr nextNode);
  clauseNodePtr addNodeOR(clauseNodePtr nextNode);

  bool binCompare();
  double fuzzyCompare();
  void collectReferencedVariables(
      std::unordered_set<InterfaceVariable *> &variables) const;

private:
  double checkBitSimilarity(double a, double b);
  std::string resolveStringOperand(const StringOperand &operand) const;
};
