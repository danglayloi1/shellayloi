# Shellayloi
![CI](https://github.com/danglayloi1/shellayloi/actions/workflows/ci.yml/badge.svg)

A Unix shell written from scratch in C++20, built to learn how processes, parsing, pipes and job control work.

## Status
Works now:
- runs programs (fork / execv / waitpid) with its own PATH search; "command not found" → 127
- builtins: `exit`, `cd` (incl. `cd -`, `~`), `export`, `unset`
- quoting: `'single'`, `"double"`, backslash escapes
- expansion: `$NAME`, `${NAME}`, `$?`, `~`, also inside words (`a$X`, `"$HOME/x"`)
- command lists: `;`, `&&`, `||`
- syntax errors reported like bash (nothing on the line runs, status 2)
- prompt shows the current folder
- pipelines of any length (a | b | c); status is the last command's
- redirection: <, >, >>, on external commands and builtins
- job control: each job runs in its own process group; Ctrl-C / Ctrl-Z reach only the foreground job
- background jobs with `&` (reaped before each prompt, "Done" notices)
- builtins: `jobs`, `fg`, `bg`

Next: hardening and tests (M6): stderr redirects (`2>`), interactive tests through a pseudo-terminal, fuzzing.

## How it works
    line → lexer → tokens → parser → syntax tree → executor
The lexer splits the line into words and operators (respecting quotes), a recursive-descent
parser builds a tree (list → and/or → pipeline → command), and the executor walks it,
expanding each command's words just before running it.

Debug modes: `./build/shellayloi --tokens` and `--ast` print the tokens or the tree for each input line.

## Build and run
    cmake -S . -B build
    cmake --build build
    ./build/shellayloi

## Tests
    ctest --test-dir build                     # parser unit tests
    python3 judge/judge.py tests/cases/m1      # m1, m2, m3: behaviour tests
Each behaviour test feeds commands to Shellayloi and compares its output and exit code with bash's.