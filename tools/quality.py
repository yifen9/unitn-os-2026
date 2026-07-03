#!/usr/bin/env python3
import subprocess
import sys
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
CODE = PROJECT / "code"
SRC = CODE / "src"

C_SOURCES = sorted(SRC.glob("*.c"))
C_HEADERS = sorted(SRC.glob("*.h"))
SH_FILES = [CODE / "bootstrap.sh", CODE / "status.sh", CODE / "lib.sh"]


def run(name, cmd):
    print(f"== {name} ==", flush=True)
    result = subprocess.run(cmd, capture_output=True, text=True)
    output = (result.stdout + result.stderr).strip()
    if output:
        print(output)
    print(f"-> {name} rc={result.returncode}\n", flush=True)
    return result.returncode


def main():
    failures = []

    if run("clang-format", ["clang-format", "--dry-run", "--Werror",
                            *map(str, C_SOURCES + C_HEADERS)]) != 0:
        failures.append("clang-format")

    if run("cppcheck", ["cppcheck", "--enable=warning,performance,portability",
                        "--std=c11", "--error-exitcode=1", "--inline-suppr",
                        "--suppress=missingIncludeSystem",
                        "--suppress=normalCheckLevelMaxBranches",
                        "--suppress=checkersReport", "--quiet",
                        f"-I{SRC}", *map(str, C_SOURCES)]) != 0:
        failures.append("cppcheck")

    if run("shellcheck", ["shellcheck", "--exclude=SC1091,SC2034",
                         *map(str, SH_FILES)]) != 0:
        failures.append("shellcheck")

    run("clang-tidy", ["clang-tidy", *map(str, C_SOURCES), "--",
                      "-std=gnu11", f"-I{SRC}"])

    if failures:
        print("QUALITY FAIL: " + ", ".join(failures))
        sys.exit(1)
    print("QUALITY OK")


if __name__ == "__main__":
    main()
