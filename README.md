# Shellayloi
![CI](https://github.com/danglayloi1/shellayloi/actions/workflows/ci.yml/badge.svg)

A Unix shell written in C++20, built from scratch to learn processes, pipes and job control.

## Status
Works now:
- runs programs (fork / execv / waitpid), with its own PATH search
- exit status: `$?`, "command not found" → 127
- builtins: `exit`, `cd` (incl. `cd -`), `export`, `unset`
- variable expansion: `$NAME`, `${NAME}`

Next: quotes and a proper parser (M3), then pipes and redirection (M4).

## Build and run
    cmake -S . -B build
    cmake --build build
    ./build/shellayloi

## Tests
    ctest --test-dir build
    python3 judge/judge.py tests/cases/m1
    python3 judge/judge.py tests/cases/m2

Each test feeds commands to Shellayloi and compares its output and exit code with bash's.