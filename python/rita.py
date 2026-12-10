import ctypes
import os
from collections.abc import Sequence
from os import PathLike
from typing import Any, cast

_lib: Any | None = None

EnvHandle = int | ctypes.c_void_p
BytesInput = str | bytes | bytearray | PathLike[str] | PathLike[bytes]


class RitaEvoProgIOWeightsConfig(ctypes.Structure):
    _fields_ = [
        ("inputRead", ctypes.c_uint),
        ("memRead", ctypes.c_uint),
        ("blackboardRead", ctypes.c_uint),
        ("constantsRead", ctypes.c_uint),
        ("outputWrite", ctypes.c_uint),
        ("memWrite", ctypes.c_uint),
        ("blackboardWrite", ctypes.c_uint),
    ]


class RitaEvoProgMutationWeightsConfig(ctypes.Structure):
    _fields_ = [
        ("addInstruction", ctypes.c_uint),
        ("removeInstruction", ctypes.c_uint),
        ("substituteInstructionByNewOne", ctypes.c_uint),
        ("mutateInstruction", ctypes.c_uint),
        ("reorderInstruction", ctypes.c_uint),
        ("addMem", ctypes.c_uint),
        ("removeMem", ctypes.c_uint),
    ]


class RitaEnvConfig(ctypes.Structure):
    _fields_ = [
        ("engineSelection", ctypes.c_int),
        ("execWorkers", ctypes.c_uint),
        ("populationSize", ctypes.c_uint),
        ("execTimingEnabled", ctypes.c_bool),
        ("execTimingEvery", ctypes.c_uint),
        ("evoProgNumInstructions", ctypes.c_uint),
        ("evoProgDisableAuxBuffers", ctypes.c_bool),
        ("evoProgIOWeights", RitaEvoProgIOWeightsConfig),
        ("evoProgMutationWeights", RitaEvoProgMutationWeightsConfig),
        ("evoProgTraceMaxEvents", ctypes.c_uint),
    ]


def _resolve_lib_path(require_binary: bool = False) -> str:
    env_path = os.getenv("RITA_LIB_PATH")
    if env_path and os.path.exists(env_path):
        return env_path
    env_dir = os.getenv("RITA_LIB_DIR")
    if env_dir:
        for name in ("librita.so", "librita.dylib", "librita.dll"):
            candidate = os.path.join(env_dir, name)
            if os.path.exists(candidate):
                return candidate
    base = os.path.dirname(__file__)
    candidates = [
        os.path.join(base, "librita.so"),
        os.path.join(base, "librita.dylib"),
        os.path.join(base, "librita.dll"),
    ]
    rita_lib_shared = os.path.abspath(
        os.path.join(base, "..", "rita_lib", "shared")
    )
    candidates += [
        os.path.join(rita_lib_shared, "librita.so"),
        os.path.join(rita_lib_shared, "librita.dylib"),
        os.path.join(rita_lib_shared, "librita.dll"),
    ]
    rita_lib_base = os.path.abspath(
        os.path.join(base, "..", "rita_lib", "python")
    )
    candidates += [
        os.path.join(rita_lib_base, "librita.so"),
        os.path.join(rita_lib_base, "librita.dylib"),
        os.path.join(rita_lib_base, "librita.dll"),
    ]
    for path in candidates:
        if os.path.exists(path):
            return path
    if not require_binary:
        # Keep resolution deterministic in source-only checkouts used by
        # test tooling; runtime loading stays strict in _ensure_lib_loaded.
        placeholder_path = os.path.join(
            rita_lib_shared, "shared_lib_goes_here.txt"
        )
        if os.path.exists(placeholder_path):
            return placeholder_path
    raise FileNotFoundError(
        "Rita library not found in rita_lib/python. Please, buid rita lib first."
    )


def _ensure_lib_loaded() -> Any:
    global _lib
    if _lib is not None:
        return _lib
    lib_path = _resolve_lib_path(require_binary=True)
    _lib = ctypes.CDLL(lib_path)

    _lib.ritaEnvStart.argtypes = [
        ctypes.c_uint,
        ctypes.c_char_p,
        ctypes.c_char_p,
        ctypes.c_int,
    ]
    _lib.ritaEnvStart.restype = ctypes.c_void_p

    _lib.ritaEnvStartFromFile.argtypes = [
        ctypes.c_uint,
        ctypes.c_char_p,
    ]
    _lib.ritaEnvStartFromFile.restype = ctypes.c_void_p

    _lib.ritaEnvStartFromFileWithConfig.argtypes = [
        ctypes.c_uint,
        ctypes.c_char_p,
        ctypes.POINTER(RitaEnvConfig),
    ]
    _lib.ritaEnvStartFromFileWithConfig.restype = ctypes.c_void_p

    _lib.ritaEnvConfigInitDefaults.argtypes = [
        ctypes.POINTER(RitaEnvConfig),
    ]
    _lib.ritaEnvConfigInitDefaults.restype = None

    if hasattr(_lib, "ritaEnvSetEvoEngine"):
        _lib.ritaEnvSetEvoEngine.argtypes = [ctypes.c_char_p]
        _lib.ritaEnvSetEvoEngine.restype = None

    _lib.ritaEnvFinish.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvFinish.restype = None

    _lib.ritaEnvRun.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvRun.restype = ctypes.c_int

    _lib.ritaEnvSetNumber.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_double,
        ctypes.c_char_p,
    ]
    _lib.ritaEnvSetNumber.restype = None

    _lib.ritaEnvSetChar.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_char,
        ctypes.c_char_p,
    ]
    _lib.ritaEnvSetChar.restype = None

    _lib.ritaEnvSetNumberArray.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.POINTER(ctypes.c_double),
        ctypes.c_uint,
        ctypes.c_char_p,
    ]
    _lib.ritaEnvSetNumberArray.restype = None

    _lib.ritaEnvSetCharArray.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_char_p,
        ctypes.c_uint,
        ctypes.c_char_p,
    ]
    _lib.ritaEnvSetCharArray.restype = None

    _lib.ritaEnvSetAnonNumberArray.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.POINTER(ctypes.c_double),
        ctypes.c_uint,
    ]
    _lib.ritaEnvSetAnonNumberArray.restype = None

    _lib.ritaEnvSetAnonCharArray.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_char_p,
        ctypes.c_uint,
    ]
    _lib.ritaEnvSetAnonCharArray.restype = None

    _lib.ritaEnvGetNumber.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_char_p,
    ]
    _lib.ritaEnvGetNumber.restype = ctypes.c_double

    _lib.ritaEnvGetChar.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_char_p,
        ctypes.c_char_p,
    ]
    _lib.ritaEnvGetChar.restype = None

    _lib.ritaEnvGetNumberArray.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_char_p,
        ctypes.POINTER(ctypes.c_double),
        ctypes.c_uint,
    ]
    _lib.ritaEnvGetNumberArray.restype = None

    _lib.ritaEnvGetCharArray.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_char_p,
        ctypes.c_char_p,
        ctypes.c_uint,
    ]
    _lib.ritaEnvGetCharArray.restype = None

    _lib.ritaEnvGetOutputSize.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvGetOutputSize.restype = ctypes.c_int

    _lib.ritaEnvGetPopulationSize.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvGetPopulationSize.restype = ctypes.c_int

    _lib.ritaEnvGetCurrentIndividual.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvGetCurrentIndividual.restype = ctypes.c_int

    _lib.ritaEnvGetLastExecutedIndividual.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvGetLastExecutedIndividual.restype = ctypes.c_int

    _lib.ritaEnvGetBestRunOutput.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvGetBestRunOutput.restype = ctypes.POINTER(ctypes.c_double)

    _lib.ritaEnvGetBestRunScore.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvGetBestRunScore.restype = ctypes.c_double

    _lib.ritaEnvGetLastRunScore.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvGetLastRunScore.restype = ctypes.c_double

    if hasattr(_lib, "ritaEnvGetIndividualCredit"):
        _lib.ritaEnvGetIndividualCredit.argtypes = [
            ctypes.c_void_p,
            ctypes.c_int,
        ]
        _lib.ritaEnvGetIndividualCredit.restype = ctypes.c_double

    _lib.ritaEnvOutputReady.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvOutputReady.restype = ctypes.c_int

    _lib.ritaEnvNextGeneration.argtypes = [ctypes.c_void_p]
    _lib.ritaEnvNextGeneration.restype = ctypes.c_double

    _lib.ritaEnvExportIndividual.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_char_p,
    ]
    _lib.ritaEnvExportIndividual.restype = ctypes.c_int

    _lib.ritaEnvImportIndividual.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_char_p,
    ]
    _lib.ritaEnvImportIndividual.restype = ctypes.c_int

    return _lib


def _as_bytes(value: object | None) -> bytes | None:
    if value is None:
        return None
    if isinstance(value, bytes):
        return value
    if isinstance(value, bytearray):
        return bytes(value)
    if isinstance(value, os.PathLike):
        pathlike_value = cast(PathLike[str] | PathLike[bytes], value)
        value = os.fspath(pathlike_value)
    if isinstance(value, bytes):
        return value
    if isinstance(value, str):
        return value.encode("utf-8")
    return str(value).encode("utf-8")


def ritaEnvStart(
    reasoningLevel: int,
    programFileName: BytesInput | None,
    programContents: BytesInput | None,
    inputType: int,
) -> EnvHandle:
    lib = _ensure_lib_loaded()
    return lib.ritaEnvStart(
        int(reasoningLevel),
        _as_bytes(programFileName),
        _as_bytes(programContents),
        int(inputType),
    )


def ritaEnvStartFromFile(
    reasoningLevel: int,
    programFileName: BytesInput | None,
) -> EnvHandle:
    lib = _ensure_lib_loaded()
    return lib.ritaEnvStartFromFile(
        int(reasoningLevel),
        _as_bytes(programFileName),
    )


def ritaEnvConfigInitDefaults() -> RitaEnvConfig:
    lib = _ensure_lib_loaded()
    config = RitaEnvConfig()
    lib.ritaEnvConfigInitDefaults(ctypes.byref(config))
    return config


def ritaEnvSetEvoEngine(engineName: BytesInput | None) -> None:
    lib = _ensure_lib_loaded()
    setter = getattr(lib, "ritaEnvSetEvoEngine", None)
    if setter is None:
        raise RuntimeError(
            "ritaEnvSetEvoEngine is unavailable in the loaded Rita library."
        )
    setter(_as_bytes(engineName))


def ritaEnvStartFromFileWithConfig(
    reasoningLevel: int,
    programFileName: BytesInput | None,
    config: RitaEnvConfig,
) -> EnvHandle:
    lib = _ensure_lib_loaded()
    return lib.ritaEnvStartFromFileWithConfig(
        int(reasoningLevel),
        _as_bytes(programFileName),
        ctypes.byref(config),
    )


def ritaEnvFinish(env: EnvHandle) -> None:
    lib = _ensure_lib_loaded()
    lib.ritaEnvFinish(env)


def ritaEnvRun(env: EnvHandle) -> int:
    lib = _ensure_lib_loaded()
    return int(lib.ritaEnvRun(env))


def ritaEnvSetNumber(
    env: EnvHandle,
    individual: int,
    value: float,
    name: BytesInput | None,
) -> None:
    lib = _ensure_lib_loaded()
    lib.ritaEnvSetNumber(
        env,
        int(individual),
        float(value),
        _as_bytes(name),
    )


def ritaEnvSetChar(
    env: EnvHandle,
    individual: int,
    value: int | str | bytes | bytearray,
    name: BytesInput | None,
) -> None:
    lib = _ensure_lib_loaded()
    payload: bytes
    if isinstance(value, str):
        payload = value.encode("utf-8")
    elif isinstance(value, (bytes, bytearray)):
        payload = bytes(value)
    else:
        payload = bytes([int(value)])
    if len(payload) != 1:
        raise ValueError("ritaEnvSetChar expects a single byte.")
    lib.ritaEnvSetChar(env, int(individual), payload, _as_bytes(name))


def ritaEnvSetNumberArray(
    env: EnvHandle,
    individual: int,
    values: Sequence[float],
    name: BytesInput | None,
) -> None:
    lib = _ensure_lib_loaded()
    length = len(values)
    array_type: Any = ctypes.c_double * length
    buffer = array_type(*(float(item) for item in values))
    lib.ritaEnvSetNumberArray(
        env,
        int(individual),
        buffer,
        length,
        _as_bytes(name),
    )


def ritaEnvSetCharArray(
    env: EnvHandle,
    individual: int,
    values: bytes | bytearray | Sequence[int],
    name: BytesInput | None,
) -> None:
    lib = _ensure_lib_loaded()
    payload = bytes(values)
    lib.ritaEnvSetCharArray(
        env,
        int(individual),
        payload,
        len(payload),
        _as_bytes(name),
    )


def ritaEnvSetAnonNumberArray(
    env: EnvHandle,
    individual: int,
    values: Sequence[float],
) -> None:
    lib = _ensure_lib_loaded()
    length = len(values)
    array_type: Any = ctypes.c_double * length
    buffer = array_type(*(float(item) for item in values))
    lib.ritaEnvSetAnonNumberArray(env, int(individual), buffer, length)


def ritaEnvSetAnonCharArray(
    env: EnvHandle,
    individual: int,
    values: bytes | bytearray | Sequence[int],
) -> None:
    lib = _ensure_lib_loaded()
    payload = bytes(values)
    lib.ritaEnvSetAnonCharArray(env, int(individual), payload, len(payload))


def ritaEnvGetNumber(
    env: EnvHandle,
    individual: int,
    name: BytesInput | None,
) -> float:
    lib = _ensure_lib_loaded()
    return float(lib.ritaEnvGetNumber(env, int(individual), _as_bytes(name)))


def ritaEnvGetChar(
    env: EnvHandle,
    individual: int,
    name: BytesInput | None,
) -> str:
    lib = _ensure_lib_loaded()
    out = ctypes.create_string_buffer(1)
    lib.ritaEnvGetChar(env, int(individual), _as_bytes(name), out)
    return out.raw.decode("utf-8", errors="ignore")


def ritaEnvGetNumberArray(
    env: EnvHandle,
    individual: int,
    name: BytesInput | None,
    length: int,
) -> list[float]:
    lib = _ensure_lib_loaded()
    array_type: Any = ctypes.c_double * length
    buffer = array_type()
    lib.ritaEnvGetNumberArray(
        env,
        int(individual),
        _as_bytes(name),
        buffer,
        length,
    )
    return [float(buffer[i]) for i in range(length)]


def ritaEnvGetCharArray(
    env: EnvHandle,
    individual: int,
    name: BytesInput | None,
    length: int,
) -> bytes:
    lib = _ensure_lib_loaded()
    out = ctypes.create_string_buffer(length)
    lib.ritaEnvGetCharArray(env, int(individual), _as_bytes(name), out, length)
    return bytes(out.raw)


def ritaEnvGetOutputSize(env: EnvHandle) -> int:
    lib = _ensure_lib_loaded()
    return int(lib.ritaEnvGetOutputSize(env))


def ritaEnvGetPopulationSize(env: EnvHandle) -> int:
    lib = _ensure_lib_loaded()
    return int(lib.ritaEnvGetPopulationSize(env))


def ritaEnvGetCurrentIndividual(env: EnvHandle) -> int:
    lib = _ensure_lib_loaded()
    return int(lib.ritaEnvGetCurrentIndividual(env))


def ritaEnvGetLastExecutedIndividual(env: EnvHandle) -> int:
    lib = _ensure_lib_loaded()
    return int(lib.ritaEnvGetLastExecutedIndividual(env))


def ritaEnvGetBestRunOutput(env: EnvHandle, length: int) -> list[float]:
    lib = _ensure_lib_loaded()
    ptr = ctypes.cast(
        lib.ritaEnvGetBestRunOutput(env),
        ctypes.POINTER(ctypes.c_double),
    )
    return [float(ptr[i]) for i in range(length)]


def ritaEnvGetBestRunScore(env: EnvHandle) -> float:
    lib = _ensure_lib_loaded()
    return float(lib.ritaEnvGetBestRunScore(env))


def ritaEnvGetLastRunScore(env: EnvHandle) -> float:
    lib = _ensure_lib_loaded()
    return float(lib.ritaEnvGetLastRunScore(env))


def ritaEnvGetIndividualCredit(env: EnvHandle, individual: int) -> float:
    lib = _ensure_lib_loaded()
    getter = getattr(lib, "ritaEnvGetIndividualCredit", None)
    if getter is None:
        raise RuntimeError(
            "ritaEnvGetIndividualCredit is unavailable in the loaded Rita "
            "library. Rebuild/update librita to use per-individual credit."
        )
    return float(getter(env, int(individual)))


def ritaEnvOutputReady(env: EnvHandle) -> bool:
    lib = _ensure_lib_loaded()
    return bool(lib.ritaEnvOutputReady(env))


def ritaEnvNextGeneration(env: EnvHandle) -> float:
    lib = _ensure_lib_loaded()
    return float(lib.ritaEnvNextGeneration(env))


def ritaEnvExportIndividual(
    env: EnvHandle, individual: int, file_path: str
) -> int:
    """Write one individual's evolved program to a genome file (0 ok)."""
    lib = _ensure_lib_loaded()
    return int(
        lib.ritaEnvExportIndividual(
            env, int(individual), _as_bytes(file_path)
        )
    )


def ritaEnvImportIndividual(
    env: EnvHandle, individual: int, file_path: str
) -> int:
    """Replace one individual's program from a genome file (0 ok)."""
    lib = _ensure_lib_loaded()
    return int(
        lib.ritaEnvImportIndividual(
            env, int(individual), _as_bytes(file_path)
        )
    )


def ritaEnvGetEvoProgSnapshotArray(
    env: EnvHandle,
    length: int,
) -> list[float]:
    lib = _ensure_lib_loaded()
    getter = getattr(lib, "ritaEnvGetEvoProgSnapshotArray", None)
    if getter is None:
        raise RuntimeError(
            "ritaEnvGetEvoProgSnapshotArray is unavailable in the loaded Rita "
            "library. Use a debug build exposing EvoProg snapshot APIs."
        )
    getter.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_double),
        ctypes.c_uint,
    ]
    getter.restype = ctypes.c_int
    safe_length = int(length)
    if safe_length <= 0:
        raise ValueError("length must be > 0")
    array_type: Any = ctypes.c_double * safe_length
    buffer = array_type()
    written = int(getter(env, buffer, safe_length))
    if written < 0:
        raise RuntimeError(
            "ritaEnvGetEvoProgSnapshotArray returned a negative length"
        )
    if written > safe_length:
        raise RuntimeError(
            "ritaEnvGetEvoProgSnapshotArray wrote beyond the requested length"
        )
    return [float(buffer[i]) for i in range(written)]
