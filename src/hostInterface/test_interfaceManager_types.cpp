#include "doctest.h"

#include <interfaceManager.hh>
#include <interfaceVariable.hh>

TEST_CASE("InterfaceManager packs numeric input") {
  InterfaceManager manager;
  auto *numVar = new InterfaceVariable("n", VALUE_NUMBER, INPUT, nullptr);
  CHECK(manager.addElement(numVar));

  manager.setNumber(3.5, "n");
  double *input = manager.getRawInputBuffer();

  CHECK(input[0] == doctest::Approx(3.5));
}

TEST_CASE("InterfaceManager packs char input as 0..255") {
  InterfaceManager manager;
  auto *charVar = new InterfaceVariable("c", VALUE_CHAR, INPUT, nullptr);
  CHECK(manager.addElement(charVar));

  manager.setChar('A', "c");
  double *input = manager.getRawInputBuffer();

  CHECK(input[0] == doctest::Approx(65.0));
}

TEST_CASE("InterfaceManager appends anon number context") {
  InterfaceManager manager;
  auto *numVar = new InterfaceVariable("n", VALUE_NUMBER, INPUT, nullptr);
  CHECK(manager.addElement(numVar));
  CHECK(manager.addAnonNumberData(2));

  const double anonValues[2] = {1.25, -2.5};
  manager.setNumber(9.0, "n");
  manager.setAnonNumberArray(anonValues, 2);

  double *input = manager.getRawInputBuffer();
  CHECK(input[0] == doctest::Approx(9.0));
  CHECK(input[1] == doctest::Approx(1.25));
  CHECK(input[2] == doctest::Approx(-2.5));
}

TEST_CASE("InterfaceManager appends anon char context as 0..255 doubles") {
  InterfaceManager manager;
  auto *numVar = new InterfaceVariable("n", VALUE_NUMBER, INPUT, nullptr);
  CHECK(manager.addElement(numVar));
  CHECK(manager.addAnonCharData(3));

  const char anonValues[3] = {'A', 'b', '\0'};
  manager.setNumber(0.0, "n");
  manager.setAnonCharArray(anonValues, 3);

  double *input = manager.getRawInputBuffer();
  CHECK(input[0] == doctest::Approx(0.0));
  CHECK(input[1] == doctest::Approx(65.0));
  CHECK(input[2] == doctest::Approx(98.0));
  CHECK(input[3] == doctest::Approx(0.0));
}

TEST_CASE("InterfaceManager rejects negative element lookups") {
  InterfaceManager manager;
  auto *numVar = new InterfaceVariable("n", VALUE_NUMBER, INPUT, nullptr);
  CHECK(manager.addElement(numVar));

  CHECK(manager.getElement(-1) == nullptr);
}
