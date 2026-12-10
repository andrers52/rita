#pragma once

#include <evaluator.hh>
#include <string>
#include <vector>
#include <map>
#include "definitions.hh"

using namespace std;

class Parser
{
private:
  static std::map<std::string, compareOperatorT> TokenToCompareOperatorT;
  static std::map<std::string, arithmeticOperatorT> TokenToArithmeticOperatorT;

  InterfaceVariable *_parseInterfaceVar(
      const string &varName, interfaceManagerPtr interfaceManager);

  int _parseInterfaceVars(const vector<string> &tokens,
                          interfaceManagerPtr interfaceManager);

  double _parseNumber(
      const vector<string> &tokens,
      const int currentTokensIndex);

  struct TokenLocator
  {
    bool found = false;
    int pos = -1;
    string token = "";
  };
  TokenLocator _getSymbolLocator(
      const vector<string> &tokens,
      const int searchRangeStart,
      const int searchRangeEnd,
      string tokenToFind);

  TokenLocator _getTopLevelSymbolLocator(
      const vector<string> &tokens,
      const int searchRangeStart,
      const int searchRangeEnd,
      const string &tokenToFind);

  TokenLocator _getFirstOfSymbolsLocator(
      const vector<string> &tokens,
      const int searchRangeStart,
      const int searchRangeEnd,
      vector<string> tokensToFind);

  expressionNodePtr _parseExpression(
      const vector<string> &tokens,
      const int tokensStartIndex,
      const int tokensEndIndex,
      interfaceManagerPtr interfaceManager);

  clauseNodePtr _parseClauseParticle(
      const vector<string> &tokens,
      const int tokensStartIndex,
      const int tokensEndIndex,
      interfaceManagerPtr interfaceManager);

  clauseNodePtr _parseClause(
      const vector<string> &tokens,
      const int tokensStartIndex,
      const int tokensEndIndex,
      interfaceManagerPtr interfaceManager,
      string errorMessage = "Clause parsing error");

  evaluatorPtr _parseRules(
      const evaluatorPtr evaluator,
      const vector<string> &tokens,
      const int currentTokensIndex,
      interfaceManagerPtr interfaceManager);

  string _parseIdentifier(string tokenToRead);
  double _readNumber(string tokenToRead);

public:
  void parse(const vector<string> &tokens,
             evaluatorPtr evaluator,
             interfaceManagerPtr interfaceManager);
};
