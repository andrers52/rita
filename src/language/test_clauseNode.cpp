#include "doctest.h"

#include <cmath>

#include <clauseNode.hh>
#include <expressionNode.hh>
#include <interfaceVariable.hh>

namespace
{
void setNumericComparison(ClauseNode &clause,
                          double lhs,
                          double rhs,
                          compareOperatorT op)
{
  expressionNodePtr lhsExpr = (new ExpressionNode())->startConstant(lhs);
  expressionNodePtr rhsExpr = (new ExpressionNode())->startConstant(rhs);
  clause.startComparison(lhsExpr, rhsExpr, op);
}

double expectedFuzzyScore(double lhs, double rhs, compareOperatorT op)
{
  const double diff = lhs - rhs;
  double violation = 0.0;

  switch (op)
  {
  case OPERATOR_EQUAL:
    if (diff == 0.0)
      return 1.0;
    violation = std::fabs(diff);
    break;
  case OPERATOR_GREATER_THAN:
    if (diff > 0.0)
      return 1.0;
    violation = (-diff) + ClauseNode::STRICT_INEQUALITY_BOUNDARY_MARGIN;
    break;
  case OPERATOR_LESS_THAN:
    if (diff < 0.0)
      return 1.0;
    violation = diff + ClauseNode::STRICT_INEQUALITY_BOUNDARY_MARGIN;
    break;
  case OPERATOR_GREATER_OR_EQUAL:
    if (diff >= 0.0)
      return 1.0;
    violation = -diff;
    break;
  case OPERATOR_LESS_OR_EQUAL:
    if (diff <= 0.0)
      return 1.0;
    violation = diff;
    break;
  }

  if (violation < 0.0)
    violation = 0.0;
  return 1.0 / (1.0 + violation);
}
} // namespace

TEST_CASE("ClauseNode equality uses binary match plus fuzzy score")
{
  ClauseNode clause;
  setNumericComparison(clause, 2.0, 2.0, OPERATOR_EQUAL);

  CHECK(clause.binLogicRun());
  CHECK(clause.fuzzyLogicRun() == doctest::Approx(1.0));
}

TEST_CASE("ClauseNode fuzzy equality follows distance slope")
{
  struct EqualityCase
  {
    double lhs;
    double rhs;
  };

  const EqualityCase cases[] = {
      {2.0, 1.75},
      {2.0, 1.0},
      {2.0, -8.0},
  };

  for (const auto &sample : cases)
  {
    ClauseNode clause;
    setNumericComparison(clause, sample.lhs, sample.rhs, OPERATOR_EQUAL);

    CHECK_FALSE(clause.binLogicRun());
    CHECK(clause.fuzzyLogicRun() ==
          doctest::Approx(
              expectedFuzzyScore(sample.lhs, sample.rhs, OPERATOR_EQUAL)));
  }
}

TEST_CASE("ClauseNode fuzzy equality is symmetric around target")
{
  ClauseNode leftOffset;
  ClauseNode rightOffset;
  setNumericComparison(leftOffset, 7.0, 7.5, OPERATOR_EQUAL);
  setNumericComparison(rightOffset, 7.0, 6.5, OPERATOR_EQUAL);

  CHECK(leftOffset.fuzzyLogicRun() ==
        doctest::Approx(rightOffset.fuzzyLogicRun()));
}

TEST_CASE("ClauseNode strict and non-strict inequalities saturate when true")
{
  struct InequalityCase
  {
    double lhs;
    double rhs;
    compareOperatorT op;
  };

  const InequalityCase cases[] = {
      {3.0, 2.0, OPERATOR_GREATER_THAN},
      {2.0, 3.0, OPERATOR_LESS_THAN},
      {3.0, 3.0, OPERATOR_GREATER_OR_EQUAL},
      {3.0, 3.0, OPERATOR_LESS_OR_EQUAL},
  };

  for (const auto &sample : cases)
  {
    ClauseNode clause;
    setNumericComparison(clause, sample.lhs, sample.rhs, sample.op);

    CHECK(clause.binLogicRun());
    CHECK(clause.fuzzyLogicRun() == doctest::Approx(1.0));
  }
}

TEST_CASE("ClauseNode strict inequalities at equality map to half-credit")
{
  const double strictBoundaryScore =
      1.0 / (1.0 + ClauseNode::STRICT_INEQUALITY_BOUNDARY_MARGIN);

  ClauseNode greaterThanClause;
  setNumericComparison(greaterThanClause, 3.0, 3.0, OPERATOR_GREATER_THAN);
  CHECK_FALSE(greaterThanClause.binLogicRun());
  CHECK(greaterThanClause.fuzzyLogicRun() ==
        doctest::Approx(strictBoundaryScore));

  ClauseNode lessThanClause;
  setNumericComparison(lessThanClause, 3.0, 3.0, OPERATOR_LESS_THAN);
  CHECK_FALSE(lessThanClause.binLogicRun());
  CHECK(lessThanClause.fuzzyLogicRun() ==
        doctest::Approx(strictBoundaryScore));
}

TEST_CASE("ClauseNode inequality misses follow bounded violation slope")
{
  struct InequalityCase
  {
    double lhs;
    double rhs;
    compareOperatorT op;
  };

  const InequalityCase cases[] = {
      {-1.0, 1.0, OPERATOR_GREATER_THAN},
      {1.0, -1.0, OPERATOR_LESS_THAN},
      {-1.0, 1.0, OPERATOR_GREATER_OR_EQUAL},
      {1.0, -1.0, OPERATOR_LESS_OR_EQUAL},
  };

  for (const auto &sample : cases)
  {
    ClauseNode clause;
    setNumericComparison(clause, sample.lhs, sample.rhs, sample.op);

    CHECK_FALSE(clause.binLogicRun());
    CHECK(clause.fuzzyLogicRun() ==
          doctest::Approx(
              expectedFuzzyScore(sample.lhs, sample.rhs, sample.op)));
  }
}

TEST_CASE("ClauseNode numeric fuzzy scores are finite and bounded")
{
  const compareOperatorT operators[] = {
      OPERATOR_EQUAL,
      OPERATOR_GREATER_THAN,
      OPERATOR_LESS_THAN,
      OPERATOR_GREATER_OR_EQUAL,
      OPERATOR_LESS_OR_EQUAL,
  };
  const double values[] = {-10.0, -1.0, -0.1, 0.0, 0.1, 1.0, 10.0};

  for (auto op : operators)
  {
    for (double lhs : values)
    {
      for (double rhs : values)
      {
        ClauseNode clause;
        setNumericComparison(clause, lhs, rhs, op);

        const double fuzzy = clause.fuzzyLogicRun();
        CHECK(std::isfinite(fuzzy));
        CHECK(fuzzy >= 0.0);
        CHECK(fuzzy <= 1.0);
      }
    }
  }
}

TEST_CASE("ClauseNode fuzzy AND uses minimum of clause scores")
{
  ClauseNode firstClause;
  auto *secondClause = new ClauseNode();
  setNumericComparison(firstClause, 1.0, 1.0, OPERATOR_EQUAL);
  setNumericComparison(*secondClause, 1.0, 2.0, OPERATOR_EQUAL);
  firstClause.addNodeAND(secondClause);

  CHECK_FALSE(firstClause.binLogicRun());
  CHECK(firstClause.fuzzyLogicRun() ==
        doctest::Approx(
            expectedFuzzyScore(1.0, 2.0, OPERATOR_EQUAL)));
}

TEST_CASE("ClauseNode fuzzy OR uses maximum of clause scores")
{
  ClauseNode firstClause;
  auto *secondClause = new ClauseNode();
  setNumericComparison(firstClause, 1.0, 2.0, OPERATOR_EQUAL);
  setNumericComparison(*secondClause, 1.0, 1.0, OPERATOR_EQUAL);
  firstClause.addNodeOR(secondClause);

  CHECK(firstClause.binLogicRun());
  CHECK(firstClause.fuzzyLogicRun() == doctest::Approx(1.0));
}

TEST_CASE("ClauseNode negation inverts fuzzy score")
{
  ClauseNode clause;
  setNumericComparison(clause, 2.0, 2.25, OPERATOR_EQUAL);
  const double baseFuzzy = clause.fuzzyLogicRun();
  CHECK(baseFuzzy == doctest::Approx(0.8));

  clause.setIsNegated(true);
  CHECK(clause.fuzzyLogicRun() == doctest::Approx(0.2));
}

TEST_CASE("ClauseNode dontcare always passes with full fuzzy score")
{
  ClauseNode clause;
  clause.startDontCare();

  CHECK(clause.binLogicRun());
  CHECK(clause.fuzzyLogicRun() == doctest::Approx(1.0));
}

TEST_CASE("ClauseNode bare bool clauses use interface-coerced values")
{
  InterfaceVariable enabled("enabled", VALUE_BOOL, INPUT, nullptr);
  enabled.setValue(0.6);

  ClauseNode clause;
  clause.startBooleanValue(&enabled);
  CHECK(clause.binLogicRun());
  CHECK(clause.fuzzyLogicRun() == doctest::Approx(1.0));

  ClauseNode negatedClause;
  negatedClause.startBooleanValue(&enabled);
  negatedClause.setIsNegated(true);
  CHECK_FALSE(negatedClause.binLogicRun());
  CHECK(negatedClause.fuzzyLogicRun() == doctest::Approx(0.0));

  enabled.setValue(0.4);
  CHECK_FALSE(clause.binLogicRun());
  CHECK(clause.fuzzyLogicRun() == doctest::Approx(0.0));
  CHECK(negatedClause.binLogicRun());
  CHECK(negatedClause.fuzzyLogicRun() == doctest::Approx(1.0));
}
