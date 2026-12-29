"""The device's connection code against the mock game, over a real socket."""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools/mock-game"))
from mock_game import Game  # noqa: E402

PROBE = os.environ["LINK_PROBE"]


def run(scenario, seconds, passphrase="test", retry_at=None):
    game = Game(scenario)
    server = game.serve("127.0.0.1:0")
    args = [PROBE, "127.0.0.1", str(game.port), passphrase, str(seconds)] + ([str(retry_at)] if retry_at else [])
    try:
        r = subprocess.run(args, capture_output=True, text=True, timeout=seconds + 15)
    finally:
        server.stop(0)
    assert r.returncode == 0, r.stderr
    assert game.other_calls == 0
    lines = [(int(m[1]), m[2], m[3]) for m in re.finditer(r"^ *(\d+) (\w+)(.*)$", r.stdout, re.M)]
    order = [s for i, (_, s, _) in enumerate(lines) if i == 0 or lines[i - 1][1] != s]
    return game, lines, order


# The scenarios mostly wait, so they run side by side; each test then looks at its own result.
JOBS = {
    "flight": ("flight", 3), "foot": ("foot", 2), "menu": ("menu", 3), "silent": ("silent", 7),
    "frozen": ("frozen", 9), "drop": ("drop", 8), "corrupt": ("corrupt", 3), "dead": ("dead", 10),
    "wrong": ("flight", 5, "wrong"), "manual": ("flight", 5, "wrong", 3), "rekey": ("rekey", 7, "test", 5),
}
with ThreadPoolExecutor(len(JOBS)) as pool:
    RESULTS = {k: f.result() for k, f in {k: pool.submit(run, *a) for k, a in JOBS.items()}.items()}


def test_flight():
    _, lines, order = RESULTS["flight"]
    assert order[-1] == "LIVE"
    assert "player=Kade_Ashford place=Port Tressler vehicle=1 ship=Drake Corsair" in lines[-1][2]


def test_foot():
    assert "vehicle=0" in RESULTS["foot"][1][-1][2]


def test_menu_and_silence_are_not_errors():
    for name in ("menu", "silent"):
        game, _, order = RESULTS[name]
        assert order[-1] == "WAITING" and game.calls == 1


def test_frozen():
    _, lines, order = RESULTS["frozen"]
    assert order[-2:] == ["LIVE", "STALE"]
    at = next(t for t, s, _ in lines if s == "STALE")
    assert 6500 < at < 8000


def test_drop_reconnects():
    game, _, order = RESULTS["drop"]
    assert game.calls >= 2 and order.count("LIVE") >= 2 and "OFFLINE" in order


def test_corrupt_frames_are_dropped():
    game, _, order = RESULTS["corrupt"]
    assert order[-1] == "LIVE" and game.calls == 1


def test_dead_then_alive():
    lives = [re.search(r"life=(\d)", rest)[1] for _, s, rest in RESULTS["dead"][1] if s == "LIVE"]
    assert "2" in lives and lives[-1] == "0"


def test_wrong_passphrase_stops():
    game, _, order = RESULTS["wrong"]
    assert order[-1] == "BAD_PASSPHRASE" and game.calls == 1


def test_manual_retry_is_one_attempt():
    game, _, order = RESULTS["manual"]
    assert order[-1] == "BAD_PASSPHRASE" and game.calls == 2


def test_new_passphrase_closes_the_stream():
    game, _, order = RESULTS["rekey"]
    assert "BAD_PASSPHRASE" in order and order[-1] == "LIVE" and game.calls == 2


def test_no_game():
    r = subprocess.run([PROBE, "127.0.0.1", "1", "x", "2"], capture_output=True, text=True, timeout=20)
    assert "OFFLINE" in r.stdout and "LIVE" not in r.stdout
