#include <assert.h>
#include <cmath>
#include <new>
#include <memory.h>
#include <stdlib.h>
#include <stdio.h>
#include <iostream>

#include <definitions.hh>
#include <range.hh>
#include <interfaceVariable.hh>
#include <interfaceManager.hh>

namespace
{
  constexpr double RULE_IMPORTANCE_SELECTION_FLOOR = 1.0;

  bool isNumericValueType(interfaceValueTypeT valueType)
  {
    return valueType == VALUE_REAL ||
           valueType == VALUE_INT ||
           valueType == VALUE_BOOL;
  }

  const char *interfaceTypeLabel(interfaceIOTypeT interfaceType)
  {
    return interfaceType == INPUT ? "input" : "output";
  }

  bool resizeRawInputArea(vector<double> *buffer, size_t newElementCount)
  {
    try
    {
      buffer->resize(newElementCount);
      return true;
    }
    catch (const std::bad_alloc &)
    {
      return false;
    }
  }

#ifndef NDEBUG
#define IM_ASSERT(cond, interfaceType, name, message)                          \
  do                                                                           \
  {                                                                            \
    if (!(cond))                                                               \
    {                                                                          \
      cerr << "InterfaceManager assert: " << interfaceTypeLabel(interfaceType) \
           << " element " << (name) << " " << (message) << "\n";               \
      assert(cond);                                                            \
    }                                                                          \
  } while (0)
#else
#define IM_ASSERT(cond, interfaceType, name, message) ((void)0)
#endif

  void ensureScalar(InterfaceVariable *var,
                    const string &name,
                    interfaceIOTypeT interfaceType)
  {
    IM_ASSERT(!var->isArray(), interfaceType, name, "is an array");
  }

  void ensureArray(InterfaceVariable *var,
                   const string &name,
                   interfaceIOTypeT interfaceType)
  {
    IM_ASSERT(var->isArray(), interfaceType, name, "is not an array");
  }

  void ensureValueType(InterfaceVariable *var,
                       const string &name,
                       interfaceIOTypeT interfaceType,
                       interfaceValueTypeT expectedType)
  {
    bool typeMatches = expectedType == VALUE_CHAR
                           ? var->getValueType() == VALUE_CHAR
                           : isNumericValueType(var->getValueType());
    IM_ASSERT(typeMatches,
              interfaceType,
              name,
              expectedType == VALUE_CHAR ? "is not char" : "is not numeric");
  }

  double softenRuleImportance(double rawImportance)
  {
    if (rawImportance <= 0.0)
    {
      return RULE_IMPORTANCE_SELECTION_FLOOR;
    }
    return RULE_IMPORTANCE_SELECTION_FLOOR + std::sqrt(rawImportance);
  }
} // namespace

/*****************************************************************************/
void InterfaceManager::ensureElementIsIO(const string &name,
                                         interfaceIOTypeT expectedType,
                                         int *elemIndex)
{
  bool found = this->getElementIndex(elemIndex, name);
  IM_ASSERT(found, expectedType, name, "does not exist");

  InterfaceVariable *var = found ? this->getElement(*elemIndex) : nullptr;
  IM_ASSERT(var != nullptr && var->getType() == expectedType,
            expectedType,
            name,
            "hasn\'t been declared as expected");
}

/*****************************************************************************/
void InterfaceManager::copyNumberArrayToBuffer(const vector<double> &values,
                                               double *outputBuffer,
                                               size_t arrayLength) const
{
  size_t copyLength = arrayLength;
  if (values.size() < copyLength)
    copyLength = values.size();
  if (copyLength == 0)
    return;
  memcpy(outputBuffer, values.data(), copyLength * sizeof(double));
}

/*****************************************************************************/
void InterfaceManager::copyCharArrayToBuffer(const vector<char> &values,
                                             char *outputBuffer,
                                             size_t arrayLength) const
{
  size_t copyLength = arrayLength;
  if (values.size() < copyLength)
    copyLength = values.size();
  if (copyLength == 0)
    return;
  memcpy(outputBuffer, values.data(), copyLength * sizeof(char));
}

/*****************************************************************************/
InterfaceManager::InterfaceManager()
{
}

/*****************************************************************************/
InterfaceManager::~InterfaceManager()
{
}

/* ****************************************************************************
; Tell interface manager to alloc space for anonymous data (number array)
; Note:   Anonymous data is context data that represent valid information to
;         be passed to the networks but is not represented in the rita program.
; return: true -> element added, false -> element not added
; *****************************************************************************/
bool InterfaceManager::addAnonNumberData(
    size_t elementCount)
{

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  printf("Added anonymous number data of size %zu to interface manager\n",
         elementCount);
#endif

  IM_ASSERT(elementCount > 0,
            INPUT,
            "anon_context_number",
            "requires a positive size");

  IM_ASSERT(this->anonNumberCount == 0,
            INPUT,
            "anon_context_number",
            "has already been declared");

  vector<double> newAnonNumberData(elementCount, 0.0);

  /* adjust raw input area space */
  size_t newInputSize = (size_t)getNumElements(INPUT) + elementCount;
  if (!resizeRawInputArea(&this->rawInputArea, newInputSize))
  {
    return false; /* error! */
  }

  this->anonNumberCount = elementCount;
  this->anonNumberData.swap(newAnonNumberData);

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  printf("Interface Manager input area space is %d \n", getSize(INPUT));
  printf("Interface Manager output area space is %d \n", getSize(OUTPUT));
#endif

  return true;
}

/* ****************************************************************************
; Tell interface manager to alloc space for anonymous data (char array)
; Note:   Anonymous data is context data that represent valid information to
;         be passed to the networks but is not represented in the rita program.
; return: true -> element added, false -> element not added
; *****************************************************************************/
bool InterfaceManager::addAnonCharData(
    size_t elementCount)
{

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  printf("Added anonymous char data of size %zu to interface manager\n",
         elementCount);
#endif

  IM_ASSERT(elementCount > 0,
            INPUT,
            "anon_context_char",
            "requires a positive size");

  IM_ASSERT(this->anonCharCount == 0,
            INPUT,
            "anon_context_char",
            "has already been declared");

  vector<unsigned char> newAnonCharData(elementCount, 0);

  /* adjust raw input area space */
  size_t newInputSize = (size_t)getNumElements(INPUT) + elementCount;
  if (!resizeRawInputArea(&this->rawInputArea, newInputSize))
  {
    return false; /* error! */
  }

  this->anonCharCount = elementCount;
  this->anonCharData.swap(newAnonCharData);

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  printf("Interface Manager input area space is %d \n", getSize(INPUT));
  printf("Interface Manager output area space is %d \n", getSize(OUTPUT));
#endif

  return true;
}

/* ****************************************************************************
; function: addElement
; Description: Add a new element to interface manager
; return: true -> success, false -> error
; *****************************************************************************/
bool InterfaceManager::addElement(
    InterfaceVariable *interfaceVariable)
{
  std::unique_ptr<InterfaceVariable> ownedInterfaceVariable(interfaceVariable);
  size_t previousInputSize = this->rawInputArea.size();
  bool resizedInput = false;

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  printf("Adding element %s of type %d to interface manager\n",
         interfaceVariable->getName().c_str(), (int)interfaceVariable->getType());
#endif

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  printf("Reallocing area space for %zu element(s) \n", this->interfaceVariables.size());
#endif

  if (interfaceVariable->getType() == INPUT)
  {
    /* adjust raw input area space */
    size_t newInputSize =
        (size_t)getNumElements(INPUT) +
        interfaceVariable->getElementCount();
    if (!resizeRawInputArea(&this->rawInputArea, newInputSize))
    {
      return false;
    }
    resizedInput = true;
  }

  try
  {
    this->interfaceVariables.push_back(std::move(ownedInterfaceVariable));
  }
  catch (const std::bad_alloc &)
  {
    if (resizedInput)
    {
      this->rawInputArea.resize(previousInputSize);
    }
    return false;
  }

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  printf("Interface Manager input area size is %d \n",
         getSize(INPUT));
  printf("Interface Manager output area size is %d \n",
         getSize(OUTPUT));
#endif

  return true;
}

/* ****************************************************************************
; function: getElement
; Description: return given element from interface manager
; *****************************************************************************/
InterfaceVariable *InterfaceManager::getElement(
    int interfaceVariableIndex)
{
  if (interfaceVariableIndex >= 0 &&
      interfaceVariableIndex < (int)this->interfaceVariables.size())
    return this->interfaceVariables[(size_t)interfaceVariableIndex].get();
  else
    return (InterfaceVariable *)NULL; /* ERROR ! */
}

/* ****************************************************************************
; function: getElementIndex
; Description: return index of given element from interface manager
; NOTE: used to point clause to interface element at the time of clause
; creation. This allows clauses to find the interface elements faster
; (by indexes) than looking for names.
; TODO: RETURN THE INDEX (THROW EXCEPTION IF ERROR)
; *****************************************************************************/
bool InterfaceManager::getElementIndex(
    int *returnedIndex,
    string name)
{
  for (size_t index = 0; index < this->interfaceVariables.size(); index++)
  {
    if (name.compare(this->interfaceVariables[index]->getName()) == 0)
    {
      *returnedIndex = (int)index;
      return true;
    }
  }

  cout << "identifier " << name << "not defined.\n";

  return false;
}

/* ****************************************************************************
; function: getTypeByIndex
; Description: return interface type (input/output) of a given element
; *****************************************************************************/
bool InterfaceManager::getTypeByIndex(
    interfaceIOTypeT *
        valueInterfaceType,
    int identifierIndex)
{

  InterfaceVariable *IE;
  IE = getElement(identifierIndex);
  if (IE == (InterfaceVariable *)NULL)
  {
    return false;
  }
  else
  {
    *valueInterfaceType =
        this->interfaceVariables[(size_t)identifierIndex]->getType();
    return true;
  }
}

/* ****************************************************************************
; function: getSize
; Description: return input/output total size
; *****************************************************************************/
int InterfaceManager::getSize(
    interfaceIOTypeT interfaceType)
{
  int sum = 0;

  /* add data elements size */
  for (const auto &variable : this->interfaceVariables)
  {
    if (variable->getType() == interfaceType)
      sum += (int)(variable->getElementCount() * sizeof(double));
  }

  /* add anonymous INPUT data size (if input) */
  if (interfaceType == INPUT)
  {
    sum += (int)((this->anonNumberCount + this->anonCharCount) * sizeof(double));
  }

  return sum;
}

/* ****************************************************************************
; function: getNumElements
; Description: return input/output number of internal elements
; *****************************************************************************/
int InterfaceManager::getNumElements(
    interfaceIOTypeT interfaceType)
{
  int sum = 0;

  /* add data elements size */
  for (const auto &variable : this->interfaceVariables)
  {
    if (variable->getType() == interfaceType)
      sum += (int)variable->getElementCount();
  }

  /* add anonymous INPUT data size (if input) */
  if (interfaceType == INPUT)
  {
    sum += (int)(this->anonNumberCount + this->anonCharCount);
  }

  return sum;
}

/* ****************************************************************************
; function: getNumber
; Description: return a numeric output element after eval
; *****************************************************************************/
double InterfaceManager::getNumber(
    string outputVariableName)
{

  int elemIndx;
  string name = outputVariableName;

  this->ensureElementIsIO(name, OUTPUT, &elemIndx);
#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  cout << "Recalled value of element " << name << " in interface manager\n";
#endif

  InterfaceVariable *var = this->interfaceVariables[(size_t)elemIndx].get();
  ensureScalar(var, name, OUTPUT);
  ensureValueType(var, name, OUTPUT, VALUE_REAL);

  /* get interface element value */
  return var->getValue();
}

/* ****************************************************************************
; function:    getRawInputBuffer
; Description: get "data area" with all input
;              contiguos and in the order presented in the rita program.
;              this data will be the input to the neural nets.
; Note:        anonymous context arrays (number, char) are appended after
;              declared inputs.
; *****************************************************************************/
double *InterfaceManager::getRawInputBuffer()
{
  int pos = 0;

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  printf("Finding input elements in interface manager:\n");
#endif

  for (size_t i = 0; i < this->interfaceVariables.size(); i++)
  {

    InterfaceVariable *var = this->interfaceVariables[i].get();
    if (var->getType() == INPUT)
    {

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
      printf("Found element %s\n",
             var->getName().c_str());
#endif

      interfaceValueTypeT valueType = var->getValueType();
      size_t elementCount = var->getElementCount();
      if (isNumericValueType(valueType))
      {
        for (size_t elemIndex = 0; elemIndex < elementCount; elemIndex++)
        {
          this->rawInputArea[pos] = var->getNumericValueAt(elemIndex);
          pos += 1;
        }
      }
      else if (valueType == VALUE_CHAR)
      {
        if (var->isArray())
        {
          const vector<char> &chars = var->getCharArray();
          for (size_t elemIndex = 0; elemIndex < elementCount; elemIndex++)
          {
            this->rawInputArea[pos] = static_cast<unsigned char>(chars[elemIndex]);
            pos += 1;
          }
        }
        else
        {
          this->rawInputArea[pos] = static_cast<unsigned char>(var->getCharValue());
          pos += 1;
        }
      }
      else
      {
        IM_ASSERT(false, INPUT, var->getName(), "has unsupported value type");
      }

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
      double debugValue = 0.0;
      if (isNumericValueType(valueType))
      {
        debugValue = var->isArray() ? var->getNumericValueAt(0) : var->getValue();
      }
      else if (valueType == VALUE_CHAR)
      {
        if (var->isArray())
        {
          const vector<char> &chars = var->getCharArray();
          if (!chars.empty())
            debugValue = static_cast<unsigned char>(chars[0]);
        }
        else
        {
          debugValue = static_cast<unsigned char>(var->getCharValue());
        }
      }
      printf("Input interface element found: %e:\n", debugValue);
#endif
    }
  }

  for (size_t elemIndex = 0; elemIndex < this->anonNumberCount; elemIndex++)
  {
    this->rawInputArea[pos] = this->anonNumberData[elemIndex];
    pos += 1;
  }

  for (size_t elemIndex = 0; elemIndex < this->anonCharCount; elemIndex++)
  {
    this->rawInputArea[pos] = static_cast<unsigned char>(this->anonCharData[elemIndex]);
    pos += 1;
  }
  return this->rawInputArea.empty() ? nullptr : this->rawInputArea.data();
}

/* ****************************************************************************
; function: setRawOutput
; Description: read processing engine output data to deliver to the evaluator's rules
; *****************************************************************************/
void InterfaceManager::setRawOutput(
    double *machineOutputData)
{
  int pos = 0;

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  printf("Finding output elements in interface manager:\n");
#endif

  for (size_t i = 0; i < this->interfaceVariables.size(); i++)
  {
    InterfaceVariable *var = this->interfaceVariables[i].get();
    if (var->getType() == OUTPUT)
    {

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
      printf("Setting value of %s\n",
             var->getName().c_str());
#endif

      interfaceValueTypeT valueType = var->getValueType();
      size_t elementCount = var->getElementCount();
      if (isNumericValueType(valueType))
      {
        for (size_t elemIndex = 0; elemIndex < elementCount; elemIndex++)
        {
          var->setNumericValueAt(elemIndex, machineOutputData[pos]);
          pos += 1;
        }
      }
      else if (valueType == VALUE_CHAR)
      {
        if (var->isArray())
        {
          for (size_t elemIndex = 0; elemIndex < elementCount; elemIndex++)
          {
            unsigned char adjusted = static_cast<unsigned char>(machineOutputData[pos]);
            var->setCharValueAt(elemIndex, static_cast<char>(adjusted));
            pos += 1;
          }
        }
        else
        {
          unsigned char adjusted = static_cast<unsigned char>(machineOutputData[pos]);
          var->setCharValue(static_cast<char>(adjusted));
          pos += 1;
        }
      }
      else
      {
        IM_ASSERT(false, OUTPUT, var->getName(), "has unsupported value type");
      }

#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
      double debugValue = 0.0;
      if (isNumericValueType(valueType))
      {
        debugValue = var->isArray() ? var->getNumericValueAt(0) : var->getValue();
      }
      else if (valueType == VALUE_CHAR)
      {
        if (var->isArray())
        {
          const vector<char> &chars = var->getCharArray();
          if (!chars.empty())
            debugValue = static_cast<unsigned char>(chars[0]);
        }
        else
        {
          debugValue = static_cast<unsigned char>(var->getCharValue());
        }
      }
      printf("network output read: %e:\n", debugValue);
#endif
    }
  }
}

/* ****************************************************************************
; function: getRawOutput
; Description: return output values in declaration order
; *****************************************************************************/
void InterfaceManager::getRawOutput(
    double *outputData,
    int outputDataSize)
{
  int pos = 0;

  if (outputData == NULL || outputDataSize <= 0)
    return;

  for (size_t i = 0; i < this->interfaceVariables.size(); i++)
  {
    InterfaceVariable *var = this->interfaceVariables[i].get();
    if (var->getType() == OUTPUT)
    {
      interfaceValueTypeT valueType = var->getValueType();
      size_t elementCount = var->getElementCount();
      if (isNumericValueType(valueType))
      {
        for (size_t elemIndex = 0; elemIndex < elementCount; elemIndex++)
        {
          if (pos >= outputDataSize)
            break;
          outputData[pos] = var->getNumericValueAt(elemIndex);
          pos += 1;
        }
      }
      else if (valueType == VALUE_CHAR)
      {
        if (var->isArray())
        {
          const vector<char> &chars = var->getCharArray();
          for (size_t elemIndex = 0; elemIndex < elementCount; elemIndex++)
          {
            if (pos >= outputDataSize)
              break;
            outputData[pos] = static_cast<unsigned char>(chars[elemIndex]);
            pos += 1;
          }
        }
        else
        {
          if (pos < outputDataSize)
          {
            outputData[pos] = static_cast<unsigned char>(var->getCharValue());
            pos += 1;
          }
        }
      }
      else
      {
        IM_ASSERT(false, OUTPUT, var->getName(), "has unsupported value type");
      }
    }
  }
}

/* ****************************************************************************
; function: setAnonNumberArray
; Description: set anonymous numeric data input before eval
; *****************************************************************************/
void InterfaceManager::setAnonNumberArray(
    const double *inputVariableValue,
    unsigned int inputValueLength)
{
  string name = "anon_context_number";

  IM_ASSERT(inputVariableValue != NULL,
            INPUT,
            name,
            "received null input buffer");

  IM_ASSERT(this->anonNumberCount != 0,
            INPUT,
            name,
            "has not been declared");

  IM_ASSERT(inputValueLength <= this->anonNumberCount,
            INPUT,
            name,
            "received too many values");

  size_t count = inputValueLength < this->anonNumberCount ? inputValueLength : this->anonNumberCount;
  for (size_t i = 0; i < this->anonNumberCount; i++)
  {
    this->anonNumberData[i] = (i < count) ? inputVariableValue[i] : 0.0;
  }
}

/* ****************************************************************************
; function: setAnonCharArray
; Description: set anonymous char data input before eval
; *****************************************************************************/
void InterfaceManager::setAnonCharArray(
    const char *inputVariableValue,
    unsigned int inputValueLength)
{
  string name = "anon_context_char";

  IM_ASSERT(inputVariableValue != NULL,
            INPUT,
            name,
            "received null input buffer");

  IM_ASSERT(this->anonCharCount != 0,
            INPUT,
            name,
            "has not been declared");

  IM_ASSERT(inputValueLength <= this->anonCharCount,
            INPUT,
            name,
            "received too many values");

  size_t count = inputValueLength < this->anonCharCount ? inputValueLength : this->anonCharCount;
  for (size_t i = 0; i < this->anonCharCount; i++)
  {
    unsigned char nextValue = (i < count)
                                  ? static_cast<unsigned char>(inputVariableValue[i])
                                  : 0;
    this->anonCharData[i] = nextValue;
  }
}

/* ****************************************************************************
; function: setNumber
; Description: set a numeric input element before eval
; *****************************************************************************/
void InterfaceManager::setNumber(
    double inputVariableValue,
    const char *inputVariableName)
{

  int elemIndx;
  string name = inputVariableName;

  this->ensureElementIsIO(name, INPUT, &elemIndx);
#ifdef DEBUG_INTERFACE_MANAGER_LEVEL_1
  printf("Set input element %s in interface manager\n",
         inputVariableName);
#endif

  InterfaceVariable *var = this->interfaceVariables[(size_t)elemIndx].get();
  ensureScalar(var, name, INPUT);
  ensureValueType(var, name, INPUT, VALUE_REAL);

  /*apply range and save input*/
  var->setValue(inputVariableValue);
}

/* ****************************************************************************
; function: setChar
; Description: set an input char element before eval
; *****************************************************************************/
void InterfaceManager::setChar(
    char inputVariableValue,
    const char *inputVariableName)
{

  int elemIndx;
  string name = inputVariableName;

  this->ensureElementIsIO(name, INPUT, &elemIndx);
  InterfaceVariable *var = this->interfaceVariables[(size_t)elemIndx].get();
  ensureScalar(var, name, INPUT);
  ensureValueType(var, name, INPUT, VALUE_CHAR);

  var->setCharValue(inputVariableValue);
}

/* ****************************************************************************
; function: setNumberArray
; Description: set an input numeric array before eval
; *****************************************************************************/
void InterfaceManager::setNumberArray(
    const double *inputVariableValue,
    unsigned int inputValueLength,
    const char *inputVariableName)
{
  int elemIndx;
  string name = inputVariableName;

  IM_ASSERT(inputVariableValue != NULL,
            INPUT,
            name,
            "received null input buffer");

  this->ensureElementIsIO(name, INPUT, &elemIndx);
  InterfaceVariable *var = this->interfaceVariables[(size_t)elemIndx].get();
  ensureArray(var, name, INPUT);
  ensureValueType(var, name, INPUT, VALUE_REAL);

  size_t arrayLength = var->getArrayLength();
  IM_ASSERT(inputValueLength <= arrayLength,
            INPUT,
            name,
            "received too many values");

  var->setNumberArray(inputVariableValue, inputValueLength);
}

/* ****************************************************************************
; function: setCharArray
; Description: set an input char array before eval
; *****************************************************************************/
void InterfaceManager::setCharArray(
    const char *inputVariableValue,
    unsigned int inputValueLength,
    const char *inputVariableName)
{
  int elemIndx;
  string name = inputVariableName;

  IM_ASSERT(inputVariableValue != NULL,
            INPUT,
            name,
            "received null input buffer");

  this->ensureElementIsIO(name, INPUT, &elemIndx);
  InterfaceVariable *var = this->interfaceVariables[(size_t)elemIndx].get();
  ensureArray(var, name, INPUT);
  ensureValueType(var, name, INPUT, VALUE_CHAR);

  size_t arrayLength = var->getArrayLength();
  IM_ASSERT(inputValueLength <= arrayLength,
            INPUT,
            name,
            "received too many values");

  var->setCharArray(inputVariableValue, inputValueLength);
}

/* ****************************************************************************
; function: getChar
; Description: return a char output element after eval
; *****************************************************************************/
void InterfaceManager::getChar(
    const char *outputVariableName,
    char *outputVariableValue)
{
  int elemIndx;
  string name = outputVariableName;

  IM_ASSERT(outputVariableValue != NULL,
            OUTPUT,
            name,
            "received null output buffer");

  this->ensureElementIsIO(name, OUTPUT, &elemIndx);
  InterfaceVariable *var = this->interfaceVariables[(size_t)elemIndx].get();
  ensureScalar(var, name, OUTPUT);
  ensureValueType(var, name, OUTPUT, VALUE_CHAR);

  *outputVariableValue = var->getCharValue();
}

/* ****************************************************************************
; function: getNumberArray
; Description: return numeric array output after eval
; *****************************************************************************/
void InterfaceManager::getNumberArray(
    const char *outputVariableName,
    double *outputVariableValue,
    unsigned int outputValueLength)
{
  int elemIndx;
  string name = outputVariableName;

  IM_ASSERT(outputVariableValue != NULL,
            OUTPUT,
            name,
            "received null output buffer");

  this->ensureElementIsIO(name, OUTPUT, &elemIndx);
  InterfaceVariable *var = this->interfaceVariables[(size_t)elemIndx].get();
  ensureArray(var, name, OUTPUT);
  ensureValueType(var, name, OUTPUT, VALUE_REAL);

  size_t arrayLength = var->getArrayLength();
  IM_ASSERT(outputValueLength >= arrayLength,
            OUTPUT,
            name,
            "output buffer too small");

  const vector<double> &values = var->getNumberArray();
  this->copyNumberArrayToBuffer(values, outputVariableValue, arrayLength);
}

/* ****************************************************************************
; function: getCharArray
; Description: return char array output after eval
; *****************************************************************************/
void InterfaceManager::getCharArray(
    const char *outputVariableName,
    char *outputVariableValue,
    unsigned int outputValueLength)
{
  int elemIndx;
  string name = outputVariableName;

  IM_ASSERT(outputVariableValue != NULL,
            OUTPUT,
            name,
            "received null output buffer");

  this->ensureElementIsIO(name, OUTPUT, &elemIndx);
  InterfaceVariable *var = this->interfaceVariables[(size_t)elemIndx].get();
  ensureArray(var, name, OUTPUT);
  ensureValueType(var, name, OUTPUT, VALUE_CHAR);

  size_t arrayLength = var->getArrayLength();
  IM_ASSERT(outputValueLength >= arrayLength,
            OUTPUT,
            name,
            "output buffer too small");

  const vector<char> &chars = var->getCharArray();
  this->copyCharArrayToBuffer(chars, outputVariableValue, arrayLength);
}

/* ****************************************************************************
; function: restartVariance
; Description: restart every interfaceVariable variance range
; *****************************************************************************/
void InterfaceManager::restartVariance()
{
  /* restart variance range of interface elements */
  for (const auto &variable : this->interfaceVariables)
    variable->restartVariance();
}

/*****************************************************************************/
std::vector<double> InterfaceManager::buildRawImportanceVector(
    interfaceIOTypeT interfaceType,
    const std::unordered_map<InterfaceVariable *, double> &importanceByVariable) const
{
  std::vector<double> importance;

  for (const auto &variable : this->interfaceVariables)
  {
    if (variable->getType() != interfaceType)
    {
      continue;
    }

    double weight = 0.0;
    auto found = importanceByVariable.find(variable.get());
    if (found != importanceByVariable.end())
    {
      weight = found->second;
    }
    weight = softenRuleImportance(weight);

    for (size_t elemIndex = 0; elemIndex < variable->getElementCount(); elemIndex++)
    {
      importance.push_back(weight);
    }
  }

  if (interfaceType == INPUT)
  {
    importance.insert(importance.end(),
                      this->anonNumberCount,
                      RULE_IMPORTANCE_SELECTION_FLOOR);
    importance.insert(importance.end(),
                      this->anonCharCount,
                      RULE_IMPORTANCE_SELECTION_FLOOR);
  }

  return importance;
}
