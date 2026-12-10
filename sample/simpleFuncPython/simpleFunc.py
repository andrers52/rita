import importlib
import math
import os
import random
import sys
from pathlib import Path
from typing import TYPE_CHECKING, cast

if TYPE_CHECKING:
    from typing import Any, Protocol

    class RitaModuleProtocol(Protocol):
        def ritaEnvConfigInitDefaults(self) -> Any: ...
        def ritaEnvStartFromFileWithConfig(
            self, reasoningLevel: int, programFileName: str, config: Any
        ) -> Any: ...
        def ritaEnvStartFromFile(
            self, reasoningLevel: int, programFileName: str
        ) -> Any: ...
        def ritaEnvGetPopulationSize(self, env: Any) -> int: ...
        def ritaEnvGetCurrentIndividual(self, env: Any) -> int: ...

        def ritaEnvSetNumber(
            self, env: Any, individual: int, value: float, name: str
        ) -> None: ...
        def ritaEnvRun(self, env: Any) -> int: ...

        def ritaEnvGetNumber(
            self, env: Any, individual: int, name: str
        ) -> float: ...
        def ritaEnvNextGeneration(self, env: Any) -> float: ...
        def ritaEnvFinish(self, env: Any) -> None: ...


def _load_rita_module():
    module_names = ("rita.python.rita", "rita")
    for module_name in module_names:
        try:
            return importlib.import_module(module_name)
        except ImportError:
            pass

    script_dir = Path(__file__).resolve().parent
    rita_dir = script_dir.parents[1]
    repo_root = rita_dir.parent
    extra_paths = (script_dir, rita_dir / "python", repo_root)

    for extra_path in extra_paths:
        extra_path_str = str(extra_path)
        if extra_path.exists() and extra_path_str not in sys.path:
            sys.path.insert(0, extra_path_str)

    for module_name in module_names:
        try:
            return importlib.import_module(module_name)
        except ImportError:
            pass

    raise ModuleNotFoundError(
        "Could not import Rita Python bindings. Run `make` in this folder "
        "or ensure `rita/python` is on PYTHONPATH."
    )


_rita_module = _load_rita_module()

rita = cast("RitaModuleProtocol", _rita_module)

MAX_EXEC_NUM = 11

print("Starting Rita Environment")
print("Selecting EvoProg engine")
os.environ["EVO_ENGINE"] = "EVOPROG"

cfg = rita.ritaEnvConfigInitDefaults()
cfg.populationSize = 24

env = rita.ritaEnvStartFromFileWithConfig(3, "./simpleFunc.rta", cfg)
population_size = rita.ritaEnvGetPopulationSize(env)
result_by_individual = [0.0 for _ in range(population_size)]
runs_in_generation = 0

while True:
    for individual in range(population_size):
        rita.ritaEnvSetNumber(env, individual, result_by_individual[individual], "result")

    rita.ritaEnvRun(env)

    result = 0.0
    for individual in range(population_size):
        x1 = rita.ritaEnvGetNumber(env, individual, "x1")
        x2 = rita.ritaEnvGetNumber(env, individual, "x2")

        if (x1 >= -3.0) and (x1 <= 12.1) and (x2 >= 4.1) and (x2 <= 5.8):
            result = (
                21.5
                + x1 * math.sin(4 * 3.1415 * x1)
                + x2 * math.sin(20 * 3.1415 * x2)
            )
        else:
            result = 0.0
        result_by_individual[individual] = result

    runs_in_generation += 1
    if runs_in_generation >= MAX_EXEC_NUM:
        rita.ritaEnvNextGeneration(env)
        runs_in_generation = 0

    if random.randint(1, 50000) == 1:
        print(result)

print("everything run just fine. Finishing Rita Environment")
rita.ritaEnvFinish(env)
