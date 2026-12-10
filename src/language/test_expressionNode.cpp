#include "doctest.h"

#include <expressionNode.hh>
#include <interfaceVariable.hh>

TEST_CASE("ExpressionNode evaluates constants and variables") {
  InterfaceVariable var("x", VALUE_NUMBER, INPUT, nullptr);
  var.setValue(3.0);

  ExpressionNode expr;
  expr.startInterfaceVariable(&var);

  CHECK(expr.eval() == doctest::Approx(3.0));
}

TEST_CASE("ExpressionNode supports arithmetic chaining") {
  InterfaceVariable var("x", VALUE_NUMBER, INPUT, nullptr);
  var.setValue(4.0);

  ExpressionNode expr;
  expr.startInterfaceVariable(&var);

  ExpressionNode *constant = (new ExpressionNode())->startConstant(2.0);
  expr.addElement(OPERATOR_PLUS, constant);

  CHECK(expr.eval() == doctest::Approx(6.0));
}

TEST_CASE("ExpressionNode reads indexed array values") {
  InterfaceVariable var("x", VALUE_NUMBER, INPUT, nullptr, 3);
  var.setNumericValueAt(0, 1.0);
  var.setNumericValueAt(1, 2.5);
  var.setNumericValueAt(2, 3.0);

  ExpressionNode expr;
  expr.startInterfaceVariableIndex(&var, 1);

  CHECK(expr.eval() == doctest::Approx(2.5));
}
