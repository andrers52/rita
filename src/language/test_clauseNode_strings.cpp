#include "doctest.h"

#include <clauseNode.hh>
#include <interfaceVariable.hh>

TEST_CASE("ClauseNode evaluates string equality") {
  ClauseNode clause;
  ClauseNode::StringOperand left;
  ClauseNode::StringOperand right;
  left.isLiteral = true;
  left.literal = "hello";
  right.isLiteral = true;
  right.literal = "hello";

  clause.startStringComparison(left, right, OPERATOR_EQUAL);

  CHECK(clause.binLogicRun());
  CHECK(clause.fuzzyLogicRun() == doctest::Approx(1.0));
}

TEST_CASE("ClauseNode evaluates contains") {
  ClauseNode clause;
  ClauseNode::StringOperand haystack;
  ClauseNode::StringOperand needle;
  haystack.isLiteral = true;
  haystack.literal = "alpha-beta";
  needle.isLiteral = true;
  needle.literal = "beta";

  clause.startContains(haystack, needle);

  CHECK(clause.binLogicRun());
  CHECK(clause.fuzzyLogicRun() == doctest::Approx(1.0));
}

TEST_CASE("ClauseNode resolves sliced char arrays") {
  InterfaceVariable var("chars", VALUE_CHAR, INPUT, nullptr, 5);
  const char values[5] = {'a', 'b', 'c', '\0', 'x'};
  var.setCharArray(values, 5);

  ClauseNode clause;
  ClauseNode::StringOperand left;
  ClauseNode::StringOperand right;
  left.interfaceVariable = &var;
  left.isLiteral = false;
  left.hasSlice = true;
  left.sliceStart = 0;
  left.sliceEnd = 3;
  right.isLiteral = true;
  right.literal = "abc";

  clause.startStringComparison(left, right, OPERATOR_EQUAL);

  CHECK(clause.binLogicRun());
}
