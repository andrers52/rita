/* **************************** INTERFACE MANAGER ********************************* */

#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <interfaceVariable.hh>

using namespace std;

/* ****************************************************************************
; This class is responsible for facilitating access
; to input/output.
;**************************************************************************** */

/* ** DEFINING INTERFACE ELEMENTS REPRESENTATION ** */

class InterfaceManager;

typedef InterfaceManager *interfaceManagerPtr;

class InterfaceManager
{
  /* Interface elements in declaration order. */
  vector<std::unique_ptr<InterfaceVariable>> interfaceVariables;
  /* Input format needed by evolver networks. */
  vector<double> rawInputArea;
  /* anonymous context arrays (input-only) */
  size_t anonNumberCount = 0;
  size_t anonCharCount = 0;
  vector<double> anonNumberData;
  vector<unsigned char> anonCharData;

private:
  // Locate and validate the interface element for a given type.
  void ensureElementIsIO(const string &name,
                         interfaceIOTypeT expectedType,
                         int *elemIndex);
  // Copy numeric array contents into the caller buffer in one block.
  void copyNumberArrayToBuffer(const vector<double> &values,
                               double *outputBuffer,
                               size_t arrayLength) const;
  // Copy char array contents into the caller buffer in one block.
  void copyCharArrayToBuffer(const vector<char> &values,
                             char *outputBuffer,
                             size_t arrayLength) const;

public:
  InterfaceManager();
  InterfaceManager(const InterfaceManager &) = delete;
  InterfaceManager &operator=(const InterfaceManager &) = delete;
  InterfaceManager(InterfaceManager &&) = default;
  InterfaceManager &operator=(InterfaceManager &&) = default;

  ~InterfaceManager();

  bool addElement(
      InterfaceVariable *interfaceVariable);

  bool addAnonNumberData(
      size_t elementCount);
  bool addAnonCharData(
      size_t elementCount);

  InterfaceVariable *getElement(
      int interfaceVariableIndex);

  bool getElementIndex(
      int *returnedIndex,
      string name);

  bool getTypeByIndex(
      interfaceIOTypeT *
          valueInterfaceType,
      int identifierIndex);

  int getSize(
      interfaceIOTypeT interfaceType);

  int getNumElements(
      interfaceIOTypeT interfaceType);

  void setNumber(
      double inputVariableValue,
      const char *inputVariableName);
  void setChar(
      char inputVariableValue,
      const char *inputVariableName);
  void setNumberArray(
      const double *inputVariableValue,
      unsigned int inputValueLength,
      const char *inputVariableName);
  void setCharArray(
      const char *inputVariableValue,
      unsigned int inputValueLength,
      const char *inputVariableName);

  void restartVariance();

  void setAnonNumberArray(
      const double *inputVariableValue,
      unsigned int inputValueLength);
  void setAnonCharArray(
      const char *inputVariableValue,
      unsigned int inputValueLength);

  double getNumber(
      string outputVariableName);
  void getChar(
      const char *outputVariableName,
      char *outputVariableValue);
  void getNumberArray(
      const char *outputVariableName,
      double *outputVariableValue,
      unsigned int outputValueLength);
  void getCharArray(
      const char *outputVariableName,
      char *outputVariableValue,
      unsigned int outputValueLength);

  double *getRawInputBuffer();

  void setRawOutput(
      double *machineOutputData);

  void getRawOutput(
      double *outputData,
      int outputDataSize);
  std::vector<double> buildRawImportanceVector(
      interfaceIOTypeT interfaceType,
      const std::unordered_map<InterfaceVariable *, double> &importanceByVariable) const;
};
