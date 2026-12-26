# Shellayloi

![CI](https://github.com/danglayloi1/shellayloi/actions/workflows/ci.yml/badge.svg)

A Unix shell I wrote from scratch in C++20, with pipelines, redirection, job control, word splitting and globbing, tested against bash with a differential fuzzer.

![Shellayloi demo](docs/demo.gif)

## Features

- **Running programs:** `fork` / `execv` / `waitpid` with its own `PATH` search; exit status 127 for "command not found", 126 for "can't execute", 128+N when killed by signal N
- **Builtins:** `cd` (including `cd -` and `~`), `export`, `unset`, `exit`, `jobs`, `fg`, `bg`
- **Quoting:** `'single'`, `"double"`, backslash escapes
- **Expansion:** `$NAME`, `${NAME}`, `$?`, `~`, word splitting of unquoted expansions, and globbing (`*`, `?`, `[a-z]`, `[!...]`) with a hand-written matcher
- **Command lists:** `;`, `&&`, `||`, pipelines of any length, background jobs with `&`
- **Redirection:** `<`, `>`, `>>`, `2>`, `2>>`, `2>&1`, `>&2`, `&>`, also on builtins (the shell's own fds are saved and restored)
- **Job control:** every job runs in its own process group, so Ctrl-C and Ctrl-Z only reach the foreground job. Background jobs are reaped before each prompt with "Done" and "Stopped" notices, and terminal modes are saved and restored, so `vim`, Ctrl-Z, `fg` works.
- **Interactive details:** a prompt showing the current folder, Ctrl-C at the prompt starts a fresh line, and `exit` warns about stopped jobs
- **Errors like bash:** a syntax error runs nothing on the line and sets status 2
- **Customisation:** shell variables and `NAME=value` assignments (`X=1 cmd` for one command only), a startup file `~/.shellayloirc`, `alias`/`unalias`, `#` comments, and a custom `PROMPT` with the folder, git branch, last status and colours
- **Plugins:** `load` adds builtins from `.so` files at runtime; includes a Spotify plugin

## Build and run

Needs Linux (or WSL), CMake 3.20 or newer, and g++ with C++20.

```
cmake -S . -B build
cmake --build build
./build/shellayloi
```

## Plugins

Shellayloi can load new builtins at runtime from shared libraries (`.so` files), without being rebuilt:

    load ./build/hello.so
    hello world            # → hello from a plugin, world

A plugin exports one C function, `shellayloi_plugin_init`, and registers its builtins through it (see `src/plugin_api.h`). The shell loads it with `dlopen`/`dlsym`.

### Spotify plugin

Control Spotify from the shell (needs Spotify Premium):

    sp now                 # current song
    sp play | pause | next | prev
    sp play lac troi       # search and play a song

One-time setup: create an app in the Spotify developer dashboard with the redirect URI `http://127.0.0.1:8888/callback`, put `export SPOTIFY_CLIENT_ID=...` in `~/.shellayloirc`, then run `sp login`. The login uses OAuth with PKCE, so no client secret is needed. Tokens are stored in `~/.config/shellayloi/spotify.json` (readable only by you) and refreshed automatically.

## How it works

```mermaid
flowchart LR
    A[input line] --> B[lexer]
    B -->|tokens| C[parser]
    C -->|syntax tree| D[executor]
    D -->|expand each command| E[quotes, $vars, ~, splitting, globbing]
    D -->|fork, setpgid, dup2, execv| F[child processes]
    D <--> G[job table]
```

1. **Lexer** (`lexer.cpp`): splits the line into words and operators, keeping quotes in the words so the expander still knows what was quoted. It also recognises fd numbers such as the `2` in `2>`.
2. **Parser** (`parser.cpp`): a recursive-descent parser for `list → and/or → pipeline → command` that builds a syntax tree. `--ast` prints the tree for any input.
3. **Expander** (`expand.cpp`, `glob.cpp`): turns each raw word into zero or more arguments: removes quotes, expands variables and `~`, splits unquoted expansions on whitespace, and matches glob patterns against the folder.
4. **Executor** (`executor.cpp`, `jobs.cpp`, `builtins.cpp`): walks the tree, expanding each command just before it runs. External commands and pipelines go through a single `launch_job`, which sets up pipes, redirections, process groups and terminal ownership. Builtins run inside the shell with temporary redirections.

Debug modes: `./build/shellayloi --tokens` and `./build/shellayloi --ast` print the tokens or the tree for each input line.

The design decisions, and why I made them, are in [DESIGN.md](DESIGN.md).

## Testing

- **Behaviour tests:** `python3 judge/judge.py tests/cases/m1` (folders `m1` to `m6`) feeds each script to Shellayloi and to bash, and compares output and exit code.
- **Parser and glob unit tests:** `ctest --test-dir build`
- **Job control:** `python3 judge/pty_tests.py` drives the shell through a pseudo-terminal with pexpect: Ctrl-C, Ctrl-Z, `fg`, `bg`, `exit` with stopped jobs, and suspending vim.
- **Differential fuzzer:** `python3 judge/fuzz.py 5000 1` generates random scripts from the shell's grammar, runs each in Shellayloi and in bash in a fresh folder, and compares stdout, exit code and the files created. It also flags any AddressSanitizer or UBSan report. It found the empty-expansion bug and drove the word splitting and globbing work.

Everything builds with `-Wall -Wextra` and AddressSanitizer plus UBSan, and CI runs all of it on every push.

## Why I built it

I built Shellayloi over about two weeks of my winter break in December 2026, starting out barely knowing the Linux command line. I wanted to really learn how Linux works and to build something of my own with the C++ I know from competitive programming. Once the basic version worked, the fun part was making it my own.

## What I learned

**The hardest part was the lexer.** It isn't deep, but it has a lot of cases: quotes inside words, backslashes, `|` vs `||`, `>` vs `>>` vs `>&`, and `2>` (redirect fd 2) vs `2 >` (an argument, then a redirect). The code got long and easy to get lost in. What got me through was going step by step, one case at a time; writing the test cases first; and adding a `--tokens` mode, so I could see exactly what the lexer produced for any line.

**The part I'm proudest of is job control.** My "aha" moment was learning that Ctrl-C isn't sent to one process: the terminal sends it to its whole *foreground process group*. At first, Ctrl-C killed my shell along with the program, because they were in the same group. Once I understood that, the design followed: every job gets its own process group, the shell hands that group the terminal while the job runs, and takes it back afterwards. Getting Ctrl-Z, `fg`, `bg` and suspending `vim` to work reliably taught me more about Unix than anything else in the project.

## What's next

- AI helper commands (`ask`, `why`) as a plugin, which check suggested commands with Shellayloi's own parser before running anything
- shell functions (`name() { ... }`)

## Limitations

Shellayloi supports a subset of what bash does, not all of POSIX. Not supported yet:

- command substitution `$(...)`, subshells `( ... )`, here-documents, functions
- running script files or `-c`: commands are read from stdin only
- line editing and history (arrow keys)
- globbing in folder names (`*/x`) and in redirect targets
- `&` on a whole and/or list (`a && b &` runs in the foreground with a warning)
- input is read through buffered `std::cin`, so in a script a command that reads the shell's own stdin sees nothing (bash reads one byte at a time for that reason)

## License

See [LICENSE](LICENSE).