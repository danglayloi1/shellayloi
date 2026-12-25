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
- stderr and fd redirects: `2>`, `2>>`, `2>&1`, `>&2`, `&>`
- word splitting of unquoted expansions (`$X` with `X='a  b'` gives two arguments)
- globbing `*`, `?`, `[a-z]`, `[!...]` with a hand-written matcher (tokenizer + DP)

Next: polish and write-up (M7), then aliases, startup file and plugins (M8).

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

## Testing
- **Behaviour tests:** `judge/judge.py` runs each script in Shellayloi and bash and compares output and exit code
- **Parser and glob unit tests:** `ctest --test-dir build`
- **Job control:** `judge/pty_tests.py` drives the shell through a pseudo-terminal (Ctrl-C, Ctrl-Z, `fg`, `bg`, vim suspend)
- **Differential fuzzer:** `judge/fuzz.py N SEED` generates random scripts and compares Shellayloi with bash
  (stdout, exit code, files created). It found the empty-expansion bug and drove word splitting and globbing.