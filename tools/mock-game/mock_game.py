#!/usr/bin/env python3
"""A stand-in for the game's telemetry service, for work without Star Citizen.

    python mock_game.py --scenario flight --passphrase test

Scenarios: flight, foot, menu, silent, frozen, drop, rekey, corrupt, dead, tour.
"tour" plays all the others, 12 seconds each.
"""
import argparse
import math
import sys
import tempfile
import threading
import time
from concurrent import futures
from pathlib import Path

import grpc
from grpc_tools import protoc

PROTO = Path(__file__).resolve().parents[2] / "firmware/components/core/proto"
SERVICE = "sc.game.telemetry.v1.GameTelemetryService"
SCENARIOS = ["flight", "foot", "menu", "silent", "frozen", "drop", "rekey", "corrupt", "dead"]


def _load():
    out = tempfile.mkdtemp(prefix="sc-mock-")
    base = "sc/game/telemetry/v1/"
    import grpc_tools

    include = Path(grpc_tools.__file__).parent / "_proto"
    args = ["", f"-I{PROTO}", f"-I{include}", f"--python_out={out}", base + "api.proto", base + "types.proto"]
    if protoc.main(args):
        raise SystemExit("protoc failed")
    sys.path.insert(0, out)
    from sc.game.telemetry.v1 import api_pb2, types_pb2

    return api_pb2, types_pb2


api, types = _load()


def frame(kind, seq, t):
    """One frame. kind: flight, foot, menu or dead; t: seconds since the scenario began."""
    f = api.TelemetryStreamResponse()
    f.header.sequence = seq
    f.header.game_time_unix_ms = int(time.time() * 1000)
    f.game.state = types.GAME_STATE_FRONT_END if kind == "menu" else types.GAME_STATE_IN_GAME
    f.game.game_mode = "" if kind == "menu" else "SC_Default"
    if kind == "menu":
        return f

    wave = (math.sin(t / 4) + 1) / 2
    v = f.actor.vitals
    for gauge, cur, top in (
        (v.health, 100, 100), (v.oxygen, 1, 1), (v.thirst, 48, 100), (v.hunger, 22, 100), (v.body_temperature, 36.5, 40),
    ):
        gauge.current, gauge.max = cur, top
    v.heart_rate, v.gravity, v.pressure = 60 + 20 * wave, 1, 1
    s = f.actor.state
    s.player_name, s.uec_balance = "Kade_Ashford", 1250400
    for n in ("Stanton", "microTech", "Port Tressler"):
        s.location.hierarchy.add(id=n, display_name=n)
    s.location.jurisdiction.display_name = "microTech"
    s.location.armistice_zone = kind != "flight"
    f.actor.environment.external_temperature = 21
    f.actor.environment.breathable_atmosphere = True

    if kind != "flight":
        s.locomotion = types.ACTOR_LOCOMOTION_STATE_ON_FOOT
        s.crime_stat = 2 if kind == "dead" else 0
        if kind == "dead":
            v.health.current = 0 if t < 8 else 100
            if abs(t - 1) < 0.03:
                f.events.events.add(type=types.GameEvent.GAME_EVENT_TYPE_ACTOR_DEAD)
            if abs(t - 8) < 0.03:
                f.events.events.add(type=types.GameEvent.GAME_EVENT_TYPE_ACTOR_RESPAWN)
        return f

    s.locomotion = types.ACTOR_LOCOMOTION_STATE_SEATED
    ship = f.vehicle.state
    ship.name, ship.class_name, ship.manufacturer = "Drake Corsair", "DRAK_Corsair", "Drake Interplanetary"
    ship.type, ship.lights_enabled, ship.health = types.VEHICLE_TYPE_SPACESHIP, True, 0.97
    ship.doors.open_state, ship.doors.lock_state = 2, 1
    ship.shields.level = 0.2 + 0.8 * wave
    ship.shields.faces.extend([0.92, 0.88, 0.18, 0.41])
    ship.master_mode.mode, ship.master_mode.spooled = types.VEHICLE_MASTER_MODE_SCM, t % 10 > 2
    for name in ("powerplants", "engines", "weapons", "coolers", "life_support", "gravity_generators", "sensors",
                 "shield_generators", "shield_emitters"):
        setattr(ship.power, name, True)
    for name, state in zip(("pwr", "wpn", "thr", "shld", "cool", "qdrv", "radr", "prox", "hit", "misl"),
                           (1, 4, 1, 5, 2, 1, 1, 3, 1, 1)):
        setattr(ship.annunciators, name, state)
    ship.flight.state.gear = types.VEHICLE_COMPONENT_DEPLOYMENT_STATE_RETRACTED
    i = ship.flight.instruments
    i.speed, i.hydrogen_fuel, i.quantum_fuel, i.altitude = 167 + 100 * wave, 0.89, 0.83, 2400 + 500 * wave
    i.g_meter.current, i.g_meter.max, i.boost.reserves = 1 + wave, 9, 0.72
    q = ship.quantum_travel
    if t % 12 < 6:
        q.state, q.spool_ratio, q.calibration_ratio = types.QUANTUM_TRAVEL_STATE_ALIGNING, 1, (t % 6) / 6
    else:
        q.state, q.eta_seconds, q.remaining_distance_m = types.QUANTUM_TRAVEL_STATE_TRAVELING, 131 - t % 12, 1e9
    q.destination.display_name = "Port Tressler"
    f.weapons.preset_name = "All Weapons"
    for n in range(4):
        f.weapons.weapons.add(name="CF-447 Rhino Repeater", is_powered=True, ready_to_fire=n != 3)
    return f


class Game:
    """The service. Change .scenario or .passphrase at any time."""

    def __init__(self, scenario="flight", passphrase="test", interval=0.05):
        self.tour = scenario == "tour"
        self.passphrase, self.interval = passphrase, interval
        self.seq, self.calls, self.other_calls = 0, 0, 0
        self.set("flight" if self.tour else scenario)

    def set(self, scenario):
        self.scenario, self.since, self.rekeyed = scenario, time.monotonic(), False

    def step(self):
        """Moves the tour on."""
        if self.tour and time.monotonic() - self.since > 12:
            self.set(SCENARIOS[(SCENARIOS.index(self.scenario) + 1) % len(SCENARIOS)])
            print("scenario:", self.scenario, flush=True)

    def _check(self, ctx):
        if dict(ctx.invocation_metadata()).get("authorization") != f"Bearer {self.passphrase}":
            ctx.abort(grpc.StatusCode.UNAUTHENTICATED, "wrong passphrase")

    def stream(self, _request, ctx):
        self.calls += 1
        self._check(ctx)
        last = None
        while ctx.is_active():
            self.step()
            kind, t = self.scenario, time.monotonic() - self.since
            if kind == "drop" and t % 4 > 2:
                ctx.abort(grpc.StatusCode.UNAVAILABLE, "the game went away")
            if kind == "rekey" and t > 2 and not self.rekeyed:
                self.rekeyed = True
                ctx.abort(grpc.StatusCode.UNAUTHENTICATED, "new passphrase")
            if kind != "silent":
                if not (kind == "frozen" and t > 2 and last):
                    self.seq += 1
                    body = kind if kind in ("foot", "menu", "dead") else "flight"
                    last = frame(body, self.seq, t).SerializeToString()
                yield last[: len(last) // 2] + b"\xff" if kind == "corrupt" and self.seq % 2 else last
            time.sleep(self.interval)

    def _other(self, _request, ctx):
        self.other_calls += 1
        ctx.abort(grpc.StatusCode.UNIMPLEMENTED, "the companion only reads")

    def serve(self, address="0.0.0.0:2942"):
        server = grpc.server(futures.ThreadPoolExecutor(8))
        raw = lambda b: b
        server.add_generic_rpc_handlers((grpc.method_handlers_generic_handler(SERVICE, {
            "TelemetryStream": grpc.unary_stream_rpc_method_handler(self.stream, raw, raw),
            "TriggerGameAction": grpc.unary_unary_rpc_method_handler(self._other, raw, raw),
        }),))
        self.port = server.add_insecure_port(address)
        server.start()
        return server


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--scenario", choices=SCENARIOS + ["tour"], default="flight")
    p.add_argument("--passphrase", default="test")
    p.add_argument("--port", type=int, default=2942)
    a = p.parse_args()
    game = Game(a.scenario, a.passphrase)
    server = game.serve(f"0.0.0.0:{a.port}")
    print(f"mock game on port {game.port}, scenario {a.scenario}", flush=True)
    try:
        threading.Event().wait()
    except KeyboardInterrupt:
        server.stop(0)
