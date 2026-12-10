#include "evolver_internal.hh"

#include <stdlib.h>
#include <time.h>

void Evolver::managePersistentData()
{
  if (this->persistenceState == nullptr ||
      this->persistenceState->poolFileName[0] == '\0')
    return;

  if (rand() % PERSISTENT_DATA_SAVE_COUNT)
    return;

  srand((unsigned int)time(0));

  evolver_detail::UniqueFile poolFile(
      fopen(this->persistenceState->poolFileName.data(), "wb"));

  if (!poolFile)
  {
#ifdef WARNING_LEVEL_1
    printf("Warning: evolver couldn\'t save data.\n");
#endif
    return;
  }

  for (int individualCount = 1;
       individualCount < this->populationState->activePopulationSize;
       individualCount++)
  {
    this->genePool[(size_t)individualCount]->save(poolFile.get());
  }

  fflush(poolFile.get());
}
