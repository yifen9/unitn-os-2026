import os
import subprocess

PID_FILE = "/tmp/restaurant.pid"


def test_status_without_pidfile(code_dir):
    if os.path.exists(PID_FILE):
        os.remove(PID_FILE)
    result = subprocess.run(
        ["bash", "status.sh"],
        cwd=code_dir,
        capture_output=True,
        text=True,
        timeout=30,
    )
    assert result.returncode == 2
    assert "not found" in result.stderr.lower()


def test_status_with_stale_pidfile(code_dir):
    with open(PID_FILE, "w") as handle:
        handle.write("2147480000\n")
    try:
        result = subprocess.run(
            ["bash", "status.sh"],
            cwd=code_dir,
            capture_output=True,
            text=True,
            timeout=30,
        )
        assert result.returncode == 7
    finally:
        if os.path.exists(PID_FILE):
            os.remove(PID_FILE)
