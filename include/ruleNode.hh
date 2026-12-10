#pragma once

#include <clauseNode.hh>
#include <memory>
#include <unordered_map>

/***************************************************************************** */
class RuleNode;

typedef RuleNode *ruleNodePtr;

class RuleNode
{
private:
  std::unique_ptr<ClauseNode> inputClause;  /* input clause */
  std::unique_ptr<ClauseNode> outputClause; /* output clause */

  double credit; /* rule credit */

  std::unique_ptr<RuleNode> next; /* next rule to execute */

public:
  RuleNode(clauseNodePtr inputClause,
           clauseNodePtr outputClause, double credit);
  ~RuleNode();
  double getCredit();
  void setNext(ruleNodePtr nextNode);
  double run();
  void accumulateInterfaceImportance(
      std::unordered_map<InterfaceVariable *, double> &inputImportance,
      std::unordered_map<InterfaceVariable *, double> &outputImportance) const;
};
