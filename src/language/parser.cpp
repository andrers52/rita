/* ************************************************************* */
/* *** RITA LANGUAGE PARSER DEFINITION ************************* */
/* *** NOTE: THIS CODE WILL BE CALLED FROM ********************* */
/* *** EVALUATOR *********************************************** */
/* ************************************************************* */

#include <iostream>
#include <assert.h>
#include <cctype>
#include <limits>
#include <memory>
#include <stdexcept>

#include <clauseNode.hh>
#include <definitions.hh>
#include <evaluator.hh>
#include <expressionNode.hh>
#include <interfaceVariable.hh>
#include <interfaceManager.hh>
#include <lexer.hh>
#include <parser.hh>
#include <range.hh>
#include <ruleNode.hh>

map<string, compareOperatorT> Parser::TokenToCompareOperatorT =
    {{"==", OPERATOR_EQUAL},
     {">", OPERATOR_GREATER_THAN},
     {"<", OPERATOR_LESS_THAN},
     {">=", OPERATOR_GREATER_OR_EQUAL},
     {"<=", OPERATOR_LESS_OR_EQUAL}};
map<string, arithmeticOperatorT> Parser::TokenToArithmeticOperatorT =
    {
        {"+", OPERATOR_PLUS},
        {"-", OPERATOR_MINUS},
        {"*", OPERATOR_TIMES},
        {"/", OPERATOR_DIVISION},
};

namespace
{
int tokenCount(const vector<string> &tokens)
{
  assert(tokens.size() <= static_cast<size_t>(std::numeric_limits<int>::max()) &&
         "Parser token count exceeds supported int range");
  return static_cast<int>(tokens.size());
}

[[noreturn]] void throwParserError(const std::string &message)
{
  throw std::runtime_error(message);
}

[[noreturn]] void throwParserError(const char *message)
{
  throw std::runtime_error(message);
}

std::string tokenSliceToText(const std::vector<std::string> &tokens,
                             int startIndex,
                             int endIndex)
{
  std::string rendered;
  for (int i = startIndex; i < endIndex; ++i)
  {
    if (!rendered.empty())
      rendered += " ";
    if (Lexer::checkTokenIsIdentifier(tokens[i]))
      rendered += Lexer::getIdentifierFromToken(tokens[i]);
    else if (Lexer::checkTokenIsNumber(tokens[i]))
      rendered += Lexer::getNumberLexemeFromToken(tokens[i]);
    else if (tokens[i] == "REAL_TYPE()")
      rendered += "real";
    else if (tokens[i] == "INT_TYPE()")
      rendered += "int";
    else if (tokens[i] == "BOOL_TYPE()")
      rendered += "bool";
    else if (tokens[i] == "CHAR_TYPE()")
      rendered += "char";
    else
      rendered += tokens[i];
  }
  return rendered;
}
} // namespace

string Parser::_parseIdentifier(string tokenToRead)
{
  if (!Lexer::checkTokenIsIdentifier(tokenToRead))
  {
    throwParserError(string("Expected an input/output identifier token, found '") +
                     tokenToRead + "'.");
  }
  string interfaceVarName = Lexer::getIdentifierFromToken(tokenToRead);
#ifdef DEBUG_PARSER_LEVEL_2
  cout << tokenToRead << endl;
#endif
  return interfaceVarName;
}
double Parser::_readNumber(string tokenToRead)
{
  if (!Lexer::checkTokenIsNumber(tokenToRead))
  {
    throwParserError(string("Expected a number token, found '") + tokenToRead + "'.");
  }
  double number = Lexer::getNumberFromToken(tokenToRead);
#ifdef DEBUG_PARSER_LEVEL_2
  cout << tokenToRead << endl;
#endif
  return number;
}

/* ****************************************************************************
; Populates [interfaceManager] with the input section found in tokens
; returns the index of the next position to be read
; *****************************************************************************/
int Parser::_parseInterfaceVars(const vector<string> &tokens,
                                interfaceManagerPtr interfaceManager)
{
  interfaceIOTypeT interfaceTypeBeingRead = INPUT;
  int index = 0;
  const int tokensCount = tokenCount(tokens);
  auto toLower = [](string value) {
    for (char &ch : value)
    {
      ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
    }
    return value;
  };
  auto isContextToken = [&](const string &token) {
    if (token == "CONTEXT_TYPE()")
      return true;
    if (!Lexer::checkTokenIsIdentifier(token))
      return false;
    string identifier = toLower(Lexer::getIdentifierFromToken(token));
    return identifier == "anon_context";
  };
  auto isTypeToken = [&](const string &token) {
    return token == "REAL_TYPE()" ||
           token == "INT_TYPE()" ||
           token == "BOOL_TYPE()" ||
           token == "CHAR_TYPE()";
  };
  auto typeTokenToText = [&](const string &token) {
    if (token == "CHAR_TYPE()")
      return string("char");
    if (token == "BOOL_TYPE()")
      return string("bool");
    if (token == "INT_TYPE()")
      return string("int");
    return string("real");
  };

  assert(!tokens.empty() &&
         tokens[0] == "INPUT_SECTION" &&
         "The program should start with an \'input\' section.");
  index++;

  while (true)
  {
    if (index >= tokensCount)
    {
      throwParserError("Unexpected end of program while parsing interface variables. Missing rules section?");
    }

    if (tokens[index] == "RULES_SECTION")
    {
#ifdef DEBUG_PARSER_LEVEL_1
      cout << "parser: finished reading vars" << endl;
#endif
      index++;
      break;
    }
    if (tokens[index] == "OUTPUT_SECTION")
    {
#ifdef DEBUG_PARSER_LEVEL_1
      cout << "parser: finished reading input vars" << endl;
#endif
      index++;
      interfaceTypeBeingRead = OUTPUT;
    }

    if (Lexer::checkTokenIsIdentifier(tokens[index]) &&
        toLower(Lexer::getIdentifierFromToken(tokens[index])) == "context")
    {
      throwParserError("Use anon_context [N] for unnamed context input.");
    }

    if (isContextToken(tokens[index]))
    {
      if (interfaceTypeBeingRead != INPUT)
        throwParserError("anon_context can only be declared in the input section.");

      if (!(index + 4 < tokensCount &&
            isTypeToken(tokens[index + 1]) &&
            tokens[index + 2] == "[" &&
            tokens[index + 4] == "]" &&
            Lexer::checkTokenIsNumber(tokens[index + 3])))
      {
        throwParserError("Use anon_context <real|int|bool|char> [N] for unnamed context input.");
      }

      double size = Lexer::getNumberFromToken(tokens[index + 3]);
      int sizeInt = static_cast<int>(size);
      if (sizeInt <= 0 || size != static_cast<double>(sizeInt))
        throwParserError("anon_context size must be a positive integer.");

      if (tokens[index + 1] == "CHAR_TYPE()")
      {
        interfaceManager->addAnonCharData((size_t)sizeInt);
      }
      else
      {
        interfaceManager->addAnonNumberData((size_t)sizeInt);
      }

      index += 5;
      continue;
    }

    interfaceValueTypeT valueType = VALUE_REAL;
    string interfaceVarName;
    if (Lexer::checkTokenIsIdentifier(tokens[index]))
    {
      // Required declaration format: <identifier> <type>
      interfaceVarName = _parseIdentifier(tokens[index]);
      index++;

      if (index >= tokensCount || !isTypeToken(tokens[index]))
      {
        string section = interfaceTypeBeingRead == INPUT ? "input" : "output";
        if (index >= tokensCount)
        {
          throwParserError(string("Expected type token after interface variable '") +
                           interfaceVarName +
                           "' in the " + section +
                           " section. Declarations must follow '<identifier> <type>'.");
        }
        throwParserError(string("Expected type token after interface variable '") +
                         interfaceVarName +
                         "' in the " + section +
                         " section, found '" + tokens[index] +
                         "'. Declarations must follow '<identifier> <type>'.");
      }

      if (tokens[index] == "CHAR_TYPE()")
        valueType = VALUE_CHAR;
      else if (tokens[index] == "BOOL_TYPE()")
        valueType = VALUE_BOOL;
      else if (tokens[index] == "INT_TYPE()")
        valueType = VALUE_INT;
      index++;
    }
    else if (isTypeToken(tokens[index]) &&
             index + 1 < tokensCount &&
             Lexer::checkTokenIsIdentifier(tokens[index + 1]))
    {
      string identifier = Lexer::getIdentifierFromToken(tokens[index + 1]);
      string typeText = typeTokenToText(tokens[index]);
      throwParserError(string("Invalid interface declaration order for '") +
                       identifier +
                       "': expected '<identifier> <type>' (for example '" +
                       identifier + " " + typeText +
                       "'), but found '<type> <identifier>'.");
    }
    else if (isTypeToken(tokens[index]))
    {
      string section = interfaceTypeBeingRead == INPUT ? "input" : "output";
      throwParserError(string("Expected interface variable name before type token in the ") +
                       section +
                       " section. Declarations must follow '<identifier> <type>', found '" +
                       tokens[index] + "'.");
    }
    else
    {
      string section = interfaceTypeBeingRead == INPUT ? "input" : "output";
      throwParserError(string("Expected interface variable declaration in the ") +
                       section +
                       " section. Use '<identifier> <type>'. Found '" +
                       tokens[index] + "'.");
    }

    size_t arrayLength = 0;
    std::unique_ptr<Range> rangeP;
    bool parsing = true;
    while (parsing && index < tokensCount)
    {
      if (index + 2 < tokensCount &&
          tokens[index] == "[" &&
          tokens[index + 2] == "]" &&
          Lexer::checkTokenIsNumber(tokens[index + 1]))
      {
        double size = Lexer::getNumberFromToken(tokens[index + 1]);
        int sizeInt = static_cast<int>(size);
        if (sizeInt <= 0 || size != static_cast<double>(sizeInt))
          throwParserError("Array size must be a positive integer.");
        arrayLength = static_cast<size_t>(sizeInt);
        index += 3;
        continue;
      }

      if (index + 4 < tokensCount && tokens[index] == "(")
      {
        double minVal = _readNumber(tokens[index + 1]);
        double maxVal = _readNumber(tokens[index + 3]);
        rangeP = std::make_unique<Range>(minVal, maxVal);
        index += 5;
        continue;
      }

      parsing = false;
    }

    if (rangeP && (valueType == VALUE_CHAR || valueType == VALUE_BOOL))
    {
      throwParserError("Ranges are only supported for real and int types.");
    }

    std::unique_ptr<InterfaceVariable> ifE =
        std::make_unique<InterfaceVariable>(interfaceVarName,
                                            valueType,
                                            interfaceTypeBeingRead,
                                            std::move(rangeP),
                                            arrayLength);

#ifdef DEBUG_PARSER_LEVEL_1
    cout << "parser: found identifier " << interfaceVarName << ", of type: INPUT" << endl;
#endif

    assert(
        interfaceManager->addElement(ifE.release()) &&
        "Couldn\'t add element to interface manager");
  }

  return index;
}

/* ****************************************************************************
; Locate token in the tokens array (if found)
; *****************************************************************************/
Parser::TokenLocator Parser::_getSymbolLocator(
    const vector<string> &tokens,
    const int searchRangeStart,
    const int searchRangeEnd,
    string tokenToFind)
{
  assert(searchRangeStart < searchRangeEnd && "_getSymbolLocator: Invalid search range");
  assert(searchRangeStart >= 0 && "_getSymbolLocator: Invalid search range start");
  assert(searchRangeEnd <= tokenCount(tokens) && "_getSymbolLocator: Invalid search range end");
  TokenLocator result;

  for (int pos = searchRangeStart; pos < searchRangeEnd; pos++)
  {
    if (tokens[pos] == tokenToFind)
    {
      result.found = true;
      result.pos = pos;
      result.token = tokenToFind;
      return result;
    }
  }

  // not found
  return result;
}

Parser::TokenLocator Parser::_getTopLevelSymbolLocator(
    const vector<string> &tokens,
    const int searchRangeStart,
    const int searchRangeEnd,
    const string &tokenToFind)
{
  Parser::TokenLocator result;
  int bracketDepth = 0;
  int parenDepth = 0;

  for (int pos = searchRangeStart; pos < searchRangeEnd; pos++)
  {
    if (tokens[pos] == "[")
      bracketDepth++;
    else if (tokens[pos] == "]")
      bracketDepth = bracketDepth > 0 ? bracketDepth - 1 : 0;
    else if (tokens[pos] == "(")
      parenDepth++;
    else if (tokens[pos] == ")")
      parenDepth = parenDepth > 0 ? parenDepth - 1 : 0;

    if (bracketDepth == 0 && parenDepth == 0 && tokens[pos] == tokenToFind)
    {
      result.found = true;
      result.pos = pos;
      result.token = tokenToFind;
      return result;
    }
  }

  return result;
}

/* ****************************************************************************
; Locate first of the tokens vector in the tokens array (if found)
; *****************************************************************************/
Parser::TokenLocator Parser::_getFirstOfSymbolsLocator(
    const vector<string> &tokens,
    const int searchRangeStart,
    const int searchRangeEnd,
    vector<string> tokensToFind)
{
  assert(tokensToFind.size() > 0 && "_getFirstOfSymbolsLocator: Invalid tokensToFind vector");

  Parser::TokenLocator result;

  for (auto token : tokensToFind)
  {
    result = _getSymbolLocator(tokens, searchRangeStart, searchRangeEnd, token);
    if (result.found)
    {
      return result;
    }
  }
  return result;
}

/* ********************************************************************************
; Parse an interface var from name
; TODO: INTERFACE MANAGER SHOULD PROVIDE A getInterfaceVar from name
; *********************************************************************************/
InterfaceVariable *Parser::_parseInterfaceVar(
    const string &varName, interfaceManagerPtr interfaceManagerP)
{

  // interface_element : TK_IDENTIFIER

  int identifierIndex;

#ifdef DEBUG_PARSER_LEVEL_1
  cout << "adding Identifier: " << varName << " to expression" << endl;
#endif

  /* find interface manager's identifier index */
  if (!interfaceManagerP->getElementIndex(
          &identifierIndex,
          varName))
  { /* name */
#ifdef ERROR_WARNING_LEVEL_1
    cout << "Identifier " << varName << " not found." << endl;
#endif
    throwParserError("Identifier not found");
  }

  return interfaceManagerP->getElement(identifierIndex);
}

/* ********************************************************************************
; Parse an expression (currently) involving interface elements
; *********************************************************************************/
expressionNodePtr Parser::_parseExpression(
    const vector<string> &tokens,
    const int tokensStartIndex,
    const int tokensEndIndex,
    interfaceManagerPtr interfaceManager)
{
  int singleTokenIndex = -1;
  if (tokensStartIndex == tokensEndIndex || tokensStartIndex + 1 == tokensEndIndex)
  {
    singleTokenIndex = tokensStartIndex;
  }

  // expression : TK_NUMBER
  if (singleTokenIndex != -1 && Lexer::checkTokenIsNumber(tokens[singleTokenIndex]))
  {
    auto number = Lexer::getNumberFromToken(tokens[singleTokenIndex]);
#ifdef DEBUG_PARSER_LEVEL_1
    cout << "adding numeric value " << number << " to expression" << endl;
#endif
    return (new ExpressionNode())->startConstant(number);
  };

  // expression : interface_element '[' index ']'
  if (tokensStartIndex + 4 == tokensEndIndex &&
      Lexer::checkTokenIsIdentifier(tokens[tokensStartIndex]) &&
      tokens[tokensStartIndex + 1] == "[" &&
      Lexer::checkTokenIsNumber(tokens[tokensStartIndex + 2]) &&
      tokens[tokensStartIndex + 3] == "]")
  {
    auto interfaceVariableIdentifier = _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[tokensStartIndex]), interfaceManager);
    if (interfaceVariableIdentifier->getValueType() == VALUE_CHAR ||
        interfaceVariableIdentifier->getValueType() == VALUE_BOOL)
      throwParserError("Only real and int arrays can be used in arithmetic expressions.");
    if (!interfaceVariableIdentifier->isArray())
      throwParserError("Indexing is only supported for arrays.");
    double indexValue = Lexer::getNumberFromToken(tokens[tokensStartIndex + 2]);
    int indexInt = static_cast<int>(indexValue);
    if (indexInt < 0 || indexValue != static_cast<double>(indexInt))
      throwParserError("Array index must be a non-negative integer.");
#ifdef DEBUG_PARSER_LEVEL_1
    cout << "adding interface identifier " << interfaceVariableIdentifier << " to expression" << endl;
#endif
    return (new ExpressionNode())->startInterfaceVariableIndex(interfaceVariableIdentifier, (size_t)indexInt);
  }

  // expression : interface_element
  if (singleTokenIndex != -1 && Lexer::checkTokenIsIdentifier(tokens[singleTokenIndex]))
  {
    auto interfaceVariableIdentifier = _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[singleTokenIndex]), interfaceManager);
    if (interfaceVariableIdentifier->getValueType() == VALUE_CHAR ||
        interfaceVariableIdentifier->getValueType() == VALUE_BOOL)
      throwParserError("Only real and int values can be used in arithmetic expressions.");
    if (interfaceVariableIdentifier->isArray())
      throwParserError("Array values must be indexed in arithmetic expressions.");
#ifdef DEBUG_PARSER_LEVEL_1
    cout << "adding interface identifier " << interfaceVariableIdentifier << " to expression" << endl;
#endif
    return (new ExpressionNode())->startInterfaceVariable(interfaceVariableIdentifier);
  };

  // expression : expression
  //                  arithmetic_operator
  //                      expression

  // arithmetic_operator : '+' { $$ = OPERATOR_PLUS; }
  // | '-' { $$ = OPERATOR_MINUS; }
  // | '*' { $$ = OPERATOR_TIMES; }
  // | '/' { $$ = OPERATOR_DIVISION; };

  // TODO: ADD SUPPORT FOR PARENTHESIZED EXPRESSIONS (CURRENTLY ONLY ASSOCIATING FROM LEFT)
  Parser::TokenLocator arithmeticOperatorLoc =
      _getFirstOfSymbolsLocator(
          tokens,
          tokensStartIndex,
          tokensEndIndex,
          {"+",
           "-",
           "*",
           "/"});

  if (!arithmeticOperatorLoc.found)
  {
    throwParserError("Error creating new expression.");
  }

#ifdef DEBUG_PARSER_LEVEL_1
  cout << "found arithmetic operator " << arithmeticOperatorLoc.token << endl;
#endif

  std::unique_ptr<ExpressionNode> expressionA(_parseExpression(tokens,
                                                               tokensStartIndex,
                                                               arithmeticOperatorLoc.pos,
                                                               interfaceManager));
  std::unique_ptr<ExpressionNode> expressionB(_parseExpression(tokens,
                                                               arithmeticOperatorLoc.pos + 1,
                                                               tokensEndIndex,
                                                               interfaceManager));

  return expressionA.release()->addElement(TokenToArithmeticOperatorT[arithmeticOperatorLoc.token], /* compareOperator */
                                           expressionB.release());                                   /* expressionB */
}
/* ********************************************************************************
; Parse a clause particle and return a [clauseNodePtr] with the created clause node
; *********************************************************************************/
clauseNodePtr Parser::_parseClauseParticle(
    const vector<string> &tokens,
    const int tokensStartIndex,
    const int tokensEndIndex,
    interfaceManagerPtr interfaceManager)
{

  auto parseStringOperand = [&](int startIndex, int endIndex, ClauseNode::StringOperand &outOperand) -> bool {
    if (startIndex >= endIndex)
      return false;
    if (startIndex + 1 == endIndex)
    {
      if (Lexer::checkTokenIsString(tokens[startIndex]))
      {
        outOperand.isLiteral = true;
        outOperand.literal = Lexer::getStringFromToken(tokens[startIndex]);
        return true;
      }
      if (Lexer::checkTokenIsChar(tokens[startIndex]))
      {
        outOperand.isLiteral = true;
        outOperand.literal = string(1, Lexer::getCharFromToken(tokens[startIndex]));
        return true;
      }
      if (Lexer::checkTokenIsIdentifier(tokens[startIndex]))
      {
        auto interfaceVar = _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[startIndex]), interfaceManager);
        if (interfaceVar->getValueType() != VALUE_CHAR)
          return false;
        outOperand.interfaceVariable = interfaceVar;
        outOperand.isLiteral = false;
        outOperand.hasSlice = false;
        return true;
      }
      return false;
    }

    if (startIndex + 4 == endIndex &&
        Lexer::checkTokenIsIdentifier(tokens[startIndex]) &&
        tokens[startIndex + 1] == "[" &&
        Lexer::checkTokenIsNumber(tokens[startIndex + 2]) &&
        tokens[startIndex + 3] == "]")
    {
      auto interfaceVar = _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[startIndex]), interfaceManager);
      if (interfaceVar->getValueType() != VALUE_CHAR)
        return false;
      if (!interfaceVar->isArray())
        throwParserError("Indexing is only supported for arrays.");
      double indexValue = Lexer::getNumberFromToken(tokens[startIndex + 2]);
      int indexInt = static_cast<int>(indexValue);
      if (indexInt < 0 || indexValue != static_cast<double>(indexInt))
        throwParserError("Array index must be a non-negative integer.");
      if (indexInt >= (int)interfaceVar->getArrayLength())
        throwParserError("Array index out of bounds.");
      outOperand.interfaceVariable = interfaceVar;
      outOperand.isLiteral = false;
      outOperand.hasSlice = true;
      outOperand.sliceStart = indexInt;
      outOperand.sliceEnd = indexInt + 1;
      return true;
    }

    if (startIndex + 6 == endIndex &&
        Lexer::checkTokenIsIdentifier(tokens[startIndex]) &&
        tokens[startIndex + 1] == "[" &&
        Lexer::checkTokenIsNumber(tokens[startIndex + 2]) &&
        tokens[startIndex + 3] == ":" &&
        Lexer::checkTokenIsNumber(tokens[startIndex + 4]) &&
        tokens[startIndex + 5] == "]")
    {
      auto interfaceVar = _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[startIndex]), interfaceManager);
      if (interfaceVar->getValueType() != VALUE_CHAR)
        return false;
      if (!interfaceVar->isArray())
        throwParserError("Slicing is only supported for arrays.");
      double startValue = Lexer::getNumberFromToken(tokens[startIndex + 2]);
      double endValue = Lexer::getNumberFromToken(tokens[startIndex + 4]);
      int startInt = static_cast<int>(startValue);
      int endInt = static_cast<int>(endValue);
      if (startInt < 0 || endInt < 0 || startValue != static_cast<double>(startInt) || endValue != static_cast<double>(endInt))
        throwParserError("Slice bounds must be non-negative integers.");
      if (endInt < startInt)
        throwParserError("Slice end must be greater than or equal to start.");
      if (endInt > (int)interfaceVar->getArrayLength())
        throwParserError("Slice end is out of bounds.");
      outOperand.interfaceVariable = interfaceVar;
      outOperand.isLiteral = false;
      outOperand.hasSlice = true;
      outOperand.sliceStart = startInt;
      outOperand.sliceEnd = endInt;
      return true;
    }

    return false;
  };

  auto operandHasLiteral = [&](int startIndex, int endIndex) -> bool {
    for (int i = startIndex; i < endIndex; i++)
    {
      if (Lexer::checkTokenIsString(tokens[i]) || Lexer::checkTokenIsChar(tokens[i]))
        return true;
    }
    return false;
  };

  // clause_particle : TK_OPERATOR_NOT clause_particle
  Parser::TokenLocator operatorLoc = _getSymbolLocator(tokens, tokensStartIndex, tokensEndIndex, "!");
  if (operatorLoc.found)
  {
    /* apply NOT */
    clauseNodePtr clauseNode = _parseClauseParticle(
        tokens,
        operatorLoc.pos + 1,
        tokensEndIndex,
        interfaceManager);

    return clauseNode->setIsNegated(true);
  }

  // clause_particle : TK_DONT_CARE
  Parser::TokenLocator dontCareLoc = _getSymbolLocator(tokens, tokensStartIndex, tokensEndIndex, "DONT_CARE");
  if (dontCareLoc.found)
  {
    return (new ClauseNode())->startDontCare();
  }

  // clause_particle : variance_type '(' interface_element ')'
  // variance_type : TK_INCREASE | TK_DECREASE
  Parser::TokenLocator varianceTypeOperatorLoc =
      _getFirstOfSymbolsLocator(tokens, tokensStartIndex, tokensEndIndex, {"INCREASE", "DECREASE"});

  if (varianceTypeOperatorLoc.found)
  {
    // increase or decrease (0), '(' (1) + varName (2)
    auto interfaceVariableTokenPosition = tokensStartIndex + 2;
    auto identifierName = Lexer::getIdentifierFromToken(tokens[interfaceVariableTokenPosition]);
    auto interfaceVar = _parseInterfaceVar(identifierName,
                                           interfaceManager);
    if (interfaceVar->getValueType() == VALUE_CHAR ||
        interfaceVar->getValueType() == VALUE_BOOL ||
        interfaceVar->isArray())
      throwParserError("Variance operators only support real and int scalars.");
    return (new ClauseNode())->startVariance(
        /* variance type */
        varianceTypeOperatorLoc.token == "INCREASE" ? VARIANCE_OP_INCREASE : VARIANCE_OP_DECREASE, interfaceVar); /* data element */
  }

  if (tokensStartIndex < tokensEndIndex && tokens[tokensStartIndex] == "CONTAINS")
  {
    if (tokensStartIndex + 3 >= tokensEndIndex || tokens[tokensStartIndex + 1] != "(" || tokens[tokensEndIndex - 1] != ")")
      throwParserError("Invalid contains syntax.");

    int argsStart = tokensStartIndex + 2;
    int argsEnd = tokensEndIndex - 1;
    Parser::TokenLocator commaLoc = _getTopLevelSymbolLocator(tokens, argsStart, argsEnd, ",");
    if (!commaLoc.found)
      throwParserError("contains requires two arguments.");

    ClauseNode::StringOperand stringA;
    ClauseNode::StringOperand stringB;
    if (!parseStringOperand(argsStart, commaLoc.pos, stringA) ||
        !parseStringOperand(commaLoc.pos + 1, argsEnd, stringB))
    {
      throwParserError("contains requires string operands.");
    }

    return (new ClauseNode())->startContains(stringA, stringB);
  }

  if (tokensStartIndex + 1 == tokensEndIndex &&
      Lexer::checkTokenIsIdentifier(tokens[tokensStartIndex]))
  {
    auto interfaceVar =
        _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[tokensStartIndex]),
                           interfaceManager);
    if (interfaceVar->getValueType() == VALUE_BOOL)
      return (new ClauseNode())->startBooleanValue(interfaceVar);
  }

  if (tokensStartIndex + 4 == tokensEndIndex &&
      Lexer::checkTokenIsIdentifier(tokens[tokensStartIndex]) &&
      tokens[tokensStartIndex + 1] == "[" &&
      Lexer::checkTokenIsNumber(tokens[tokensStartIndex + 2]) &&
      tokens[tokensStartIndex + 3] == "]")
  {
    auto interfaceVar =
        _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[tokensStartIndex]),
                           interfaceManager);
    if (interfaceVar->getValueType() == VALUE_BOOL)
    {
      if (!interfaceVar->isArray())
        throwParserError("Indexing is only supported for arrays.");
      double indexValue = Lexer::getNumberFromToken(tokens[tokensStartIndex + 2]);
      int indexInt = static_cast<int>(indexValue);
      if (indexInt < 0 || indexValue != static_cast<double>(indexInt))
        throwParserError("Array index must be a non-negative integer.");
      return (new ClauseNode())->startBooleanValue(interfaceVar, true, (size_t)indexInt);
    }
  }

  // clause_particle : expression compare_operator expression
  // compare_operator : TK_OPERATOR_EQUAL { $$ = OPERATOR_EQUAL; }
  // | TK_OPERATOR_GREATER_THAN { $$ = OPERATOR_GREATER_THAN; }
  // | TK_OPERATOR_LESS_THAN { $$ = OPERATOR_LESS_THAN; }
  // | TK_OPERATOR_GREATER_OR_EQUAL { $$ = OPERATOR_GREATER_OR_EQUAL; }
  // | TK_OPERATOR_LESS_OR_EQUAL { $$ = OPERATOR_LESS_OR_EQUAL; };

  Parser::TokenLocator compareOperatorLoc =
      _getFirstOfSymbolsLocator(
          tokens,
          tokensStartIndex,
          tokensEndIndex,
          {"==",
           ">",
           "<",
           ">=",
           "<="});

  if (!compareOperatorLoc.found)
  {
    throwParserError("Error creating new clause.");
  }

#ifdef DEBUG_PARSER_LEVEL_1
  cout << "found clause operator " << compareOperatorLoc.token << endl;
#endif

  ClauseNode::StringOperand stringA;
  ClauseNode::StringOperand stringB;
  bool leftIsString = parseStringOperand(tokensStartIndex, compareOperatorLoc.pos, stringA);
  bool rightIsString = parseStringOperand(compareOperatorLoc.pos + 1, tokensEndIndex, stringB);
  bool leftHasLiteral = operandHasLiteral(tokensStartIndex, compareOperatorLoc.pos);
  bool rightHasLiteral = operandHasLiteral(compareOperatorLoc.pos + 1, tokensEndIndex);

  if (compareOperatorLoc.token == "==" && (leftIsString || rightIsString || leftHasLiteral || rightHasLiteral))
  {
    if (!leftIsString || !rightIsString)
      throwParserError("String comparison requires string operands.");
    return (new ClauseNode())->startStringComparison(
        stringA,
        stringB,
        TokenToCompareOperatorT[compareOperatorLoc.token]);
  }

  if (leftIsString || rightIsString || leftHasLiteral || rightHasLiteral)
  {
    throwParserError("Only '==' is supported for string comparisons.");
  }

  auto parseComparableOperand = [&](int startIndex,
                                    int endIndex) -> std::unique_ptr<ExpressionNode> {
    if (startIndex + 1 == endIndex &&
        Lexer::checkTokenIsIdentifier(tokens[startIndex]))
    {
      auto interfaceVariableIdentifier =
          _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[startIndex]),
                             interfaceManager);
      if (interfaceVariableIdentifier->getValueType() == VALUE_BOOL)
      {
        if (interfaceVariableIdentifier->isArray())
          throwParserError("Array values must be indexed in arithmetic expressions.");
        return std::unique_ptr<ExpressionNode>(
            (new ExpressionNode())->startInterfaceVariable(
                interfaceVariableIdentifier));
      }
    }

    if (startIndex + 4 == endIndex &&
        Lexer::checkTokenIsIdentifier(tokens[startIndex]) &&
        tokens[startIndex + 1] == "[" &&
        Lexer::checkTokenIsNumber(tokens[startIndex + 2]) &&
        tokens[startIndex + 3] == "]")
    {
      auto interfaceVariableIdentifier =
          _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[startIndex]),
                             interfaceManager);
      if (interfaceVariableIdentifier->getValueType() == VALUE_BOOL)
      {
        if (!interfaceVariableIdentifier->isArray())
          throwParserError("Indexing is only supported for arrays.");
        double indexValue = Lexer::getNumberFromToken(tokens[startIndex + 2]);
        int indexInt = static_cast<int>(indexValue);
        if (indexInt < 0 || indexValue != static_cast<double>(indexInt))
          throwParserError("Array index must be a non-negative integer.");
        return std::unique_ptr<ExpressionNode>(
            (new ExpressionNode())->startInterfaceVariableIndex(
                interfaceVariableIdentifier, (size_t)indexInt));
      }
    }

    return std::unique_ptr<ExpressionNode>(
        _parseExpression(tokens, startIndex, endIndex, interfaceManager));
  };

  std::unique_ptr<ExpressionNode> expressionA(
      parseComparableOperand(tokensStartIndex, compareOperatorLoc.pos));
  std::unique_ptr<ExpressionNode> expressionB(
      parseComparableOperand(compareOperatorLoc.pos + 1, tokensEndIndex));

  auto boolOperandType = [&](int startIndex, int endIndex) -> interfaceValueTypeT {
    if (startIndex + 1 == endIndex &&
        Lexer::checkTokenIsIdentifier(tokens[startIndex]))
    {
      auto interfaceVar =
          _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[startIndex]),
                             interfaceManager);
      return interfaceVar->getValueType();
    }
    if (startIndex + 4 == endIndex &&
        Lexer::checkTokenIsIdentifier(tokens[startIndex]) &&
        tokens[startIndex + 1] == "[" &&
        Lexer::checkTokenIsNumber(tokens[startIndex + 2]) &&
        tokens[startIndex + 3] == "]")
    {
      auto interfaceVar =
          _parseInterfaceVar(Lexer::getIdentifierFromToken(tokens[startIndex]),
                             interfaceManager);
      return interfaceVar->getValueType();
    }
    return VALUE_REAL;
  };

  interfaceValueTypeT leftType = boolOperandType(tokensStartIndex, compareOperatorLoc.pos);
  interfaceValueTypeT rightType = boolOperandType(compareOperatorLoc.pos + 1, tokensEndIndex);
  bool leftIsBool = leftType == VALUE_BOOL;
  bool rightIsBool = rightType == VALUE_BOOL;
  if (leftIsBool != rightIsBool)
  {
    throwParserError(string("Bool comparisons require bool operands on both sides. Offending clause: '") +
                     tokenSliceToText(tokens, tokensStartIndex, tokensEndIndex) + "'.");
  }

  return (new ClauseNode())->startComparison(expressionA.release(),                                        /* expressionA */
                                             expressionB.release(),                                        /* expressionB */
                                             TokenToCompareOperatorT[compareOperatorLoc.token]); /* compareOperator */
}

/* ****************************************************************************
; Parse a clause and return a [clauseNodePtr] with the created clause node
; *****************************************************************************/
clauseNodePtr Parser::_parseClause(
    const vector<string> &tokens,
    const int tokensStartIndex,
    const int tokensEndIndex,
    interfaceManagerPtr interfaceManager,
    const string errorMessage)
{
  (void)errorMessage;

  // clause : clause_particle logic_connector clause_particle
  // logic_connector : TK_OPERATOR_AND | TK_OPERATOR_OR
  Parser::TokenLocator andLoc =
      _getTopLevelSymbolLocator(tokens, tokensStartIndex, tokensEndIndex, "&&");
  Parser::TokenLocator orLoc =
      _getTopLevelSymbolLocator(tokens, tokensStartIndex, tokensEndIndex, "||");
  Parser::TokenLocator logicConectorLoc;
  if (andLoc.found && orLoc.found)
  {
    logicConectorLoc = andLoc.pos < orLoc.pos ? andLoc : orLoc;
  }
  else if (andLoc.found)
  {
    logicConectorLoc = andLoc;
  }
  else if (orLoc.found)
  {
    logicConectorLoc = orLoc;
  }

  if (logicConectorLoc.found)
  {
    /* add "and|or" clause */
    std::unique_ptr<ClauseNode> clauseNode1(_parseClause(
        tokens,
        tokensStartIndex,
        logicConectorLoc.pos,
        interfaceManager,
        errorMessage));
    std::unique_ptr<ClauseNode> clauseNode2(_parseClause(
        tokens,
        logicConectorLoc.pos + 1,
        tokensEndIndex,
        interfaceManager,
        errorMessage));

    return logicConectorLoc.token == "&&" ? clauseNode1.release()->addNodeAND(clauseNode2.release())
                                          : clauseNode1.release()->addNodeOR(clauseNode2.release());
  }

  // clause : clause_particle { $$ = $1; };
  return _parseClauseParticle(
      tokens,
      tokensStartIndex,
      tokensEndIndex,
      interfaceManager);
}

/* ****************************************************************************
; Populates [evaluator] with parsed rules
; currentTokensIndex gives the position of the first rule in the
; tokens array.
; *****************************************************************************/
evaluatorPtr Parser::_parseRules(
    const evaluatorPtr evaluator,
    const vector<string> &tokens,
    const int currentTokensIndex,
    interfaceManagerPtr interfaceManager)
{
  int tokensIndex = currentTokensIndex;
  const int tokensCount = tokenCount(tokens);

#ifdef DEBUG_PARSER_LEVEL_1
  cout << "Parsing rules" << endl;
#endif

  while (tokensIndex < tokensCount)
  {
    // clauses separator
    Parser::TokenLocator arrowTokenLoc = _getSymbolLocator(tokens, tokensIndex, tokensCount, "->");
    assert(arrowTokenLoc.found &&
           "Antecedent and consequent arrow clause separator not found");
    // clauses and credit separator
    Parser::TokenLocator commaTokenLoc = _getTopLevelSymbolLocator(tokens, tokensIndex, tokensCount, ":");
    assert(commaTokenLoc.found &&
           "Rule credit comma separator not found");

    std::unique_ptr<ClauseNode> antecedent(_parseClause(tokens, tokensIndex, arrowTokenLoc.pos, interfaceManager, "Antecedent clause not found."));
    tokensIndex = arrowTokenLoc.pos;
    tokensIndex++; // move pointer to next clause
    std::unique_ptr<ClauseNode> consequent(_parseClause(tokens, tokensIndex, commaTokenLoc.pos, interfaceManager, "Consequent clause not found."));
    tokensIndex = commaTokenLoc.pos;
    tokensIndex++; // move pointer to credit
    double credit = Lexer::getNumberFromToken(tokens[tokensIndex]);
    tokensIndex++; // move pointer to next rule

    std::unique_ptr<RuleNode> rule(new RuleNode(antecedent.release(), /* scenario/input Clause  */
                                                consequent.release(), /* action/output Clause */
                                                credit /* value */));
    evaluator->addRule(rule.release());
  }
  return evaluator;
}
/* ****************************************************************************
; Read lexer generated tokens and modifies evaluator and
; interface manager accordingly
; *****************************************************************************/
void Parser::parse(
    const vector<string> &tokens,
    evaluatorPtr evaluator,
    interfaceManagerPtr interfaceManager)
{
  try
  {
    _parseInterfaceVars(tokens, interfaceManager);
    Parser::TokenLocator rulesLoc = _getSymbolLocator(tokens, 0, tokenCount(tokens), "RULES_SECTION");
    assert(rulesLoc.found &&
           "Error: rules section not found");
    // rulesLoc.pos + 1 -> start of first rule
    _parseRules(evaluator, tokens, rulesLoc.pos + 1, interfaceManager);

#ifdef DEBUG_PARSER_LEVEL_1
    cout << "DONE! :)" << endl;
#endif
  }
  catch (const std::exception &errorMessage)
  {
    cout << errorMessage.what() << endl;
    throw;
  }
}
