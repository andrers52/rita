#include <memory.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fstream>
#include <iostream>
#include <sstream> //stringstream
#include <string>
#include <memory>
#include <unordered_map>

#include <clauseNode.hh>
#include <definitions.hh>
#include <evaluator.hh>
#include <expressionNode.hh>
#include <interfaceVariable.hh>
#include <interfaceManager.hh>
#include <range.hh>
#include <ruleNode.hh>
#include <lexer.hh>
#include <parser.hh>

/* ****************************************************************************/
Evaluator::Evaluator(interfaceManagerPtr interfaceManager)
{

  this->maxCredit = 0.0;

  this->interfaceManager = interfaceManager;
}

/* ****************************************************************************/
Evaluator::Evaluator(interfaceManagerPtr interfaceManager,
                     char const *ritaProgFileName,
                     char const *ritaProgContents,
                     inputT inputType)
{

  this->maxCredit = 0.0;

  this->interfaceManager = interfaceManager;

  string fileContents = ritaProgContents; // default case
  vector<string> tokens;
  /* tell flex created scanner where the input comes from */
  fileContents =
      (inputType == FILE_INPUT) ? readFileToString(ritaProgFileName) : ritaProgContents;

  Lexer lexer;
  tokens = lexer.getTokens(fileContents);

  Parser parser;
  parser.parse(tokens, this, interfaceManager);
}

/* ****************************************************************************/
Evaluator::~Evaluator()
{
}

/* ****************************************************************************/
string Evaluator::readFileToString(string fileName)
{
  ifstream inFile;
  inFile.open(fileName); // open input file

  stringstream strStream;
  strStream << inFile.rdbuf(); // read file
  return strStream.str();      // str holds the file contents
}

/* ****************************************************************************/
interfaceManagerPtr Evaluator::getInterfaceManager()
{
  return this->interfaceManager;
}

/* ****************************************************************************/
double Evaluator::eval()
{
  // TODO: CHECK THIS
  // setRawOutput(this->interfaceManager, outputPtr);

#ifdef DEBUG_EVAL_LEVEL_1
  double result = ruleNodeRun(this->rules);
  printf("evaluation result is: %f\n", result);
  return result;
#else
  /* exec rules */
  return this->rules->run();
#endif
}

/******************************************************************************/
void Evaluator::addRule(ruleNodePtr rule)
{
  /* get rule credit (only if positive)*/
  double credit = rule->getCredit();
  if (credit > 0.0)
    this->maxCredit += credit;

  if (!this->rules)
    this->rules.reset(rule); /* add first rule */
  else
  {
    /* add at beginning */
    RuleNode *aux = this->rules.release();
    this->rules.reset(rule);
    rule->setNext(aux); /* add another rule */
  }
}

/******************************************************************************/
std::vector<double> Evaluator::buildInputImportanceVector() const
{
  std::unordered_map<InterfaceVariable *, double> inputImportance;
  std::unordered_map<InterfaceVariable *, double> outputImportance;
  if (this->rules)
  {
    this->rules->accumulateInterfaceImportance(inputImportance, outputImportance);
  }
  return this->interfaceManager->buildRawImportanceVector(INPUT, inputImportance);
}

/******************************************************************************/
std::vector<double> Evaluator::buildOutputImportanceVector() const
{
  std::unordered_map<InterfaceVariable *, double> inputImportance;
  std::unordered_map<InterfaceVariable *, double> outputImportance;
  if (this->rules)
  {
    this->rules->accumulateInterfaceImportance(inputImportance, outputImportance);
  }
  return this->interfaceManager->buildRawImportanceVector(OUTPUT, outputImportance);
}
