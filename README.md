# Simple Linux Shell

A small Unix-style command shell written in C. It reads commands in a loop, parses them with support for quotes and escape characters, runs a few built-in commands itself, and launches every other program in a child process using `fork()`, `execvp()` and `waitpid()`.

I built this for **CMSC 421: Principles of Operating Systems** at UMBC (Fall 2026) to get hands-on practice with process creation, system calls and careful memory management in C.

## Features

- **Interactive prompt loop**: reads input of any length with `getline()`, so there is no fixed buffer size
- **Quote- and escape-aware parsing**: `echo "hello world"` passes one argument, not two
- **Runs external programs**: anything on your `PATH` (`ls`, `cat`, `grep`, ...) runs in a child process through `fork()` / `execvp()` / `waitpid()`
- **Built-in commands**:
  | Command | What it does |
  |---|---|
  | `exit` | Quits the shell (rejects extra arguments) |
  | `history` | Prints the last 10 commands entered |
  | `procread <file>` | Prints a file from the `/proc` filesystem, e.g. `procread cpuinfo` |
- **Command logging**: every command is also appended to a `.421history` file
- **Error handling**: unknown commands, bad built-in arguments and missing `/proc` files print an error instead of crashing
- **Careful memory management**: every token, argument and history entry is freed

## Example session

```text
$ ./shell
malachi@debian $ echo "hello world"
hello world
malachi@debian $ procread loadavg
0.08 0.03 0.01 1/112 2045
malachi@debian $ notacommand
shell: command not found: notacommand
malachi@debian $ history
echo "hello world"
procread loadavg
notacommand
history
malachi@debian $ exit
```

## Build and run

Requires Linux, `gcc`/`cc` and `make` (developed on Debian 12).

```bash
git clone https://github.com/imanimckellar/simple-linux-shell.git
cd simple-linux-shell

make build   # compile ./shell
make test    # run the unit tests for the parsing helpers
./shell      # start the shell
make clean   # remove compiled files
```

## Project structure

```text
.
├── shell.c              # Main loop, tokenizer, built-ins, fork/exec logic, history
├── utils.c / utils.h    # Parsing helpers (unescape, first_unquoted_space, ...)
├── tests/test_utils.c   # Unit tests for the helpers
└── Makefile             # build / test / clean targets
```

## How it works

1. **Read**: print the prompt and read a full line with `getline()`.
2. **Log**: append the line to `.421history` and to an in-memory ring of the last 10 commands.
3. **Tokenize**: split the line on spaces that are *not* inside quotes, growing the token array with `realloc()` as needed.
4. **Unescape**: strip quotes and process escape sequences to build a clean `argv[]`.
5. **Dispatch**: if the command is `exit`, `history` or `procread`, handle it in the shell. Otherwise `fork()` a child that calls `execvp()`, while the parent waits with `waitpid()`.
6. **Clean up**: free every token and argument before the next prompt.

## What I learned

- How a shell actually launches programs: the `fork()` → `exec()` → `wait()` pattern
- Why built-ins like `exit` must run in the parent process and not in a child
- Managing dynamic memory safely in C (`malloc`/`realloc`/`free`) without leaks
- Reading kernel and process information through the `/proc` virtual filesystem
- Handling edge cases: blank input, EOF (Ctrl+D), bad arguments and missing files

## Credits

- Course project for UMBC CMSC 421 (Fall 2026).
- `utils.c` and `utils.h` were provided as starter code and are © 2016 Lawrence Sebald, used under the BSD 2-Clause license included in those files. The shell itself (`shell.c`) is my own work.
