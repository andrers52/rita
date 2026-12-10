#include <fstream>
#include <iostream>
#include <sstream> //stringstream
#include <regex>
#include <stdexcept>
#include <string>
#include <cctype>
#include <unordered_map>
#include <utility>

#include <lexer.hh>

namespace
{
// A pattern compiled once per thread and reused. Building a std::regex is far
// costlier than matching with it, and the lexer runs once for every individual
// of a population, on the evolver's worker threads: thread_local keeps the
// cache free of locks.
const std::regex &cachedRegex(const std::string &pattern)
{
  thread_local std::unordered_map<std::string, std::regex> compiled;
  auto found = compiled.find(pattern);
  if (found == compiled.end())
    found = compiled.emplace(pattern, std::regex{pattern}).first;
  return found->second;
}
} // namespace

// const string Lexer::INTEGER_NUMBER_REGEX_STR = "(-?\\d+)";
// const string Lexer::FLOAT_NUMBER_REGEX_STR = "(-?\\d*\\.\\d+)";
const string Lexer::NUMBER_REGEX_STR = "(-?\\d*\\.?\\d+?)";
const string Lexer::IDENTIFIER_REGEX_STR = "([a-zA-Z_][a-zA-Z_0-9]*)";
const string Lexer::STRING_REGEX_STR = "\"((?:[^\"\\\\]|\\\\.)*)\"";
const string Lexer::CHAR_REGEX_STR = "'((?:[^'\\\\]|\\\\.)*)'";

// const string Lexer::INTEGER_NUMBER_REGEX_TOKEN_STR = "INTEGER_NUMBER\\((-?\\d+)\\)";
// const string Lexer::FLOAT_NUMBER_REGEX_TOKEN_STR = "FLOAT_NUMBER\\((-?\\d*\\.?\\d+)\\)";
const string Lexer::NUMBER_REGEX_TOKEN_STR = "NUMBER\\((-?\\d*\\.?\\d+?)\\)";
const string Lexer::IDENTIFIER_REGEX_TOKEN_STR = "IDENTIFIER\\(([a-zA-Z_][a-zA-Z_0-9]*)\\)";
const string Lexer::STRING_REGEX_TOKEN_STR = "STRING\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)";
const string Lexer::CHAR_REGEX_TOKEN_STR = "CHAR\\('((?:[^'\\\\]|\\\\.)*)'\\)";

const map<string, string> Lexer::string2Token = {
    {"input", "INPUT_SECTION"},
    {"output", "OUTPUT_SECTION"},
    {"rules", "RULES_SECTION"},
    {"increase", "INCREASE"},
    {"decrease", "DECREASE"},
    {"dontcare", "DONT_CARE"},
    {"contains", "CONTAINS"},
    {"->", "->"},
    {":", ":"},
    {"==", "=="},
    {">", ">"},
    {"<", "<"},
    {">=", ">="},
    {"<=", "<="},
    {"!", "!"},
    {"&&", "&&"},
    {"||", "||"},
    {"+", "+"},
    {"*", "*"},
    {"/", "/"},
    {"(", "("},
    {")", ")"},
    {"[", "["},
    {"]", "]"},
    {",", ","},
    {"real", "REAL_TYPE()"},
    {"number", "REAL_TYPE()"},
    {"int", "INT_TYPE()"},
    {"bool", "BOOL_TYPE()"},
    {"anon_context", "CONTEXT_TYPE()"},
    {"char", "CHAR_TYPE()"},
};

const map<string, string> Lexer::regex2Token = {
    // {INTEGER_NUMBER_REGEX_STR, "INTEGER_NUMBER($1)"}, // disambiguate "-" from "->"
    // {FLOAT_NUMBER_REGEX_STR, "FLOAT_NUMBER($1)"},
    {NUMBER_REGEX_STR, "NUMBER($1)"},
    {IDENTIFIER_REGEX_STR, "IDENTIFIER($1)"},
};

string Lexer::prepareProgramForTokenization(string fileContents)
{
  // eliminate multi-line comments
  fileContents = regex_replace(fileContents, cachedRegex("/\\*(.|[\\r\\n])*?\\*/"), "");

  // eliminate single line comments
  fileContents = regex_replace(fileContents, cachedRegex("//.*?[\\n|\\r|\\v]"), "");

  // substitute sequences of spaces and tabs by single spaces
  fileContents = regex_replace(fileContents, cachedRegex("[ |\\t]+"), " ");

  // remove space at begining of lines
  fileContents = regex_replace(fileContents, cachedRegex("[\\n|\\r|\\v] "), "\n");

  // coalesce new lines
  fileContents = regex_replace(fileContents, cachedRegex("[\\n|\\r|\\v]+"), "\n");

  return fileContents;
}

// char is space, tab or new line
bool Lexer::charIsSpacy(char charInput)
{
  return regex_match(string(1, charInput), cachedRegex("\\s"));
}

template <typename T, typename R>
vector<T> Lexer::getMapKeys(map<T, R> mapInput)
{
  vector<T> keys;
  for (const auto &[key, ignoredValue] : mapInput)
  {
    keys.push_back(key);
  }
  return keys;
}

bool Lexer::isSubstring(string stringInput, string substringToTest)
{
  return (substringToTest.find(stringInput) != string::npos);
}

// return "" if nothing found
string Lexer::findElementContainingSubstring(vector<string> vectorOfPossibleSubstrings, string string2Search)
{
  if (!string2Search.length())
    return "";

  for (auto &string2Test : vectorOfPossibleSubstrings)
    if (isSubstring(string2Test, string2Search))
      return string2Test;
  return "";
}

// find suitable regex to convert and apply conversion
// return conversion or "" if nothing found
string Lexer::convertRegexToToken(string stringToConvert,
                                  map<string, string> regex2Token)
{
  auto result = "";
  auto keys = getMapKeys<string, string>(regex2Token);
  for (const auto &key : keys)
  {
    if (regex_match(stringToConvert, cachedRegex(key)))
      return regex_replace(stringToConvert, cachedRegex("^" + key + "$"), regex2Token[key]);
  }
  return result;
}

bool Lexer::tokenizeRegex(string &stringToTokenize,
                          vector<string> &tokens,
                          map<string, string> const &regex2Token)
{
  auto result = convertRegexToToken(stringToTokenize, regex2Token);
  if (result == "")
    return false;
  tokens.push_back(convertRegexToToken(stringToTokenize, regex2Token));
  stringToTokenize.clear();
  return true;
}

bool Lexer::tokenizeString(string &stringToTokenize,
                           vector<string> &tokens,
                           map<string, string> string2Token)
{
  if (string2Token.find(stringToTokenize) == string2Token.end())
    return false;

  auto result = string2Token[stringToTokenize];
  tokens.push_back(result);
  stringToTokenize.clear();
  return true;
}

vector<string> Lexer::getTokens(string const &stringInput)
{

  vector<string> tokens;
  string stringToTokenize;
  bool inLineComment = false;
  bool inBlockComment = false;
  size_t tokenStartIndex = 0;
  size_t blockCommentStartIndex = 0;

  auto getLineAndColumn = [&](size_t index) {
    size_t line = 1;
    size_t column = 1;
    for (size_t pos = 0; pos < index && pos < stringInput.size(); pos++)
    {
      if (stringInput[pos] == '\n')
      {
        line++;
        column = 1;
      }
      else
      {
        column++;
      }
    }
    return std::make_pair(line, column);
  };

  auto buildErrorMessage = [&](size_t index, const string &details) {
    auto [line, column] = getLineAndColumn(index);
    return string("Lexer error at line ") + to_string(line) +
           ", column " + to_string(column) + ": " + details;
  };

  auto flushToken = [&]() {
    if (!stringToTokenize.length())
      return;
    if (!tokenizeString(stringToTokenize, tokens, string2Token) &&
        !tokenizeRegex(stringToTokenize, tokens, regex2Token))
    {
      throw std::runtime_error(buildErrorMessage(tokenStartIndex,
                                                 string("unrecognized token '") +
                                                     stringToTokenize + "'."));
    }
  };

  auto canStartSignedNumber = [&]() {
    if (!stringToTokenize.empty())
      return false;
    if (tokens.empty())
      return true;
    const string &last = tokens.back();
    return last == "(" || last == "[" || last == "," || last == ":" ||
           last == "->" || last == "==" || last == ">=" || last == "<=" ||
           last == ">" || last == "<" || last == "&&" || last == "||" ||
           last == "+" || last == "-" || last == "*" || last == "/" || last == "!";
  };

  for (size_t i = 0; i < stringInput.size(); i++)
  {
    char readChar = stringInput[i];
    char nextChar = (i + 1 < stringInput.size()) ? stringInput[i + 1] : '\0';

    if (inLineComment)
    {
      if (readChar == '\n' || readChar == '\r')
        inLineComment = false;
      continue;
    }

    if (inBlockComment)
    {
      if (readChar == '*' && nextChar == '/')
      {
        inBlockComment = false;
        i++;
      }
      continue;
    }

    if (readChar == '/' && nextChar == '/')
    {
      flushToken();
      inLineComment = true;
      i++;
      continue;
    }

    if (readChar == '/' && nextChar == '*')
    {
      flushToken();
      inBlockComment = true;
      blockCommentStartIndex = i;
      i++;
      continue;
    }

    if (charIsSpacy(readChar))
    {
      flushToken();
      continue;
    }

    if (readChar == '"')
    {
      flushToken();
      size_t literalStartIndex = i;
      string literal;
      literal += readChar;
      bool escaped = false;
      i++;
      for (; i < stringInput.size(); i++)
      {
        char ch = stringInput[i];
        literal += ch;
        if (escaped)
        {
          escaped = false;
          continue;
        }
        if (ch == '\\')
        {
          escaped = true;
          continue;
        }
        if (ch == '"')
        {
          break;
        }
      }
      if (literal.back() != '"')
      {
        throw std::runtime_error(buildErrorMessage(literalStartIndex,
                                                   "unterminated string literal."));
      }
      tokens.push_back("STRING(" + literal + ")");
      continue;
    }

    if (readChar == '\'')
    {
      flushToken();
      size_t literalStartIndex = i;
      string literal;
      literal += readChar;
      bool escaped = false;
      i++;
      for (; i < stringInput.size(); i++)
      {
        char ch = stringInput[i];
        literal += ch;
        if (escaped)
        {
          escaped = false;
          continue;
        }
        if (ch == '\\')
        {
          escaped = true;
          continue;
        }
        if (ch == '\'')
        {
          break;
        }
      }
      if (literal.back() != '\'')
      {
        throw std::runtime_error(buildErrorMessage(literalStartIndex,
                                                   "unterminated char literal."));
      }
      tokens.push_back("CHAR(" + literal + ")");
      continue;
    }

    if (i + 1 < stringInput.size())
    {
      string twoChars;
      twoChars += readChar;
      twoChars += nextChar;
      if (twoChars == "->" || twoChars == "==" || twoChars == ">=" || twoChars == "<=" ||
          twoChars == "&&" || twoChars == "||")
      {
        flushToken();
        tokens.push_back(twoChars);
        i++;
        continue;
      }
    }

    if (readChar == '-' && canStartSignedNumber() &&
        (isdigit(static_cast<unsigned char>(nextChar)) || nextChar == '.'))
    {
      if (stringToTokenize.empty())
        tokenStartIndex = i;
      stringToTokenize += readChar;
      continue;
    }

    if (readChar == '-' || readChar == '+' || readChar == '*' || readChar == '/' ||
        readChar == '(' || readChar == ')' || readChar == '[' || readChar == ']' ||
        readChar == ',' || readChar == ':' || readChar == '>' || readChar == '<' || readChar == '!')
    {
      flushToken();
      tokens.push_back(string(1, readChar));
      continue;
    }

    if (stringToTokenize.empty())
      tokenStartIndex = i;
    stringToTokenize += readChar;
  }

  if (inBlockComment)
  {
    throw std::runtime_error(buildErrorMessage(blockCommentStartIndex,
                                               "unterminated block comment (missing '*/')."));
  }

  flushToken();
  return tokens;
}

// bool Lexer::checkTokenIsIntegerNumber(string const &token)
// {
//   return regex_match(token, cachedRegex(Lexer::INTEGER_NUMBER_REGEX_TOKEN_STR));
// }
// bool Lexer::checkTokenIsFloatNumber(string const &token)
// {
//   return regex_match(token, cachedRegex(Lexer::FLOAT_NUMBER_REGEX_TOKEN_STR));
// }
bool Lexer::checkTokenIsNumber(string const &token)
{
  return regex_match(token, cachedRegex(Lexer::NUMBER_REGEX_TOKEN_STR));
}

bool Lexer::checkTokenIsIdentifier(string const &token)
{
  return regex_match(token, cachedRegex(Lexer::IDENTIFIER_REGEX_TOKEN_STR));
}
bool Lexer::checkTokenIsString(string const &token)
{
  return regex_match(token, cachedRegex(Lexer::STRING_REGEX_TOKEN_STR));
}
bool Lexer::checkTokenIsChar(string const &token)
{
  return regex_match(token, cachedRegex(Lexer::CHAR_REGEX_TOKEN_STR));
}
// int Lexer::getIntegerNumberFromToken(string const &integernumberToken)
// {
//   return atoi(regex_replace(integernumberToken, cachedRegex(Lexer::INTEGER_NUMBER_REGEX_TOKEN_STR), "$1"));
// }
// float Lexer::getFloatNumberFromToken(string const &floatNumberToken)
// {
//   return atof(regex_replace(floatNumberToken, cachedRegex(Lexer::FLOAT_NUMBER_REGEX_TOKEN_STR), "$1"));
// }
float Lexer::getNumberFromToken(string const &NumberToken)
{
  return atof(regex_replace(NumberToken, cachedRegex(Lexer::NUMBER_REGEX_TOKEN_STR), "$1").c_str());
}

string Lexer::getNumberLexemeFromToken(string const &NumberToken)
{
  return regex_replace(NumberToken, cachedRegex(Lexer::NUMBER_REGEX_TOKEN_STR), "$1");
}

string Lexer::getIdentifierFromToken(string const &identifierToken)
{
  return regex_replace(identifierToken, cachedRegex(Lexer::IDENTIFIER_REGEX_TOKEN_STR), "$1");
}

static string unescapeStringValue(const string &value)
{
  string unescaped;
  unescaped.reserve(value.size());
  for (size_t i = 0; i < value.size(); i++)
  {
    char ch = value[i];
    if (ch != '\\' || i + 1 >= value.size())
    {
      unescaped += ch;
      continue;
    }
    char next = value[i + 1];
    switch (next)
    {
    case 'n':
      unescaped += '\n';
      break;
    case 'r':
      unescaped += '\r';
      break;
    case 't':
      unescaped += '\t';
      break;
    case '0':
      unescaped += '\0';
      break;
    case '\\':
      unescaped += '\\';
      break;
    case '"':
      unescaped += '"';
      break;
    case '\'':
      unescaped += '\'';
      break;
    default:
      unescaped += next;
      break;
    }
    i++;
  }
  return unescaped;
}

string Lexer::getStringFromToken(string const &stringToken)
{
  string rawValue = regex_replace(stringToken, cachedRegex(Lexer::STRING_REGEX_TOKEN_STR), "$1");
  return unescapeStringValue(rawValue);
}

char Lexer::getCharFromToken(string const &charToken)
{
  string rawValue = regex_replace(charToken, cachedRegex(Lexer::CHAR_REGEX_TOKEN_STR), "$1");
  string unescaped = unescapeStringValue(rawValue);
  if (unescaped.empty())
    return '\0';
  return unescaped[0];
}
