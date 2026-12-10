#pragma once

#include <interfaceVariable.hh>
#include <langDefs.hh>
#include <cstddef>
#include <unordered_set>
#include <memory>

// Forward declaration
class ExpressionNode;

typedef ExpressionNode *expressionNodePtr;

class ExpressionNode
{

private:
  InterfaceVariable *interfaceVariable;
  double constant;               /* only valid when interfaceVariable is NULL */
  arithmeticOperatorT operation; /* operation to apply on next element */
  std::unique_ptr<ExpressionNode> next; /* next expression */
  bool hasIndex;
  size_t index;

  double executeOperation(arithmeticOperatorT operation,
                          double a,
                          double b);

public:
  ExpressionNode();
  expressionNodePtr startInterfaceVariable(InterfaceVariable *interfaceVariable);
  expressionNodePtr startInterfaceVariableIndex(InterfaceVariable *interfaceVariable,
                                                size_t index);
  expressionNodePtr startConstant(double constant);

  ~ExpressionNode();

  expressionNodePtr addElement(arithmeticOperatorT operation,
                               expressionNodePtr next);

  double eval();

  double execOp(arithmeticOperatorT operation,
                double a,
                double b);
  double getValue();
  void collectReferencedVariables(
      std::unordered_set<InterfaceVariable *> &variables) const;
};
