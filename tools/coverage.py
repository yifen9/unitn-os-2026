#!/usr/bin/env python3
import glob
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
CODE = PROJECT / "code"
SRC = CODE / "src"
BUILD = PROJECT / "build"

COV_CFLAGS = "-std=gnu11 -O0 -g --coverage -pthread"
COV_LDFLAGS = "--coverage -pthread -lm"


def sh(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


def instrumented_build():
    sh(["make", "clean"], cwd=CODE)
    for f in glob.glob(str(SRC / "*.gcda")) + glob.glob(str(SRC / "*.gcno")):
        os.remove(f)
    r = sh(["make", "build", f"CFLAGS={COV_CFLAGS}", f"LDFLAGS={COV_LDFLAGS}"], cwd=CODE)
    if r.returncode != 0:
        print(r.stdout + r.stderr, file=sys.stderr)
        sys.exit(1)


def run_unit(fault_so):
    objs = [o for o in sorted(glob.glob(str(SRC / "*.o"))) if not o.endswith("main.o")]
    unit = str(BUILD / "unit_cov")
    BUILD.mkdir(exist_ok=True)
    r = sh(["gcc", "-O0", "--coverage", "-pthread", f"-I{SRC}",
            str(PROJECT / "tests" / "unit" / "test_core.c"), *objs,
            "-lcriterion", "-lm", "-o", unit])
    if r.returncode != 0:
        print(r.stdout + r.stderr, file=sys.stderr)
        sys.exit(1)
    sh([unit], cwd=CODE)


def base_env(**extra):
    env = dict(os.environ)
    env.update({"MENU_FILE": str(CODE / "menu.csv"), "RESOURCES_FILE": str(CODE / "resources.csv")})
    env.update(extra)
    return env


def run_binary(env, timeout=40):
    try:
        subprocess.run([str(CODE / "restaurant")], env=env, timeout=timeout,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    except subprocess.TimeoutExpired:
        pass


def normal_runs():
    subprocess.run([sys.executable, "-m", "pytest", "tests/functional", "tests/e2e", "-q"],
                   cwd=PROJECT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for cfg in [("2", "2", "2", "6", "40", "3"), ("6", "1", "3", "12", "80", "7"),
                ("1", "4", "1", "5", "100", "99")]:
        nc, nw, mc, tc, gs, sd = cfg
        run_binary(base_env(NUM_COOKS=nc, NUM_WAITERS=nw, MAX_CUSTOMERS=mc,
                            TOTAL_CUSTOMERS=tc, GAME_SPEED=gs, RANDOM_SEED=sd))


def error_runs():
    e = base_env(NUM_COOKS="4", NUM_WAITERS="3", MAX_CUSTOMERS="10", TOTAL_CUSTOMERS="30",
                 GAME_SPEED="10")
    e.pop("RANDOM_SEED", None)
    run_binary(e, timeout=10)

    over = Path(tempfile.gettempdir()) / "over_menu.csv"
    over.write_text("name,price,time,requirements\nOver,5,5,burner:99\n")
    run_binary(base_env(NUM_COOKS="2", NUM_WAITERS="1", MAX_CUSTOMERS="2", TOTAL_CUSTOMERS="2",
                        GAME_SPEED="100", RANDOM_SEED="1", MENU_FILE=str(over)), timeout=10)

    pid = Path("/tmp/restaurant.pid")
    if pid.exists() and not pid.is_dir():
        pid.unlink()
    pid.mkdir(exist_ok=True)
    run_binary(base_env(NUM_COOKS="2", NUM_WAITERS="1", MAX_CUSTOMERS="2", TOTAL_CUSTOMERS="2",
                        GAME_SPEED="100", RANDOM_SEED="1"), timeout=10)
    try:
        pid.rmdir()
    except OSError:
        pass


def fault_runs(fault_so):
    def fault(kind, at):
        env = base_env(NUM_COOKS="1", NUM_WAITERS="1", MAX_CUSTOMERS="2", TOTAL_CUSTOMERS="2",
                       GAME_SPEED="100", RANDOM_SEED="1", LD_PRELOAD=fault_so,
                       RST_FAIL_KIND=kind, RST_FAIL_AT=str(at))
        run_binary(env, timeout=10)

    for at in (1, 2):
        fault("sem", at)
    for at in (1, 2, 4):
        fault("pthread", at)
    for at in range(1, 9):
        fault("realloc", at)
    for at in range(1, 61):
        fault("calloc", at)


def main():
    instrumented_build()
    fault_so = str(BUILD / "faultinject.so")
    BUILD.mkdir(exist_ok=True)
    sh(["gcc", "-shared", "-fPIC", "-O0", str(PROJECT / "tests" / "faultinject.c"),
        "-ldl", "-o", fault_so])
    run_unit(fault_so)
    normal_runs()
    error_runs()
    fault_runs(fault_so)
    report = sh(["gcovr", "--root", str(CODE), str(SRC)])
    print(report.stdout + report.stderr)


if __name__ == "__main__":
    main()
