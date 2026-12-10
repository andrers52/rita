#pragma once

#include <map>
#include <string>
#include <vector>

using namespace std;
class Lexer
{
public:
  // static const string INTEGER_NUMBER_REGEX_STR;
  // static const string FLOAT_NUMBER_REGEX_STR;
  static const string NUMBER_REGEX_STR;
  static const string IDENTIFIER_REGEX_STR;
  static const string STRING_REGEX_STR;
  static const string CHAR_REGEX_STR;

private:
  // static const string INTEGER_NUMBER_REGEX_TOKEN_STR;
  // static const string FLOAT_NUMBER_REGEX_TOKEN_STR;
  static const string NUMBER_REGEX_TOKEN_STR;
  static const string IDENTIFIER_REGEX_TOKEN_STR;
  static const string STRING_REGEX_TOKEN_STR;
  static const string CHAR_REGEX_TOKEN_STR;

  static const map<string, string> string2Token;
  static const map<string, string> regex2Token;

public:
  vector<string> getTokens(string const &stringInput);
  // static bool checkTokenIsIntegerNumber(string const &token);
  // static bool checkTokenIsFloatNumber(string const &token);
  static bool checkTokenIsNumber(string const &token);
  static bool checkTokenIsIdentifier(string const &token);
  static bool checkTokenIsString(string const &token);
  static bool checkTokenIsChar(string const &token);
  // static int getIntegerNumberFromToken(string const &integerNumberToken);
  // static float getFloatNumberFromToken(string const &floatNumberToken);
  static float getNumberFromToken(string const &NumberToken);
  static string getNumberLexemeFromToken(string const &NumberToken);
  static string getIdentifierFromToken(string const &identifierToken);
  static string getStringFromToken(string const &stringToken);
  static char getCharFromToken(string const &charToken);

private:
  string prepareProgramForTokenization(string fileContents);
  bool charIsSpacy(char charInput);
  template <typename T, typename R>
  vector<T> getMapKeys(map<T, R> mapInput);
  bool isSubstring(string stringInput, string substringToTest);
  string findElementContainingSubstring(vector<string> vectorOfPossibleSubstrings, string string2Search);
  string convertRegexToToken(string stringToConvert,
                             map<string, string> regex2Token);
  bool tokenizeRegex(string &stringToTokenize,
                     vector<string> &tokens,
                     map<string, string> const &regex2Token);
  bool tokenizeString(string &stringToTokenize,
                      vector<string> &tokens,
                      map<string, string> string2Token);
};
