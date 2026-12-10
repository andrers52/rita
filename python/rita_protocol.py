from typing import Any, Protocol, Sequence


class RitaModuleProtocol(Protocol):
    def ritaEnvSetEvoEngine(self, engineName: str) -> None: ...

    def ritaEnvConfigInitDefaults(self) -> Any: ...

    def ritaEnvStartFromFile(
        self, reasoningLevel: int, programFileName: str
    ) -> Any: ...

    def ritaEnvStartFromFileWithConfig(
        self, reasoningLevel: int, programFileName: str, config: Any
    ) -> Any: ...

    def ritaEnvFinish(self, env: Any) -> None: ...

    def ritaEnvRun(self, env: Any) -> int: ...

    def ritaEnvSetNumber(
        self, env: Any, individual: int, value: float, name: str
    ) -> None: ...

    def ritaEnvSetAnonNumberArray(
        self, env: Any, individual: int, values: Sequence[float]
    ) -> None: ...

    def ritaEnvSetNumberArray(
        self,
        env: Any,
        individual: int,
        values: Sequence[float],
        name: str,
    ) -> None: ...

    def ritaEnvGetNumber(
        self, env: Any, individual: int, name: str
    ) -> float: ...

    def ritaEnvGetIndividualCredit(
        self, env: Any, individual: int
    ) -> float: ...

    def ritaEnvNextGeneration(self, env: Any) -> float: ...

    def ritaEnvGetPopulationSize(self, env: Any) -> int: ...

    def ritaEnvGetCurrentIndividual(self, env: Any) -> int: ...

    def ritaEnvGetEvoProgSnapshotArray(
        self, env: Any, length: int
    ) -> list[float]: ...
