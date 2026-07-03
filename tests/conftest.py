import subprocess
from pathlib import Path

import pytest

PROJECT = Path(__file__).resolve().parents[1]
CODE = PROJECT / "code"


def write_env(path, **overrides):
    base = {
        "NUM_COOKS": 4,
        "NUM_WAITERS": 3,
        "MAX_CUSTOMERS": 10,
        "TOTAL_CUSTOMERS": 30,
        "MENU_FILE": str(CODE / "menu.csv"),
        "RESOURCES_FILE": str(CODE / "resources.csv"),
        "GAME_SPEED": 10,
        "RANDOM_SEED": 42,
    }
    base.update(overrides)
    lines = [f"{key}={value}" for key, value in base.items() if value is not None]
    path.write_text("\n".join(lines) + "\n")
    return path


@pytest.fixture(scope="session")
def code_dir():
    return CODE


@pytest.fixture(scope="session")
def built_binary(code_dir):
    subprocess.run(["make", "build"], cwd=code_dir, check=True, capture_output=True, text=True)
    binary = code_dir / "restaurant"
    assert binary.exists()
    return binary


@pytest.fixture
def make_env(tmp_path):
    def factory(**overrides):
        return write_env(tmp_path / "custom.env", **overrides)

    return factory
