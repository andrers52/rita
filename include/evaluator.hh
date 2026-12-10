/* **************************** EVALUATOR ************************************* */

#pragma once

#include <interfaceManager.hh>
#include <memory>
#include <ruleNode.hh>
#include <vector>

/* ****************************************************************************
; Class responsible for applying credit to evolving machines'
; execution result
;**************************************************************************** */
class Evaluator;

typedef Evaluator *evaluatorPtr;
class Evaluator
{
private:
  interfaceManagerPtr interfaceManager;
  std::unique_ptr<RuleNode> rules; /*parsed rules list */
  float maxCredit;
  string readFileToString(string fileName);

public:
  Evaluator(interfaceManagerPtr interfaceManager);
  Evaluator(interfaceManagerPtr interfaceManager,
            char const *ritaProgFileName,
            char const *ritaProgContents,
            inputT inputType);
  ~Evaluator();
  interfaceManagerPtr getInterfaceManager();
  double eval();
  void addRule(ruleNodePtr rule);
  std::vector<double> buildInputImportanceVector() const;
  std::vector<double> buildOutputImportanceVector() const;
};
