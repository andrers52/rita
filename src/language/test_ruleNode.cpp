#include "doctest.h"

#include <clauseNode.hh>
#include <ruleNode.hh>

TEST_CASE("RuleNode aggregates credit across chain") {
  clauseNodePtr input1 = (new ClauseNode())->startDontCare();
  clauseNodePtr output1 = (new ClauseNode())->startDontCare();
  RuleNode *rule1 = new RuleNode(input1, output1, 1.0);

  clauseNodePtr input2 = (new ClauseNode())->startDontCare();
  clauseNodePtr output2 = (new ClauseNode())->startDontCare();
  RuleNode *rule2 = new RuleNode(input2, output2, 2.0);

  rule1->setNext(rule2);

  double credit = rule1->run();
  CHECK(credit == doctest::Approx(3.0));

  delete rule1;
}
