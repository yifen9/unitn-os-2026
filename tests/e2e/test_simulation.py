import os
import re
import subprocess
import time

PID_FILE = "/tmp/restaurant.pid"


def run_sim(code_dir, args=(), timeout=120):
    return subprocess.run(
        ["bash", "bootstrap.sh", *args],
        cwd=code_dir,
        capture_output=True,
        text=True,
        timeout=timeout,
    )


def test_runs_to_completion(built_binary, code_dir):
    result = run_sim(code_dir)
    assert result.returncode == 0
    assert "[final]" in result.stdout


def test_order_draws_are_deterministic(built_binary, code_dir):
    first = run_sim(code_dir)
    second = run_sim(code_dir)
    orders_first = [line for line in first.stdout.splitlines() if line.startswith("[order]")]
    orders_second = [line for line in second.stdout.splitlines() if line.startswith("[order]")]
    assert len(orders_first) == 30
    assert orders_first == orders_second


def test_final_accounting_balances(built_binary, code_dir):
    result = run_sim(code_dir)
    match = re.search(r"\[final\] score=(-?\d+) served=(\d+) left=(\d+)", result.stdout)
    assert match is not None
    served = int(match.group(2))
    left = int(match.group(3))
    assert served + left == 30


def test_high_game_speed_is_stable(built_binary, code_dir):
    result = run_sim(code_dir, args=["--game-speed=100"])
    assert result.returncode == 0
    assert "[final]" in result.stdout


def test_status_snapshot_contains_required_fields(built_binary, code_dir):
    if os.path.exists(PID_FILE):
        os.remove(PID_FILE)
    proc = subprocess.Popen(
        ["bash", "bootstrap.sh", "--game-speed=4", "--total-customers=15"],
        cwd=code_dir,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    try:
        for _ in range(300):
            if os.path.exists(PID_FILE):
                break
            time.sleep(0.02)
        time.sleep(0.3)
        subprocess.run(["bash", "status.sh"], cwd=code_dir, check=True, timeout=30)
        stdout, _ = proc.communicate(timeout=120)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.communicate()

    assert "restaurant status" in stdout
    for field in [
        "score:",
        "customers in restaurant:",
        "customers left unserved:",
        "customers spawned:",
        "cook 0 queue length:",
        "resource burner:",
    ]:
        assert field in stdout

    capacity_line = re.search(r"customers in restaurant: (\d+)", stdout)
    assert capacity_line is not None
    assert int(capacity_line.group(1)) <= 10
