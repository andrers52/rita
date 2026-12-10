#include <assert.h>
#include <memory.h>
#include <stdio.h>
#include <stdlib.h>
#include <memory>

#include <clauseNode.hh>
#include <definitions.hh>
#include <expressionNode.hh>
#include <interfaceManager.hh>
#include <interfaceVariable.hh>
#include <range.hh>

/******************************************************************************/
ExpressionNode::ExpressionNode() {

  this->interfaceVariable = (InterfaceVariable *)NULL;
  this->constant = (double)0;
  this->operation = OPERATOR_NO_ARITHMETIC_OP;
  this->hasIndex = false;
  this->index = 0;
}

/******************************************************************************/
expressionNodePtr
ExpressionNode::startInterfaceVariable(InterfaceVariable *interfaceVariable) {

  this->next.reset();
  this->interfaceVariable = interfaceVariable;
  this->constant = (double)0;
  this->operation = OPERATOR_NO_ARITHMETIC_OP;
  this->hasIndex = false;
  this->index = 0;

  return this;
}

/******************************************************************************/
expressionNodePtr ExpressionNode::startInterfaceVariableIndex(InterfaceVariable *interfaceVariable,
                                                              size_t index) {

  this->next.reset();
  this->interfaceVariable = interfaceVariable;
  this->constant = (double)0;
  this->operation = OPERATOR_NO_ARITHMETIC_OP;
  this->hasIndex = true;
  this->index = index;

  return this;
}

/******************************************************************************/
expressionNodePtr ExpressionNode::startConstant(double constant) {
  this->next.reset();
  this->interfaceVariable = (InterfaceVariable *)NULL;
  this->constant = constant;
  this->operation = OPERATOR_NO_ARITHMETIC_OP;
  this->hasIndex = false;
  this->index = 0;

  return this;
}

/******************************************************************************/
ExpressionNode::~ExpressionNode() {
}

/* ****************************************************************************
; Return current expression value (converted to desired type?)
; *****************************************************************************/
double ExpressionNode::getValue() {
  return ((this->interfaceVariable == (InterfaceVariable *)NULL))
             ? this->constant
             : this->interfaceVariable->getNumericValueAt(this->hasIndex ? this->index : 0);
}

/******************************************************************************/
expressionNodePtr ExpressionNode::addElement(arithmeticOperatorT operation,
                                             expressionNodePtr next) {
  this->operation = operation;
  this->next.reset(next);
  return this;
}

/******************************************************************************/
double ExpressionNode::eval() {

  if (!this->next)
    return this->getValue();

  /* recursive calculation */
  return this->execOp(this->operation, this->getValue(), this->next->eval());
}

/******************************************************************************/
double ExpressionNode::execOp(arithmeticOperatorT operation, double a,
                              double b) {

  switch (operation) {
  case OPERATOR_PLUS:
    return a + b;
  case OPERATOR_MINUS:
    return a - b;
  case OPERATOR_TIMES:
    return a * b;
  case OPERATOR_DIVISION:
    if (b == (double)0)
      return (double)0;
    return a / b;
  default:
    assert(false && "ExpressionNode::execOp: invalid operation");
    return (double)0;
  }
}

/******************************************************************************/
void ExpressionNode::collectReferencedVariables(
    std::unordered_set<InterfaceVariable *> &variables) const
{
  if (this->interfaceVariable != nullptr)
  {
    variables.insert(this->interfaceVariable);
  }

  if (this->next)
  {
    this->next->collectReferencedVariables(variables);
  }
}
