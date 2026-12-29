"""Writes the encoded frames that test_core reads."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools/mock-game"))
from mock_game import api, frame, types  # noqa: E402

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)


def write(name, data):
    (out / f"{name}.bin").write_bytes(data if isinstance(data, bytes) else data.SerializeToString())


flight = frame("flight", 7, 1.0)
write("flight", flight)
write("foot", frame("foot", 8, 1.0))
write("menu", frame("menu", 9, 1.0))
# An unknown field of each wire type, before and after the known ones.
unknown = bytes([0xF8, 0x06, 0x05, 0xF2, 0x06, 0x03, 1, 2, 3, 0xED, 0x06, 1, 2, 3, 4, 0xE1, 0x06, 1, 2, 3, 4, 5, 6, 7, 8])
write("unknown", unknown + flight.SerializeToString() + unknown)

long = frame("flight", 10, 1.0)
long.vehicle.state.name = "Я" * 100
for n in range(20):
    long.weapons.weapons.add(name="x" * 300, ready_to_fire=True)
    long.actor.state.location.hierarchy.add(display_name=f"Place number {n}")
long.vehicle.state.shields.faces.extend([1.0] * 10)
long.vehicle.state.master_mode.mode = 99
long.vehicle.state.flight.instruments.speed = float("nan")
write("long", long)

ev = frame("foot", 11, 1.0)
E = types.GameEvent
for name, seq in {"dead": [E.GAME_EVENT_TYPE_ACTOR_DEAD], "downed": [E.GAME_EVENT_TYPE_ACTOR_DOWNED],
                  "respawn": [E.GAME_EVENT_TYPE_ACTOR_RESPAWN],
                  "dead_respawn": [E.GAME_EVENT_TYPE_ACTOR_DEAD, E.GAME_EVENT_TYPE_ACTOR_RESPAWN]}.items():
    ev.ClearField("events")
    for t in seq:
        ev.events.events.add(type=t)
    write(name, ev)
