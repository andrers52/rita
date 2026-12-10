#include "evolver_internal.hh"

#include <assert.h>

#include <chrono>

#ifndef NDEBUG
#include <evoProgDebugTrace.hh>
#endif

struct Evolver::ExecutionPass
{
  explicit ExecutionPass(Evolver &evolver)
      : evolver(evolver), runtime(*evolver.workerRuntime)
  {
  }

  void run()
  {
    if (this->timingEnabled)
    {
      this->totalStartTime = steadyClock::now();
    }

    this->evolver.managePersistentData();
    this->runExecutionPhase();
    this->runScorePhase();

    this->evolver.populationState->hasExecuted = true;
    this->evolver.populationState->execIndividual = 0;
    this->evolver.populationState->execNum++;

    if (this->timingEnabled)
    {
      totalPhaseNs = (unsigned long long)std::chrono::duration_cast<std::chrono::nanoseconds>(
                         steadyClock::now() - totalStartTime)
                         .count();
      this->evolver.recordExecTiming(execPhaseNs,
                                     crossPhaseNs,
                                     evalPhaseNs,
                                     totalPhaseNs);
    }
  }

private:
  using steadyClock = std::chrono::steady_clock;

  Evolver &evolver;
  WorkerRuntime &runtime;
  const bool timingEnabled = runtime.execTimingEnabled;
  unsigned long long execPhaseNs = 0;
  unsigned long long crossPhaseNs = 0;
  unsigned long long evalPhaseNs = 0;
  unsigned long long totalPhaseNs = 0;
  steadyClock::time_point totalStartTime = {};

  void runExecutionPhase()
  {
    const int populationSize = this->evolver.populationState->activePopulationSize;
    if (this->timingEnabled)
    {
      steadyClock::time_point execStartTime = steadyClock::now();
      this->evolver.runPopulationStepParallel(populationSize);
      execPhaseNs = (unsigned long long)std::chrono::duration_cast<std::chrono::nanoseconds>(
                        steadyClock::now() - execStartTime)
                        .count();
    }
    else
    {
      this->evolver.runPopulationStepParallel(populationSize);
    }
  }

  void runScorePhase()
  {
    const int populationSize = this->evolver.populationState->activePopulationSize;
    for (int individual = 0; individual < populationSize; ++individual)
    {
      this->evolver.contextState->interfaceManager =
          this->evolver.contextState->interfaceManagers[(size_t)individual];
      this->evolver.contextState->evaluator =
          this->evolver.contextState->evaluators[(size_t)individual];

      if (!this->evolver.populationState->lastOutput.empty())
      {
        this->evolver.contextState->interfaceManager->getRawOutput(
            this->evolver.populationState->lastOutput.data(),
            this->evolver.contextState->outputElements);
      }

      this->applyCrossIndividualScore(individual);
      double execCredit = this->evaluateIndividual();
      this->commitIndividualResult(individual, execCredit);
    }
  }

  void applyCrossIndividualScore(int individual)
  {
    if (this->timingEnabled)
    {
      steadyClock::time_point crossStartTime = steadyClock::now();
      this->evolver.refreshCrossIndividualScores(individual);
      crossPhaseNs += (unsigned long long)std::chrono::duration_cast<std::chrono::nanoseconds>(
                          steadyClock::now() - crossStartTime)
                          .count();
    }
    else
    {
      this->evolver.refreshCrossIndividualScores(individual);
    }
  }

  double evaluateIndividual()
  {
    if (this->timingEnabled)
    {
      steadyClock::time_point evalStartTime = steadyClock::now();
      double execCredit = this->evolver.contextState->evaluator->eval();
      evalPhaseNs += (unsigned long long)std::chrono::duration_cast<std::chrono::nanoseconds>(
                         steadyClock::now() - evalStartTime)
                         .count();
      return execCredit;
    }

    return this->evolver.contextState->evaluator->eval();
  }

  void commitIndividualResult(int individual, double execCredit)
  {
    this->evolver.populationState->lastExecScore = execCredit;
    this->evolver.populationState->credit[(size_t)individual] += execCredit;
    if (this->evolver.populationState->lastExecScore >
        this->evolver.populationState->bestRunScoreCurrent)
    {
      this->evolver.populationState->bestRunScoreCurrent =
          this->evolver.populationState->lastExecScore;
      if (!this->evolver.populationState->bestRunOutputCurrent.empty())
      {
        this->evolver.populationState->bestRunOutputCurrent =
            this->evolver.populationState->lastOutput;
      }
    }

    this->evolver.populationState->lastExecutedIndividual = individual;
  }
};

void Evolver::startWorkerPool()
{
  WorkerRuntime &runtime = *this->workerRuntime;
  this->workerCount = evolver_detail::resolveWorkerCount(this->runtimeConfig);
  if (this->workerCount == 0)
  {
    this->workerCount = 1;
  }

  runtime.workerPool.reserve(this->workerCount);
  for (unsigned int workerIndex = 0; workerIndex < this->workerCount;
       workerIndex++)
  {
    runtime.workerPool.emplace_back(&Evolver::workerLoop, this);
  }
}

void Evolver::stopWorkerPool()
{
  WorkerRuntime &runtime = *this->workerRuntime;
  {
    std::lock_guard<std::mutex> lock(runtime.workerMutex);
    runtime.stopWorkers = true;
  }
  runtime.workerCv.notify_all();

  for (std::thread &worker : runtime.workerPool)
  {
    if (worker.joinable())
    {
      worker.join();
    }
  }
  runtime.workerPool.clear();
}

void Evolver::workerLoop()
{
  WorkerRuntime &runtime = *this->workerRuntime;
  std::uint64_t processedSequence = 0;

  while (true)
  {
    std::uint64_t activeSequence = 0;
    {
      std::unique_lock<std::mutex> lock(runtime.workerMutex);
      runtime.workerCv.wait(lock, [&]
                            { return runtime.stopWorkers || runtime.workSequence != processedSequence; });
      if (runtime.stopWorkers)
      {
        return;
      }
      activeSequence = runtime.workSequence;
    }

    while (true)
    {
      int individual = runtime.nextIndividual.fetch_add(1);
      if (individual >= runtime.scheduledPopulationSize)
      {
        break;
      }

      interfaceManagerPtr manager =
          this->contextState->interfaceManagers[(size_t)individual];
      double *systemInputData = manager->getRawInputBuffer();
      EvoEngine *engine = this->genePool[(size_t)individual].get();
      assert(engine != nullptr);

#ifndef NDEBUG
      evoProgDebugTraceSetIndividual(individual);
#endif

      engine->exec(engine, systemInputData);
      manager->setRawOutput(engine->getOutput());
    }

    bool isLastWorker = false;
    {
      std::lock_guard<std::mutex> lock(runtime.workerMutex);
      runtime.workersDone++;
      if (runtime.workersDone == (int)runtime.workerPool.size())
      {
        isLastWorker = true;
      }
    }

    if (isLastWorker)
    {
      runtime.workersDoneCv.notify_one();
    }

    processedSequence = activeSequence;
  }
}

void Evolver::runPopulationStepParallel(int populationSize)
{
  WorkerRuntime &runtime = *this->workerRuntime;
  {
    std::lock_guard<std::mutex> lock(runtime.workerMutex);
    runtime.scheduledPopulationSize = populationSize;
    runtime.workersDone = 0;
    runtime.nextIndividual.store(0);
    runtime.workSequence++;
  }

  runtime.workerCv.notify_all();

  std::unique_lock<std::mutex> lock(runtime.workerMutex);
  runtime.workersDoneCv.wait(lock, [&]
                             { return runtime.workersDone == (int)runtime.workerPool.size(); });
}

void Evolver::recordExecTiming(unsigned long long execPhaseNs,
                               unsigned long long crossPhaseNs,
                               unsigned long long evalPhaseNs,
                               unsigned long long totalPhaseNs)
{
  WorkerRuntime &runtime = *this->workerRuntime;
  runtime.execTimingWindowRuns++;
  runtime.execTimingWindowExecNs += execPhaseNs;
  runtime.execTimingWindowCrossNs += crossPhaseNs;
  runtime.execTimingWindowEvalNs += evalPhaseNs;
  runtime.execTimingWindowTotalNs += totalPhaseNs;

  if (runtime.execTimingWindowRuns < runtime.execTimingEvery)
  {
    return;
  }

  const double runs = (double)runtime.execTimingWindowRuns;
  const double avgExecMs =
      ((double)runtime.execTimingWindowExecNs / runs) / 1000000.0;
  const double avgCrossMs =
      ((double)runtime.execTimingWindowCrossNs / runs) / 1000000.0;
  const double avgEvalMs =
      ((double)runtime.execTimingWindowEvalNs / runs) / 1000000.0;
  const double avgTotalMs =
      ((double)runtime.execTimingWindowTotalNs / runs) / 1000000.0;

  double avgOtherMs = avgTotalMs - (avgExecMs + avgCrossMs + avgEvalMs);
  if (avgOtherMs < 0.0)
  {
    avgOtherMs = 0.0;
  }

  auto toPct = [&](double phaseMs) -> double
  {
    if (avgTotalMs <= 0.0)
    {
      return 0.0;
    }
    return (phaseMs * 100.0) / avgTotalMs;
  };

  fprintf(stderr,
          "[RITA_EXEC_TIMING] runs=%u workers=%u total=%.3fms "
          "exec=%.3fms (%.1f%%) cross=%.3fms (%.1f%%) "
          "eval=%.3fms (%.1f%%) other=%.3fms (%.1f%%)\n",
          runtime.execTimingWindowRuns,
          this->workerCount,
          avgTotalMs,
          avgExecMs,
          toPct(avgExecMs),
          avgCrossMs,
          toPct(avgCrossMs),
          avgEvalMs,
          toPct(avgEvalMs),
          avgOtherMs,
          toPct(avgOtherMs));
  fflush(stderr);

  runtime.execTimingWindowRuns = 0;
  runtime.execTimingWindowExecNs = 0;
  runtime.execTimingWindowCrossNs = 0;
  runtime.execTimingWindowEvalNs = 0;
  runtime.execTimingWindowTotalNs = 0;
}

void Evolver::exec()
{
  ExecutionPass(*this).run();
}
