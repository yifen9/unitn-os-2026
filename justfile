set shell := ["wsl", "-d", "Debian", "bash", "-lc"]

default:
    @just --list

build:
    make -C code build

fmt:
    clang-format -i code/src/*.c code/src/*.h

quality:
    python3 tools/quality.py

coverage:
    python3 tools/coverage.py

test-unit:
    mkdir -p build
    gcc -std=gnu11 -O2 -Wall -Wextra -pthread -Icode/src \
        tests/unit/test_core.c \
        $(ls code/src/*.c | grep -v '/main.c$') \
        -lcriterion -lm -o build/unit_tests
    cd code && ../build/unit_tests

test-func: build
    python3 -m pytest tests/functional -q

test-e2e: build
    python3 -m pytest tests/e2e -q

test: test-unit test-func test-e2e

report:
    cd report && latexmk -pdf -interaction=nonstopmode -halt-on-error report.tex >/dev/null

package names="Surname": build report
    python3 tools/package.py --names "{{names}}"

all: build quality test report
    @echo "pipeline complete"

clean:
    make -C code clean
    rm -rf build dist
    cd report && latexmk -C >/dev/null 2>&1 || true
    rm -f report/report.pdf
    find . -type d -name '__pycache__' -prune -exec rm -rf {} + 2>/dev/null || true
