import importlib
import math
import os
import random
import subprocess
import sys
import time
import warnings
from dataclasses import dataclass, field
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
        def ritaEnvFinish(self, env: Any) -> None: ...
        def ritaEnvRun(self, env: Any) -> int: ...
        def ritaEnvSetNumber(
            self, env: Any, individual: int, value: float, name: str
        ) -> None: ...
        def ritaEnvGetNumber(
            self, env: Any, individual: int, name: str
        ) -> float: ...
        def ritaEnvNextGeneration(self, env: Any) -> float: ...
        def ritaEnvGetPopulationSize(self, env: Any) -> int: ...
        def ritaEnvGetCurrentIndividual(self, env: Any) -> int: ...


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


def _env_int(name: str, default: int, minimum: int) -> int:
    raw_value = os.getenv(name)
    if raw_value is None:
        return default
    try:
        parsed_value = int(raw_value)
    except ValueError:
        return default
    return max(minimum, parsed_value)


def _env_flag(name: str, default: bool) -> bool:
    raw_value = os.getenv(name)
    if raw_value is None:
        return default

    normalized = raw_value.strip().lower()
    if normalized in ("0", "false", "off", "no"):
        return False
    if normalized in ("1", "true", "on", "yes"):
        return True
    return default


def _env_choice(name: str, default: str, allowed: tuple[str, ...]) -> str:
    raw_value = os.getenv(name)
    if raw_value is None:
        return default

    normalized = raw_value.strip().lower()
    if normalized in allowed:
        return normalized
    return default


def _load_or_install_pygame():
    try:
        with warnings.catch_warnings():
            warnings.filterwarnings(
                "ignore",
                message=(
                    "Your system is avx2 capable but pygame was not built "
                    "with support for it.*"
                ),
                category=RuntimeWarning,
            )
            import pygame as pygame_module

        return pygame_module
    except ModuleNotFoundError:
        requirements_path = (
            Path(__file__).resolve().parent / "requirements.txt"
        )
        install_command = [
            sys.executable,
            "-m",
            "pip",
            "install",
            "-r",
            str(requirements_path),
        ]
        print(
            "pygame not found for this interpreter. "
            f"Installing with: {' '.join(install_command)}"
        )
        subprocess.check_call(install_command)
        with warnings.catch_warnings():
            warnings.filterwarnings(
                "ignore",
                message=(
                    "Your system is avx2 capable but pygame was not built "
                    "with support for it.*"
                ),
                category=RuntimeWarning,
            )
            import pygame as pygame_module

        return pygame_module


def _initialize_pygame_font(pygame_module):
    runtime_warnings: list[str] = []
    with warnings.catch_warnings(record=True) as warning_records:
        warnings.simplefilter("always", RuntimeWarning)
        try:
            pygame_module.font.init()
            font_obj = pygame_module.font.SysFont("Arial", 14)
            for warning in warning_records:
                runtime_warnings.append(str(warning.message))
            return font_obj, runtime_warnings, None
        except Exception as exc:
            for warning in warning_records:
                runtime_warnings.append(str(warning.message))
            return None, runtime_warnings, exc


_rita_module = _load_rita_module()
rita = cast("RitaModuleProtocol", _rita_module)

AGENT_DIAMETER = 40.0
AGENT_RADIUS = AGENT_DIAMETER / 2.0
ENERGY_DIAMETER = 20.0
ENERGY_RADIUS = ENERGY_DIAMETER / 2.0

AGENT_START_ENERGY = 50.0
AGENT_MAX_ENERGY = 100.0
AGENT_ENERGY_DECAY_PER_SECOND = 1.0
HALF_POPULATION_DECAY_MULTIPLIER = 10.0

WALL_TOUCH_ENERGY_PENALTY = 1.0
AGENT_TOUCH_ENERGY_PENALTY = 1.0
ENERGY_ORB_GAIN = 50.0

MOVE_SPEED_PIXELS_PER_SECOND = 90.0
TURN_SPEED_DEGREES_PER_SECOND = 180.0

WALL_SENSOR_RANGE = 80.0
AGENT_SENSOR_FORWARD_RANGE = 80.0
AGENT_SENSOR_LATERAL_RANGE = 80.0

GENERATION_SECONDS = 300.0
TARGET_FPS = 30
EXPECTED_AGENT_COUNT = 100
DEFAULT_ENERGY_ORB_COUNT = 100
WINDOW_DECORATION_WIDTH_MARGIN = 80
WINDOW_DECORATION_HEIGHT_MARGIN = 120

WALL_SENSOR_OFFSETS = (
    ("wall_right", math.pi / 2.0),
    ("wall_right_front", math.pi / 4.0),
    ("wall_forward", 0.0),
    ("wall_left_front", -math.pi / 4.0),
    ("wall_left", -math.pi / 2.0),
)

ACTION_THRESHOLD = 0.5
SENSOR_LINE_COLOR = (0, 255, 255)
SENSOR_HIT_COLOR = (255, 110, 80)
AGENT_SENSOR_LINE_COLOR = (255, 255, 0)
AGENT_SENSOR_HIT_COLOR_AGENT = (255, 80, 220)
AGENT_SENSOR_HIT_COLOR_ENERGY = (0, 255, 0)
SELECTED_AGENT_RING_COLOR = (240, 255, 120)
SELECTED_AGENT_INNER_RING_OFFSET = 4
SELECTED_AGENT_OUTER_RING_OFFSET = 8
SELECTED_AGENT_RING_WIDTH = 2

AGENT_SENSOR_TARGET_NONE = -1.0
AGENT_SENSOR_TARGET_ENERGY = 0.0
AGENT_SENSOR_TARGET_AGENT = 1.0

TOUCH_SENSOR_NONE = -1.0
TOUCH_SENSOR_AGENT = 0.0
TOUCH_SENSOR_WALL = 2.0
TOUCH_SENSOR_ENERGY = 3.0

# When multiple contacts happen in one simulation step, keep the highest
# priority contact for the next controller read.
TOUCH_SENSOR_PRIORITY = {
    TOUCH_SENSOR_NONE: 0,
    TOUCH_SENSOR_AGENT: 1,
    TOUCH_SENSOR_WALL: 2,
    TOUCH_SENSOR_ENERGY: 3,
}

TOUCH_SENSOR_LABELS = {
    -1: "none",
    0: "agent",
    2: "wall",
    3: "energy",
}

KEY_CONTROL_HELP_LINES = (
    "Keyboard controls:",
    "  ESC: quit",
    "  TAB: focus next alive agent (when sensor scope is selected)",
    "  S: toggle sensor overlay on/off",
    "  M: toggle sensor draw mode (hit/full)",
    "  A: toggle sensor scope (selected/all)",
    "  G: toggle graphics rendering on/off (simulation continues)",
    "  H: print this help again",
)

KEY_CONTROL_HUD_LINES = (
    "ESC quit",
    "TAB focus",
    "S sensors",
    "M mode",
    "A scope",
    "G graphics",
    "H help",
)

SEVEN_SEGMENT_MAP = {
    "0": "abcedf",
    "1": "bc",
    "2": "abged",
    "3": "abgcd",
    "4": "fgbc",
    "5": "afgcd",
    "6": "afgecd",
    "7": "abc",
    "8": "abcdefg",
    "9": "abfgcd",
    "-": "g",
}


@dataclass
class ActionState:
    forward: bool = False
    left: bool = False
    right: bool = False


@dataclass
class AgentState:
    individual_index: int
    x: float
    y: float
    heading: float
    energy: float
    alive: bool = True
    action: ActionState = field(default_factory=ActionState)
    decay_accumulator: float = 0.0
    touch_sensor: float = TOUCH_SENSOR_NONE


@dataclass
class EnergyOrb:
    x: float
    y: float


class ArenaSimulation:
    def __init__(self, env, arena_width: int, arena_height: int) -> None:
        self.env = env
        self.arena_width = float(arena_width)
        self.arena_height = float(arena_height)
        self.population_size = int(rita.ritaEnvGetPopulationSize(env))
        self.energy_orb_count = _env_int(
            "RITA_AGENT_ENERGY_ORBS",
            DEFAULT_ENERGY_ORB_COUNT,
            1,
        )
        self.rng = random.Random()
        self.generation_index = 1
        self.generation_started_at = time.monotonic()
        self.show_sensors = _env_flag("RITA_AGENT_SHOW_SENSORS", True)
        self.sensor_draw_mode = _env_choice(
            "RITA_AGENT_SENSOR_DRAW_MODE",
            "full",
            ("hit", "full"),
        )
        self.sensor_scope = _env_choice(
            "RITA_AGENT_SENSOR_SCOPE",
            "all",
            ("selected", "all"),
        )
        self.sensor_focus_index = 0
        self.energy_text_cache: dict[int, object] = {}
        self.agents = [
            AgentState(
                individual_index=index,
                x=0.0,
                y=0.0,
                heading=0.0,
                energy=AGENT_START_ENERGY,
            )
            for index in range(self.population_size)
        ]
        self.energy_orbs = [
            EnergyOrb(0.0, 0.0) for _ in range(self.energy_orb_count)
        ]

        if self.population_size != EXPECTED_AGENT_COUNT:
            print(
                "Warning: Rita population is "
                f"{self.population_size}, expected {EXPECTED_AGENT_COUNT}.",
            )

        if self.show_sensors:
            print(
                "Sensor overlay enabled "
                f"(mode={self.sensor_draw_mode}, scope={self.sensor_scope})."
            )
            print(
                "Controls: TAB focus next agent, "
                "M toggle hit/full, A toggle selected/all, S toggle sensors."
            )

        self._reset_generation_state()

    def _random_position(self, radius: float) -> tuple[float, float]:
        min_x = radius + 1.0
        max_x = self.arena_width - radius - 1.0
        min_y = radius + 1.0
        max_y = self.arena_height - radius - 1.0
        x = self.rng.uniform(min_x, max_x)
        y = self.rng.uniform(min_y, max_y)
        return x, y

    def _spawn_agent(
        self, placed_agents: list[AgentState]
    ) -> tuple[float, float]:
        min_distance = (AGENT_DIAMETER + 1.0) ** 2
        for _ in range(1000):
            candidate_x, candidate_y = self._random_position(AGENT_RADIUS)
            if all(
                (
                    (candidate_x - other_agent.x) ** 2
                    + (candidate_y - other_agent.y) ** 2
                )
                >= min_distance
                for other_agent in placed_agents
            ):
                return candidate_x, candidate_y
        return self._random_position(AGENT_RADIUS)

    def _spawn_energy_orb(
        self, existing_orbs: list[EnergyOrb]
    ) -> tuple[float, float]:
        avoid_agent_distance = (AGENT_RADIUS + ENERGY_RADIUS + 2.0) ** 2
        avoid_orb_distance = (ENERGY_DIAMETER + 2.0) ** 2
        for _ in range(1000):
            candidate_x, candidate_y = self._random_position(ENERGY_RADIUS)
            near_agent = any(
                ((candidate_x - agent.x) ** 2 + (candidate_y - agent.y) ** 2)
                < avoid_agent_distance
                for agent in self.agents
                if agent.alive
            )
            if near_agent:
                continue
            near_orb = any(
                ((candidate_x - orb.x) ** 2 + (candidate_y - orb.y) ** 2)
                < avoid_orb_distance
                for orb in existing_orbs
            )
            if not near_orb:
                return candidate_x, candidate_y
        return self._random_position(ENERGY_RADIUS)

    def _reset_generation_state(self) -> None:
        placed_agents: list[AgentState] = []
        for agent in self.agents:
            spawn_x, spawn_y = self._spawn_agent(placed_agents)
            agent.x = spawn_x
            agent.y = spawn_y
            agent.heading = self.rng.uniform(-math.pi, math.pi)
            agent.energy = AGENT_START_ENERGY
            agent.alive = True
            agent.action = ActionState()
            agent.decay_accumulator = 0.0
            agent.touch_sensor = TOUCH_SENSOR_NONE
            placed_agents.append(agent)

        self.energy_orbs = []
        for _ in range(self.energy_orb_count):
            orb_x, orb_y = self._spawn_energy_orb(self.energy_orbs)
            self.energy_orbs.append(EnergyOrb(orb_x, orb_y))

        self.generation_started_at = time.monotonic()

    @staticmethod
    def _direction(angle: float) -> tuple[float, float]:
        return math.cos(angle), math.sin(angle)

    @staticmethod
    def _clamp(value: float, minimum: float, maximum: float) -> float:
        return min(max(value, minimum), maximum)

    @staticmethod
    def _combine_touch_sensor(current_value: float, new_value: float) -> float:
        if (
            TOUCH_SENSOR_PRIORITY[new_value]
            > TOUCH_SENSOR_PRIORITY[current_value]
        ):
            return new_value
        return current_value

    def _mark_touch_sensor(
        self, agent: AgentState, touch_value: float
    ) -> None:
        if not agent.alive:
            return
        agent.touch_sensor = self._combine_touch_sensor(
            agent.touch_sensor, touch_value
        )

    def _reset_touch_sensors(self) -> None:
        for agent in self.agents:
            agent.touch_sensor = TOUCH_SENSOR_NONE

    def _ray_to_wall_distance(
        self,
        start_x: float,
        start_y: float,
        dir_x: float,
        dir_y: float,
        max_distance: float,
    ) -> float:
        epsilon = 1e-9
        candidate_distances: list[float] = []

        if dir_x > epsilon:
            candidate_distances.append((self.arena_width - start_x) / dir_x)
        elif dir_x < -epsilon:
            candidate_distances.append((0.0 - start_x) / dir_x)

        if dir_y > epsilon:
            candidate_distances.append((self.arena_height - start_y) / dir_y)
        elif dir_y < -epsilon:
            candidate_distances.append((0.0 - start_y) / dir_y)

        positive_distances = [
            value for value in candidate_distances if value >= 0.0
        ]
        if not positive_distances:
            return -1.0

        hit_distance = min(positive_distances)
        if hit_distance <= max_distance:
            return hit_distance
        return -1.0

    def _wall_sensor_value(
        self, agent: AgentState, angle_offset: float
    ) -> float:
        dir_x, dir_y = self._direction(agent.heading + angle_offset)
        start_x = agent.x + dir_x * AGENT_RADIUS
        start_y = agent.y + dir_y * AGENT_RADIUS
        return self._ray_to_wall_distance(
            start_x=start_x,
            start_y=start_y,
            dir_x=dir_x,
            dir_y=dir_y,
            max_distance=WALL_SENSOR_RANGE,
        )

    def _agent_sensor_values(
        self, agent_index: int
    ) -> tuple[float, float, float]:
        agent = self.agents[agent_index]
        if not agent.alive:
            return -1.0, -1.0, AGENT_SENSOR_TARGET_NONE

        fwd_x, fwd_y = self._direction(agent.heading)
        right_x, right_y = self._direction(agent.heading + math.pi / 2.0)
        origin_x = agent.x + fwd_x * AGENT_RADIUS
        origin_y = agent.y + fwd_y * AGENT_RADIUS
        front_end_x = origin_x + fwd_x * AGENT_SENSOR_FORWARD_RANGE
        front_end_y = origin_y + fwd_y * AGENT_SENSOR_FORWARD_RANGE

        best_energy_metric = math.inf
        best_agent_metric = math.inf
        best_energy_forward = -1.0
        best_energy_lateral = -1.0
        best_agent_forward = -1.0
        best_agent_lateral = -1.0

        def _consider_target(
            target_x: float,
            target_y: float,
            target_radius: float,
            target_type: float,
        ) -> None:
            nonlocal best_energy_metric
            nonlocal best_agent_metric
            nonlocal best_energy_forward
            nonlocal best_energy_lateral
            nonlocal best_agent_forward
            nonlocal best_agent_lateral

            rel_x = target_x - origin_x
            rel_y = target_y - origin_y
            # Segment-circle intersection on forward segment:
            # from origin to (origin + forward*range).
            proj_forward = self._clamp(
                rel_x * fwd_x + rel_y * fwd_y,
                0.0,
                AGENT_SENSOR_FORWARD_RANGE,
            )
            closest_forward_x = origin_x + fwd_x * proj_forward
            closest_forward_y = origin_y + fwd_y * proj_forward
            diff_forward_x = target_x - closest_forward_x
            diff_forward_y = target_y - closest_forward_y
            if (diff_forward_x * diff_forward_x) + (
                diff_forward_y * diff_forward_y
            ) <= (target_radius * target_radius):
                lateral_projection = rel_x * right_x + rel_y * right_y
                metric = (
                    proj_forward * proj_forward
                    + lateral_projection * lateral_projection
                )
                candidate_lateral = self._clamp(
                    lateral_projection,
                    -AGENT_SENSOR_LATERAL_RANGE,
                    AGENT_SENSOR_LATERAL_RANGE,
                )
                if target_type == AGENT_SENSOR_TARGET_ENERGY:
                    if metric < best_energy_metric:
                        best_energy_metric = metric
                        best_energy_forward = proj_forward
                        best_energy_lateral = candidate_lateral
                elif metric < best_agent_metric:
                    best_agent_metric = metric
                    best_agent_forward = proj_forward
                    best_agent_lateral = candidate_lateral

            # Segment-circle intersection on lateral segment:
            # from (front - right*range) to (front + right*range).
            rel_front_x = target_x - front_end_x
            rel_front_y = target_y - front_end_y
            proj_lateral = self._clamp(
                rel_front_x * right_x + rel_front_y * right_y,
                -AGENT_SENSOR_LATERAL_RANGE,
                AGENT_SENSOR_LATERAL_RANGE,
            )
            closest_lateral_x = front_end_x + right_x * proj_lateral
            closest_lateral_y = front_end_y + right_y * proj_lateral
            diff_lateral_x = target_x - closest_lateral_x
            diff_lateral_y = target_y - closest_lateral_y
            if (diff_lateral_x * diff_lateral_x) + (
                diff_lateral_y * diff_lateral_y
            ) <= (target_radius * target_radius):
                metric = (
                    AGENT_SENSOR_FORWARD_RANGE * AGENT_SENSOR_FORWARD_RANGE
                    + proj_lateral * proj_lateral
                )
                if target_type == AGENT_SENSOR_TARGET_ENERGY:
                    if metric < best_energy_metric:
                        best_energy_metric = metric
                        best_energy_forward = AGENT_SENSOR_FORWARD_RANGE
                        best_energy_lateral = proj_lateral
                elif metric < best_agent_metric:
                    best_agent_metric = metric
                    best_agent_forward = AGENT_SENSOR_FORWARD_RANGE
                    best_agent_lateral = proj_lateral

        for other in self.agents:
            if not other.alive or other.individual_index == agent_index:
                continue
            _consider_target(
                other.x,
                other.y,
                AGENT_RADIUS,
                AGENT_SENSOR_TARGET_AGENT,
            )

        for orb in self.energy_orbs:
            _consider_target(
                orb.x,
                orb.y,
                ENERGY_RADIUS,
                AGENT_SENSOR_TARGET_ENERGY,
            )

        if best_energy_metric < math.inf:
            return (
                best_energy_forward,
                best_energy_lateral,
                AGENT_SENSOR_TARGET_ENERGY,
            )
        if best_agent_metric < math.inf:
            return (
                best_agent_forward,
                best_agent_lateral,
                AGENT_SENSOR_TARGET_AGENT,
            )
        return -1.0, -1.0, AGENT_SENSOR_TARGET_NONE

    def _set_inputs_for_individual(self, individual: int) -> None:
        agent = self.agents[individual]
        if agent.alive:
            sensor_values = {
                sensor_name: self._wall_sensor_value(agent, offset)
                for sensor_name, offset in WALL_SENSOR_OFFSETS
            }
            (
                sensor_forward,
                sensor_lateral,
                sensor_target_type,
            ) = self._agent_sensor_values(individual)
            energy_value = agent.energy
            sensor_touch = agent.touch_sensor
        else:
            sensor_values = {name: -1.0 for name, _ in WALL_SENSOR_OFFSETS}
            sensor_forward, sensor_lateral = -1.0, -1.0
            sensor_target_type = AGENT_SENSOR_TARGET_NONE
            energy_value = 0.0
            sensor_touch = TOUCH_SENSOR_NONE

        rita.ritaEnvSetNumber(self.env, individual, energy_value, "energy")
        for sensor_name, sensor_value in sensor_values.items():
            rita.ritaEnvSetNumber(
                self.env,
                individual,
                sensor_value,
                sensor_name,
            )
        rita.ritaEnvSetNumber(
            self.env,
            individual,
            sensor_forward,
            "agent_forward",
        )
        rita.ritaEnvSetNumber(
            self.env,
            individual,
            sensor_lateral,
            "agent_lateral",
        )
        rita.ritaEnvSetNumber(
            self.env,
            individual,
            sensor_target_type,
            "agent_target_type",
        )
        rita.ritaEnvSetNumber(
            self.env,
            individual,
            sensor_touch,
            "touch_sensor",
        )

    def _update_actions(self, individual: int) -> None:
        agent = self.agents[individual]
        if not agent.alive:
            agent.action = ActionState()
            return

        forward_value = rita.ritaEnvGetNumber(self.env, individual, "forward")
        left_value = rita.ritaEnvGetNumber(self.env, individual, "left")
        right_value = rita.ritaEnvGetNumber(self.env, individual, "right")

        forward_active = forward_value >= ACTION_THRESHOLD
        left_active = left_value >= ACTION_THRESHOLD
        right_active = right_value >= ACTION_THRESHOLD

        if left_active and right_active:
            left_active = False
            right_active = False

        agent.action = ActionState(
            forward=forward_active,
            left=left_active,
            right=right_active,
        )

    def _run_population_controller_step(self) -> None:
        for individual in range(self.population_size):
            self._set_inputs_for_individual(individual)
        rita.ritaEnvRun(self.env)
        for individual in range(self.population_size):
            self._update_actions(individual)

    @staticmethod
    def _consume_energy(agent: AgentState, amount: float) -> None:
        if not agent.alive:
            return
        agent.energy = max(0.0, agent.energy - amount)
        if agent.energy <= 0.0:
            agent.alive = False
            agent.action = ActionState()

    @staticmethod
    def _gain_energy(agent: AgentState, amount: float) -> None:
        if not agent.alive:
            return
        agent.energy = min(AGENT_MAX_ENERGY, agent.energy + amount)

    def _keep_inside_without_penalty(self, agent: AgentState) -> None:
        min_x = AGENT_RADIUS + 1.0
        max_x = self.arena_width - AGENT_RADIUS - 1.0
        min_y = AGENT_RADIUS + 1.0
        max_y = self.arena_height - AGENT_RADIUS - 1.0
        agent.x = min(max(agent.x, min_x), max_x)
        agent.y = min(max(agent.y, min_y), max_y)

    def _apply_movement_and_decay(self, delta_seconds: float) -> None:
        turn_radians = math.radians(TURN_SPEED_DEGREES_PER_SECOND)
        alive_count = sum(1 for agent in self.agents if agent.alive)
        decay_multiplier = (
            HALF_POPULATION_DECAY_MULTIPLIER
            if (alive_count * 2) <= self.population_size
            else 1.0
        )

        for agent in self.agents:
            if not agent.alive:
                continue

            if agent.action.left and not agent.action.right:
                agent.heading -= turn_radians * delta_seconds
            elif agent.action.right and not agent.action.left:
                agent.heading += turn_radians * delta_seconds

            if agent.action.forward:
                move_x, move_y = self._direction(agent.heading)
                move_x *= MOVE_SPEED_PIXELS_PER_SECOND * delta_seconds
                move_y *= MOVE_SPEED_PIXELS_PER_SECOND * delta_seconds
            else:
                move_x, move_y = 0.0, 0.0

            agent.x += move_x
            agent.y += move_y

            touched_wall = False
            if agent.x - AGENT_RADIUS < 0.0:
                agent.x = AGENT_RADIUS + 1.0
                touched_wall = True
            elif agent.x + AGENT_RADIUS > self.arena_width:
                agent.x = self.arena_width - AGENT_RADIUS - 1.0
                touched_wall = True

            if agent.y - AGENT_RADIUS < 0.0:
                agent.y = AGENT_RADIUS + 1.0
                touched_wall = True
            elif agent.y + AGENT_RADIUS > self.arena_height:
                agent.y = self.arena_height - AGENT_RADIUS - 1.0
                touched_wall = True

            if touched_wall:
                self._mark_touch_sensor(agent, TOUCH_SENSOR_WALL)
                self._consume_energy(agent, WALL_TOUCH_ENERGY_PENALTY)

            if not agent.alive:
                continue

            agent.decay_accumulator += (
                AGENT_ENERGY_DECAY_PER_SECOND
                * decay_multiplier
                * delta_seconds
            )
            if agent.decay_accumulator >= 1.0:
                energy_ticks = int(agent.decay_accumulator)
                agent.decay_accumulator -= float(energy_ticks)
                self._consume_energy(agent, float(energy_ticks))

    def _apply_agent_collisions(self) -> None:
        minimum_distance = AGENT_DIAMETER
        minimum_distance_squared = minimum_distance * minimum_distance

        for first_index in range(len(self.agents)):
            first_agent = self.agents[first_index]
            if not first_agent.alive:
                continue

            for second_index in range(first_index + 1, len(self.agents)):
                second_agent = self.agents[second_index]
                if not second_agent.alive:
                    continue

                diff_x = second_agent.x - first_agent.x
                diff_y = second_agent.y - first_agent.y
                distance_squared = diff_x * diff_x + diff_y * diff_y
                if distance_squared > minimum_distance_squared:
                    continue

                distance = math.sqrt(max(distance_squared, 1e-12))
                if distance < 1e-6:
                    normal_x, normal_y = self._direction(
                        self.rng.uniform(-math.pi, math.pi)
                    )
                else:
                    normal_x = diff_x / distance
                    normal_y = diff_y / distance

                overlap = max(0.0, minimum_distance - distance)
                knockback = overlap / 2.0 + 1.0

                first_agent.x -= normal_x * knockback
                first_agent.y -= normal_y * knockback
                second_agent.x += normal_x * knockback
                second_agent.y += normal_y * knockback

                self._keep_inside_without_penalty(first_agent)
                self._keep_inside_without_penalty(second_agent)

                self._mark_touch_sensor(first_agent, TOUCH_SENSOR_AGENT)
                self._mark_touch_sensor(second_agent, TOUCH_SENSOR_AGENT)
                self._consume_energy(first_agent, AGENT_TOUCH_ENERGY_PENALTY)
                self._consume_energy(second_agent, AGENT_TOUCH_ENERGY_PENALTY)

    def _apply_energy_orb_collisions(self) -> None:
        hit_distance = AGENT_RADIUS + ENERGY_RADIUS
        hit_distance_squared = hit_distance * hit_distance

        for orb_index, orb in enumerate(self.energy_orbs):
            picked_by_agent = None
            for agent in self.agents:
                if not agent.alive:
                    continue
                distance_squared = (agent.x - orb.x) ** 2 + (
                    agent.y - orb.y
                ) ** 2
                if distance_squared <= hit_distance_squared:
                    picked_by_agent = agent
                    break

            if picked_by_agent is None:
                continue

            self._mark_touch_sensor(picked_by_agent, TOUCH_SENSOR_ENERGY)
            self._gain_energy(picked_by_agent, ENERGY_ORB_GAIN)
            existing = [
                self.energy_orbs[position]
                for position in range(len(self.energy_orbs))
                if position != orb_index
            ]
            orb_x, orb_y = self._spawn_energy_orb(existing)
            self.energy_orbs[orb_index] = EnergyOrb(orb_x, orb_y)

    def step(self, delta_seconds: float) -> None:
        self._run_population_controller_step()
        self._reset_touch_sensors()
        self._apply_movement_and_decay(delta_seconds)
        self._apply_agent_collisions()
        self._apply_energy_orb_collisions()

        elapsed = time.monotonic() - self.generation_started_at
        time_elapsed = elapsed >= GENERATION_SECONDS
        alive_count = sum(1 for agent in self.agents if agent.alive)
        all_agents_dead = alive_count == 0

        if time_elapsed or all_agents_dead:
            best_credit = rita.ritaEnvNextGeneration(self.env)
            if time_elapsed and all_agents_dead:
                reason = "time limit and all-agents-dead event"
            elif time_elapsed:
                reason = "time limit"
            else:
                reason = "all-agents-dead event"
            print(
                "Generation "
                f"{self.generation_index} finished. "
                f"Reason: {reason}. "
                f"Best credit: {best_credit:.6f}"
            )
            self.generation_index += 1
            self._reset_generation_state()

    def _energy_label(self, font, value: int):
        if value not in self.energy_text_cache:
            text_surface = font.render(str(value), True, (240, 240, 240))
            self.energy_text_cache[value] = text_surface
        return self.energy_text_cache[value]

    @staticmethod
    def _draw_seven_segment_text(
        pygame_module,
        screen,
        text: str,
        x: int,
        y: int,
        color: tuple[int, int, int],
        scale: int = 2,
    ) -> None:
        segment_length = 3 * scale
        segment_height = 5 * scale
        thickness = max(1, scale)
        digit_width = segment_length + 2 * thickness
        digit_height = 2 * segment_height + 3 * thickness
        spacing = max(2, scale)

        for char in text:
            segments = SEVEN_SEGMENT_MAP.get(char)
            if segments is None:
                x += digit_width + spacing
                continue

            left = x
            right = x + digit_width
            top = y
            middle = y + segment_height + thickness
            bottom = y + digit_height
            upper = y + thickness
            lower = y + segment_height + 2 * thickness

            if "a" in segments:
                pygame_module.draw.line(
                    screen, color, (left, top), (right, top), thickness
                )
            if "b" in segments:
                pygame_module.draw.line(
                    screen, color, (right, upper), (right, middle), thickness
                )
            if "c" in segments:
                pygame_module.draw.line(
                    screen, color, (right, lower), (right, bottom), thickness
                )
            if "d" in segments:
                pygame_module.draw.line(
                    screen, color, (left, bottom), (right, bottom), thickness
                )
            if "e" in segments:
                pygame_module.draw.line(
                    screen, color, (left, lower), (left, bottom), thickness
                )
            if "f" in segments:
                pygame_module.draw.line(
                    screen, color, (left, upper), (left, middle), thickness
                )
            if "g" in segments:
                pygame_module.draw.line(
                    screen,
                    color,
                    (left, middle),
                    (right, middle),
                    thickness,
                )

            x += digit_width + spacing

    def cycle_sensor_focus(self) -> None:
        if self.population_size <= 0:
            return
        self.sensor_focus_index = (
            self.sensor_focus_index + 1
        ) % self.population_size

    def _next_alive_index(self, start_index: int) -> int:
        if self.population_size <= 0:
            return -1

        for offset in range(self.population_size):
            index = (start_index + offset) % self.population_size
            if self.agents[index].alive:
                return index
        return -1

    def _sensor_agent_indices(self) -> list[int]:
        if not self.show_sensors:
            return []

        if self.sensor_scope == "all":
            return [
                agent.individual_index for agent in self.agents if agent.alive
            ]

        selected_index = self._selected_agent_index()
        if selected_index < 0:
            return []
        return [selected_index]

    def _selected_agent_index(self) -> int:
        selected_index = self._next_alive_index(self.sensor_focus_index)
        if selected_index < 0:
            return -1
        self.sensor_focus_index = selected_index
        return selected_index

    def _draw_selected_agent_marker(self, pygame_module, screen) -> None:
        selected_index = self._selected_agent_index()
        if selected_index < 0:
            return

        selected_agent = self.agents[selected_index]
        center = (int(selected_agent.x), int(selected_agent.y))
        inner_radius = int(AGENT_RADIUS) + SELECTED_AGENT_INNER_RING_OFFSET
        outer_radius = int(AGENT_RADIUS) + SELECTED_AGENT_OUTER_RING_OFFSET

        pygame_module.draw.circle(
            screen,
            SELECTED_AGENT_RING_COLOR,
            center,
            inner_radius,
            width=SELECTED_AGENT_RING_WIDTH,
        )
        pygame_module.draw.circle(
            screen,
            SELECTED_AGENT_RING_COLOR,
            center,
            outer_radius,
            width=SELECTED_AGENT_RING_WIDTH,
        )

    def _draw_wall_sensor_overlay(
        self,
        pygame_module,
        screen,
        agent: AgentState,
    ) -> None:
        for _sensor_name, angle_offset in WALL_SENSOR_OFFSETS:
            dir_x, dir_y = self._direction(agent.heading + angle_offset)
            start_x = agent.x + dir_x * AGENT_RADIUS
            start_y = agent.y + dir_y * AGENT_RADIUS
            full_end_x = start_x + dir_x * WALL_SENSOR_RANGE
            full_end_y = start_y + dir_y * WALL_SENSOR_RANGE
            sensed_distance = self._wall_sensor_value(agent, angle_offset)

            if self.sensor_draw_mode == "full":
                pygame_module.draw.line(
                    screen,
                    SENSOR_LINE_COLOR,
                    (int(start_x), int(start_y)),
                    (int(full_end_x), int(full_end_y)),
                    2,
                )

            if sensed_distance >= 0.0:
                hit_x = start_x + dir_x * sensed_distance
                hit_y = start_y + dir_y * sensed_distance
                pygame_module.draw.line(
                    screen,
                    SENSOR_HIT_COLOR,
                    (int(start_x), int(start_y)),
                    (int(hit_x), int(hit_y)),
                    3,
                )
                pygame_module.draw.circle(
                    screen,
                    SENSOR_HIT_COLOR,
                    (int(hit_x), int(hit_y)),
                    3,
                )

    def _draw_agent_sensor_overlay(
        self,
        pygame_module,
        screen,
        agent: AgentState,
        agent_index: int,
    ) -> None:
        fwd_x, fwd_y = self._direction(agent.heading)
        right_x, right_y = self._direction(agent.heading + math.pi / 2.0)

        origin_x = agent.x + fwd_x * AGENT_RADIUS
        origin_y = agent.y + fwd_y * AGENT_RADIUS
        full_front_x = origin_x + fwd_x * AGENT_SENSOR_FORWARD_RANGE
        full_front_y = origin_y + fwd_y * AGENT_SENSOR_FORWARD_RANGE
        full_left_x = full_front_x - right_x * AGENT_SENSOR_LATERAL_RANGE
        full_left_y = full_front_y - right_y * AGENT_SENSOR_LATERAL_RANGE
        full_right_x = full_front_x + right_x * AGENT_SENSOR_LATERAL_RANGE
        full_right_y = full_front_y + right_y * AGENT_SENSOR_LATERAL_RANGE

        if self.sensor_draw_mode == "full":
            pygame_module.draw.line(
                screen,
                AGENT_SENSOR_LINE_COLOR,
                (int(origin_x), int(origin_y)),
                (int(full_front_x), int(full_front_y)),
                2,
            )
            pygame_module.draw.line(
                screen,
                AGENT_SENSOR_LINE_COLOR,
                (int(full_left_x), int(full_left_y)),
                (int(full_right_x), int(full_right_y)),
                2,
            )

        (
            sensed_forward,
            sensed_lateral,
            sensed_target_type,
        ) = self._agent_sensor_values(agent_index)
        if sensed_forward < 0.0:
            return

        sensed_x = (
            origin_x + (fwd_x * sensed_forward) + (right_x * sensed_lateral)
        )
        sensed_y = (
            origin_y + (fwd_y * sensed_forward) + (right_y * sensed_lateral)
        )
        forward_end_x = origin_x + (fwd_x * sensed_forward)
        forward_end_y = origin_y + (fwd_y * sensed_forward)
        hit_color = (
            AGENT_SENSOR_HIT_COLOR_AGENT
            if sensed_target_type == AGENT_SENSOR_TARGET_AGENT
            else AGENT_SENSOR_HIT_COLOR_ENERGY
        )

        # Draw forward and lateral components separately so their lengths
        # match the sensed (forward, lateral) values.
        pygame_module.draw.line(
            screen,
            hit_color,
            (int(origin_x), int(origin_y)),
            (int(forward_end_x), int(forward_end_y)),
            3,
        )
        pygame_module.draw.line(
            screen,
            hit_color,
            (int(forward_end_x), int(forward_end_y)),
            (int(sensed_x), int(sensed_y)),
            3,
        )
        pygame_module.draw.circle(
            screen,
            hit_color,
            (int(sensed_x), int(sensed_y)),
            4,
        )

    def _draw_sensor_overlays(self, pygame_module, screen) -> None:
        sensor_indices = self._sensor_agent_indices()
        for index in sensor_indices:
            agent = self.agents[index]
            if not agent.alive:
                continue

            self._draw_wall_sensor_overlay(pygame_module, screen, agent)
            self._draw_agent_sensor_overlay(
                pygame_module, screen, agent, index
            )

    def draw(self, pygame_module, screen, font) -> None:
        screen.fill((12, 14, 22))
        pygame_module.draw.rect(
            screen,
            (45, 45, 60),
            pygame_module.Rect(
                0,
                0,
                int(self.arena_width),
                int(self.arena_height),
            ),
            width=2,
        )

        for orb in self.energy_orbs:
            pygame_module.draw.circle(
                screen,
                (255, 230, 80),
                (int(orb.x), int(orb.y)),
                int(ENERGY_RADIUS),
            )

        for agent in self.agents:
            if not agent.alive:
                continue

            energy_ratio = agent.energy / AGENT_MAX_ENERGY
            red_channel = int(255.0 * (1.0 - energy_ratio))
            green_channel = int(120.0 + 120.0 * energy_ratio)
            agent_color = (red_channel, green_channel, 80)

            center = (int(agent.x), int(agent.y))
            pygame_module.draw.circle(
                screen,
                agent_color,
                center,
                int(AGENT_RADIUS),
                width=2,
            )

            face_x, face_y = self._direction(agent.heading)
            line_end = (
                int(agent.x + face_x * AGENT_RADIUS),
                int(agent.y + face_y * AGENT_RADIUS),
            )
            pygame_module.draw.line(
                screen,
                (240, 240, 240),
                center,
                line_end,
                width=2,
            )

            displayed_energy = int(round(agent.energy))
            if font is not None:
                text_surface = self._energy_label(font, displayed_energy)
                text_rect = text_surface.get_rect()
                text_rect.center = (
                    center[0],
                    center[1] - int(AGENT_RADIUS) - 10,
                )
                screen.blit(text_surface, text_rect)
            else:
                text = str(displayed_energy)
                offset_x = center[0] - (len(text) * 8) // 2
                offset_y = center[1] - int(AGENT_RADIUS) - 14
                self._draw_seven_segment_text(
                    pygame_module,
                    screen,
                    text,
                    offset_x,
                    offset_y,
                    (240, 240, 240),
                    scale=2,
                )

        self._draw_sensor_overlays(pygame_module, screen)
        self._draw_selected_agent_marker(pygame_module, screen)

        elapsed = time.monotonic() - self.generation_started_at
        remaining = max(0.0, GENERATION_SECONDS - elapsed)
        alive_count = sum(1 for agent in self.agents if agent.alive)
        status = (
            f"generation={self.generation_index} "
            f"time_left={remaining:6.1f}s "
            f"alive={alive_count}/{self.population_size}"
        )
        if self.show_sensors:
            selected_index = self._selected_agent_index()
            if selected_index >= 0:
                (
                    sensed_forward,
                    sensed_lateral,
                    sensed_target_type,
                ) = self._agent_sensor_values(selected_index)
                selected_agent = self.agents[selected_index]
                wall_values = {
                    sensor_name: self._wall_sensor_value(
                        selected_agent, angle_offset
                    )
                    for sensor_name, angle_offset in WALL_SENSOR_OFFSETS
                }
                touch_code = int(selected_agent.touch_sensor)
                touch_label = TOUCH_SENSOR_LABELS.get(touch_code, "unknown")
                status += (
                    f" focus={selected_index}"
                    f" af={sensed_forward:5.1f}"
                    f" al={sensed_lateral:5.1f}"
                    f" at={int(sensed_target_type):2d}"
                    f" ts={touch_label}:{touch_code:2d}"
                    f" wr={wall_values['wall_right']:4.1f}"
                    f" wrf={wall_values['wall_right_front']:4.1f}"
                    f" wf={wall_values['wall_forward']:4.1f}"
                    f" wlf={wall_values['wall_left_front']:4.1f}"
                    f" wl={wall_values['wall_left']:4.1f}"
                )
            if self.sensor_scope == "selected":
                status += (
                    f" sensors={self.sensor_draw_mode}/{self.sensor_scope}"
                    f"(idx={self.sensor_focus_index})"
                )
            else:
                status += (
                    f" sensors={self.sensor_draw_mode}/{self.sensor_scope}"
                )
        if font is not None:
            status_surface = font.render(status, True, (235, 235, 235))
            screen.blit(status_surface, (12, 10))
            overlay_width = 170
            overlay_line_height = 18
            overlay_padding = 8
            overlay_height = overlay_padding * 2 + overlay_line_height * len(
                KEY_CONTROL_HUD_LINES
            )
            overlay_rect = pygame_module.Rect(
                10,
                32,
                overlay_width,
                overlay_height,
            )
            pygame_module.draw.rect(screen, (16, 18, 28), overlay_rect)
            pygame_module.draw.rect(
                screen,
                (70, 74, 92),
                overlay_rect,
                width=1,
            )
            for line_index, line_text in enumerate(KEY_CONTROL_HUD_LINES):
                line_surface = font.render(line_text, True, (220, 224, 235))
                line_x = overlay_rect.x + overlay_padding
                line_y = (
                    overlay_rect.y
                    + overlay_padding
                    + line_index * overlay_line_height
                )
                screen.blit(line_surface, (line_x, line_y))
        else:
            pygame_module.display.set_caption(
                f"Rita Agent Arena (Python Sample) - {status}"
            )


def main() -> None:
    pygame = _load_or_install_pygame()

    print("Starting Rita Environment")
    print("Selecting EvoProg engine")
    os.environ["EVO_ENGINE"] = "EVOPROG"
    env = rita.ritaEnvStartFromFile(3, "./agentArena.rta")
    if not env:
        raise RuntimeError("Rita environment initialization failed.")

    pygame.init()

    display_info = pygame.display.Info()
    display_width = (
        display_info.current_w if display_info.current_w > 0 else 1280
    )
    display_height = (
        display_info.current_h if display_info.current_h > 0 else 720
    )
    minimum_arena_size = int(AGENT_DIAMETER + 4)
    max_window_width = max(
        minimum_arena_size,
        display_width - WINDOW_DECORATION_WIDTH_MARGIN,
    )
    max_window_height = max(
        minimum_arena_size,
        display_height - WINDOW_DECORATION_HEIGHT_MARGIN,
    )

    requested_width = _env_int(
        "RITA_AGENT_ARENA_WIDTH",
        max_window_width,
        minimum_arena_size,
    )
    requested_height = _env_int(
        "RITA_AGENT_ARENA_HEIGHT",
        max_window_height,
        minimum_arena_size,
    )
    arena_width = min(requested_width, max_window_width)
    arena_height = min(requested_height, max_window_height)

    if arena_width != requested_width or arena_height != requested_height:
        print(
            "Requested arena size "
            f"{requested_width}x{requested_height} exceeds display fit; "
            f"using {arena_width}x{arena_height}."
        )

    screen = pygame.display.set_mode((arena_width, arena_height))
    pygame.display.set_caption("Rita Agent Arena (Python Sample)")
    font, font_runtime_warnings, font_error = _initialize_pygame_font(pygame)
    if font_error is not None:
        if font_runtime_warnings:
            print(
                "pygame font runtime warnings detected: "
                f"{'; '.join(font_runtime_warnings)}"
            )
        print(
            "pygame font unavailable, using fallback label renderer: "
            f"{font_error}"
        )
        if sys.version_info >= (3, 14):
            print(
                "Hint: pygame font backends may be unavailable on Python "
                f"{sys.version_info.major}.{sys.version_info.minor}. "
                "Use Python 3.12/3.13 with a fresh venv for full font support."
            )
    clock = pygame.time.Clock()

    simulation = ArenaSimulation(
        env=env,
        arena_width=arena_width,
        arena_height=arena_height,
    )

    def _print_key_controls() -> None:
        for help_line in KEY_CONTROL_HELP_LINES:
            print(help_line)

    graphics_enabled = _env_flag("RITA_AGENT_GRAPHICS", True)
    _print_key_controls()
    print(f"Graphics enabled: {graphics_enabled}")
    last_step_time = time.monotonic()

    try:
        running = True
        while running:
            for event in pygame.event.get():
                if event.type == pygame.QUIT:
                    running = False
                elif (
                    event.type == pygame.KEYDOWN
                    and event.key == pygame.K_ESCAPE
                ):
                    running = False
                elif (
                    event.type == pygame.KEYDOWN and event.key == pygame.K_TAB
                ):
                    simulation.cycle_sensor_focus()
                elif event.type == pygame.KEYDOWN and event.key == pygame.K_s:
                    simulation.show_sensors = not simulation.show_sensors
                    print(f"Sensor overlay: {simulation.show_sensors}")
                elif event.type == pygame.KEYDOWN and event.key == pygame.K_m:
                    simulation.sensor_draw_mode = (
                        "full"
                        if simulation.sensor_draw_mode == "hit"
                        else "hit"
                    )
                    print(f"Sensor draw mode: {simulation.sensor_draw_mode}")
                elif event.type == pygame.KEYDOWN and event.key == pygame.K_a:
                    simulation.sensor_scope = (
                        "all"
                        if simulation.sensor_scope == "selected"
                        else "selected"
                    )
                    print(f"Sensor scope: {simulation.sensor_scope}")
                elif event.type == pygame.KEYDOWN and event.key == pygame.K_g:
                    graphics_enabled = not graphics_enabled
                    print(f"Graphics enabled: {graphics_enabled}")
                elif event.type == pygame.KEYDOWN and event.key == pygame.K_h:
                    _print_key_controls()

            if graphics_enabled:
                clock.tick(TARGET_FPS)
            else:
                clock.tick()

            current_step_time = time.monotonic()
            delta_seconds = current_step_time - last_step_time
            last_step_time = current_step_time
            simulation.step(delta_seconds)
            if graphics_enabled:
                simulation.draw(pygame, screen, font)
                pygame.display.flip()
    finally:
        rita.ritaEnvFinish(env)
        pygame.quit()


if __name__ == "__main__":
    main()
