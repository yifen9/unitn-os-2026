import subprocess


def run_bootstrap(code_dir, *args):
    return subprocess.run(
        ["bash", "bootstrap.sh", *args],
        cwd=code_dir,
        capture_output=True,
        text=True,
        timeout=30,
    )


def test_missing_env_file(code_dir):
    result = run_bootstrap(code_dir, "--env-file=/nonexistent/missing.env")
    assert result.returncode == 2
    assert "not found" in result.stderr.lower()


def test_missing_required_key(code_dir, make_env):
    env = make_env(RANDOM_SEED=None)
    result = run_bootstrap(code_dir, f"--env-file={env}")
    assert result.returncode == 1


def test_non_integer_override(code_dir, make_env):
    env = make_env()
    result = run_bootstrap(code_dir, f"--env-file={env}", "--num-cooks=abc")
    assert result.returncode == 1


def test_zero_cooks_rejected(code_dir, make_env):
    env = make_env(NUM_COOKS=0)
    result = run_bootstrap(code_dir, f"--env-file={env}")
    assert result.returncode == 1


def test_bad_game_speed(code_dir, make_env):
    env = make_env(GAME_SPEED="fast")
    result = run_bootstrap(code_dir, f"--env-file={env}")
    assert result.returncode == 1


def test_malformed_menu_header(code_dir, make_env, tmp_path):
    bad_menu = tmp_path / "bad_menu.csv"
    bad_menu.write_text("wrong,header,here\nx,1,2\n")
    env = make_env(MENU_FILE=str(bad_menu))
    result = run_bootstrap(code_dir, f"--env-file={env}")
    assert result.returncode == 3


def test_malformed_resources_row(code_dir, make_env, tmp_path):
    bad_res = tmp_path / "bad_res.csv"
    bad_res.write_text("resource,quantity,clean_time\nburner,notanumber,1\n")
    env = make_env(RESOURCES_FILE=str(bad_res))
    result = run_bootstrap(code_dir, f"--env-file={env}")
    assert result.returncode == 3


def test_unknown_argument(code_dir):
    result = run_bootstrap(code_dir, "positional-garbage")
    assert result.returncode == 1


def test_menu_requirement_exceeds_resource_total(built_binary, code_dir, make_env, tmp_path):
    over_menu = tmp_path / "over_menu.csv"
    over_menu.write_text("name,price,time,requirements\nOver,5,5,burner:99\n")
    env = make_env(MENU_FILE=str(over_menu), TOTAL_CUSTOMERS=2, GAME_SPEED=50)
    result = run_bootstrap(code_dir, f"--env-file={env}")
    assert result.returncode == 1
    assert "initialization error" in result.stderr.lower()
