#include <assert.h>
#include <cmath>
#include <memory.h>
#include <stdlib.h>
#include <stdio.h>
#include <memory>
#include <unordered_set>

#include <definitions.hh>
#include <range.hh>
#include <interfaceVariable.hh>
#include <interfaceManager.hh>
#include <expressionNode.hh>
#include <clauseNode.hh>
#include <ruleNode.hh>

/******************************************************************************/
RuleNode::RuleNode(clauseNodePtr inputClause,
                   clauseNodePtr outputClause,
                   double credit)
    : inputClause(inputClause),
      outputClause(outputClause),
      credit(credit)
{
}

/******************************************************************************/
RuleNode::~RuleNode()
{
}

/******************************************************************************/
double RuleNode::getCredit()
{
  return this->credit;
}

/******************************************************************************/
void RuleNode::setNext(ruleNodePtr nextNode)
{
  this->next.reset(nextNode);
}

/* ****************************************************************************
; Main evaluation function. define credit to an input/output pair
; this method will recurse to all rules in the list...
; *****************************************************************************/
double RuleNode::run()
{

  double nextRuleCredit = 0.0;

  /* if this is not the last rule run the next one */
  if (this->next != NULL)
  {
    nextRuleCredit = this->next->run();
  }

  /* run this now */
  if (this->inputClause->binLogicRun())
  {
    /* how close to the expected output are we? */
    double ruleCreditFactor =
        /* *** REVIEW *** maybe we should change the name ... */
        this->outputClause->fuzzyLogicRun();
    // Output clauses use reward-only fuzzy scores in [0, 1].
    assert(std::isfinite(ruleCreditFactor));
    assert(ruleCreditFactor >= 0.0 && ruleCreditFactor <= 1.0);

#ifdef DEBUG_EVAL_LEVEL_2
    printf("Rule triggered. Rule credit is %f, correctedness factor is %f and applied credit is %f\n",
           ruleNodeGetCredit(this), ruleCreditFactor,
           (ruleNodeGetCredit(this) *
            ruleCreditFactor));
#endif

    /* rule applies! (to a certain extent...) */
    return (nextRuleCredit +
            (this->credit *
             ruleCreditFactor));
  }
  else
  {
#ifdef DEBUG_EVAL_LEVEL_2
    printf("Rule not triggered. Rule credit is %f and applied credit is %f\n",
           ruleNodeGetCredit(this), ruleNodeGetCredit(this));
#endif

    /* this rule does not apply...*/
    return nextRuleCredit;
  }
}

/******************************************************************************/
void RuleNode::accumulateInterfaceImportance(
    std::unordered_map<InterfaceVariable *, double> &inputImportance,
    std::unordered_map<InterfaceVariable *, double> &outputImportance) const
{
  const double ruleImportance = std::abs(this->credit);

  if (this->inputClause)
  {
    std::unordered_set<InterfaceVariable *> variables;
    this->inputClause->collectReferencedVariables(variables);
    for (InterfaceVariable *variable : variables)
    {
      inputImportance[variable] += ruleImportance;
    }
  }

  if (this->outputClause)
  {
    std::unordered_set<InterfaceVariable *> variables;
    this->outputClause->collectReferencedVariables(variables);
    for (InterfaceVariable *variable : variables)
    {
      outputImportance[variable] += ruleImportance;
    }
  }

  if (this->next)
  {
    this->next->accumulateInterfaceImportance(inputImportance, outputImportance);
  }
}
