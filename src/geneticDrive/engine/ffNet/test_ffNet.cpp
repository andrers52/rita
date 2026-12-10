#include "doctest.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include <ffNet.hh>

namespace {
std::vector<unsigned char> snapshotNetBytes(FFNet &net) {
  FILE *file = tmpfile();
  if (file == nullptr) {
    return {};
  }

  net.save(file);

  if (fseek(file, 0, SEEK_END) != 0) {
    fclose(file);
    return {};
  }

  long size = ftell(file);
  if (size < 0 || fseek(file, 0, SEEK_SET) != 0) {
    fclose(file);
    return {};
  }

  std::vector<unsigned char> bytes(static_cast<size_t>(size));
  if (!bytes.empty()) {
    size_t readCount = fread(bytes.data(), 1, bytes.size(), file);
    if (readCount != bytes.size()) {
      bytes.clear();
    }
  }

  fclose(file);
  return bytes;
}
} // namespace

TEST_CASE("FFNet produces finite output values") {
  FFNet net(1, 1, 1, nullptr);
  double input[1] = {0.5};

  net.exec(&net, input);
  double *output = net.getOutput();

  REQUIRE(output != nullptr);
  CHECK(std::isfinite(output[0]));
}

TEST_CASE("FFNet mutating child does not alter parents") {
  srand(654321);

  FFNet parentA(1, 2, 2, nullptr);
  FFNet parentB(1, 2, 2, nullptr);

  std::vector<unsigned char> beforeA = snapshotNetBytes(parentA);
  std::vector<unsigned char> beforeB = snapshotNetBytes(parentB);
  REQUIRE(!beforeA.empty());
  REQUIRE(!beforeB.empty());

  FFNet *child = parentA.reproduce(&parentB);
  REQUIRE(child != nullptr);
  child->mutate();

  std::vector<unsigned char> afterA = snapshotNetBytes(parentA);
  std::vector<unsigned char> afterB = snapshotNetBytes(parentB);
  REQUIRE(!afterA.empty());
  REQUIRE(!afterB.empty());

  CHECK(beforeA == afterA);
  CHECK(beforeB == afterB);

  delete child;
}

TEST_CASE("FFNet load restores saved weights and biases") {
  srand(123456);

  FFNet original(2, 3, 2, nullptr);
  std::vector<unsigned char> originalBytes = snapshotNetBytes(original);
  REQUIRE(!originalBytes.empty());

  FILE *file = tmpfile();
  REQUIRE(file != nullptr);
  original.save(file);
  REQUIRE(fseek(file, 0, SEEK_SET) == 0);

  FFNet restored(2, 3, 2, file);
  fclose(file);

  std::vector<unsigned char> restoredBytes = snapshotNetBytes(restored);
  REQUIRE(!restoredBytes.empty());
  CHECK(restoredBytes == originalBytes);
}
