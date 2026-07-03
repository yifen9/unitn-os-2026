#!/usr/bin/env python3
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
CODE = PROJECT / "code"
REPORT_PDF = PROJECT / "report" / "report.pdf"
DIST = PROJECT / "dist"

DELIVERABLES = [
    "src",
    "Makefile",
    "bootstrap.sh",
    "status.sh",
    "lib.sh",
    ".env",
    "menu.csv",
    "resources.csv",
]


def stage_tree(stage):
    (stage / "code").mkdir(parents=True)
    shutil.copy2(REPORT_PDF, stage / "report.pdf")
    for item in DELIVERABLES:
        source = CODE / item
        target = stage / "code" / item
        if source.is_dir():
            shutil.copytree(source, target, ignore=shutil.ignore_patterns("*.o"))
        elif source.exists():
            shutil.copy2(source, target)
        else:
            print(f"missing deliverable: {source}", file=sys.stderr)
            sys.exit(2)
    for script in ("bootstrap.sh", "status.sh"):
        os.chmod(stage / "code" / script, 0o755)


def verify_build(stage):
    build = subprocess.run(["make", "build"], cwd=stage / "code",
                           capture_output=True, text=True)
    if build.returncode != 0:
        print("verification build failed:\n" + build.stdout + build.stderr, file=sys.stderr)
        sys.exit(3)
    subprocess.run(["make", "clean"], cwd=stage / "code",
                   capture_output=True, text=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--names", default="Surname")
    parser.add_argument("--no-verify", action="store_true")
    args = parser.parse_args()

    names = [n for n in args.names.replace(",", " ").split() if n]
    base = "_".join(names) if names else "Surname"

    if not REPORT_PDF.exists():
        print(f"missing report pdf: {REPORT_PDF}", file=sys.stderr)
        sys.exit(2)

    with tempfile.TemporaryDirectory(dir="/tmp") as tmp:
        stage = Path(tmp) / "pkg"
        stage_tree(stage)
        if not args.no_verify:
            verify_build(stage)
        DIST.mkdir(exist_ok=True)
        archive = DIST / f"{base}.tar.gz"
        subprocess.run(["tar", "czf", str(archive), "-C", str(stage),
                       "report.pdf", "code"], check=True)
        print(f"packaged: {archive}")


if __name__ == "__main__":
    main()
