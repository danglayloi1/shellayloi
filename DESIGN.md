# Design decisions

The main decisions I made while building Shellayloi, and why.

## 1. Expand words just before each command runs

In `export X=1; echo $X`, the second command must see the value set by the first. So the lexer keeps every word raw, quotes included, and the executor expands a command's words only when it is about to run that command. Keeping the quotes until then also tells the expander which parts were quoted: an unquoted `$X` is split on whitespace and can glob, a quoted one can't.

## 2. Recursive-descent parser with a printable tree

One function per grammar level (`list → and/or → pipeline → command`), so the code mirrors operator precedence. The whole line is parsed before anything runs, so a syntax error runs nothing, as in bash. A `dump` function prints the tree in a fixed text form, which makes the parser easy to unit-test.

## 3. One process group per job

The terminal sends Ctrl-C and Ctrl-Z to its whole *foreground process group*. In my first version the shell shared a group with its children, so Ctrl-C killed the shell too. Now every job goes through one `launch_job`, gets its own process group, and is given the terminal while it runs. The shell ignores the job-control signals itself. What mattered in the details:
- **Both parent and child call `setpgid` and `tcsetpgrp`,** so the terminal is ready whichever runs first. Without that, `vim` was stopped by SIGTTOU before the shell handed it the terminal.
- **The child resets signals before `execv`,** because ignored signals survive `execv`.
- **Waiting uses `waitpid(-pgid, ..., WUNTRACED)`,** so it covers only this job and also notices stops. Background jobs are reaped with `WNOHANG` before each prompt.
- **Terminal modes are saved** when a job stops and restored on `fg`.

## 4. Builtins run inside the shell, with temporary redirections

`cd` and `export` must change the shell itself, but `cd /nope 2> err` should redirect only that one command. The fds a builtin's redirections touch are copied to fd 10 or higher (`F_DUPFD_CLOEXEC`), redirected, and put back afterwards. Inside a pipeline or with `&`, a builtin runs in a child, as in bash.

## 5. Fields and my own glob matcher

One word can become zero, one or many arguments (`$UNSET`, `$X`, `*.txt`), and only unquoted `*`, `?` and `[` are wildcards. Each field keeps its text, plus a pattern version in which quoted wildcard characters are escaped. The matcher tokenizes the pattern (literal, `?`, `*`, character class) and runs a DP over the tokens, in O(pattern × name) time. Only the last path component can contain wildcards.

## 6. bash as the oracle for every test

Fixed scripts (`judge.py`), pseudo-terminal job-control tests (`pty_tests.py`) and a differential fuzzer (`fuzz.py`) all compare Shellayloi with bash instead of hand-written expected output. For the fuzzer, the real work was removing false alarms: no file redirections inside pipelines (they race), `< /dev/null` for commands that read stdin, error-message prefixes stripped before comparing, and `LC_ALL=C` for sorting. It found the empty-expansion bug, and widening it drove the word splitting and globbing work.