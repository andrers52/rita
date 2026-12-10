#include "doctest.h"

#include <evoEngineFactory.hh>
#include <evoProg.hh>
#include <ffNet.hh>

TEST_CASE("EvoEngineFactory respects engine selection")
{
  EvoEngineFactory::selectEngine("EVOPROG");
  EvoEngine *engine = EvoEngineFactory::create(1, 1, 1, nullptr);
  CHECK(dynamic_cast<EvoProg *>(engine) != nullptr);
  delete engine;

  EvoEngineFactory::selectEngine("FFNET");
  engine = EvoEngineFactory::create(1, 1, 1, nullptr);
  CHECK(dynamic_cast<FFNet *>(engine) != nullptr);
  delete engine;

  EvoEngineFactory::selectEngine(nullptr);
}

TEST_CASE("EvoEngineFactory respects runtime config selection")
{
  EvoEngineFactory::selectEngine(nullptr);

  ritaEnvConfig config = {};
  ritaEnvConfigInitDefaults(&config);
  config.engineSelection = RITA_ENGINE_EVOPROG;
  EvoEngine *engine = EvoEngineFactory::create(1, 1, 1, nullptr, config);
  CHECK(dynamic_cast<EvoProg *>(engine) != nullptr);
  delete engine;

  config.engineSelection = RITA_ENGINE_FFNET;
  engine = EvoEngineFactory::create(1, 1, 1, nullptr, config);
  CHECK(dynamic_cast<FFNet *>(engine) != nullptr);
  delete engine;
}
