# CedarCheck

**CedarCheck is a small C source checker that helps learners spot common unsafe C calls.** It reads `.c` and `.h` files locally, ignores comments and ordinary string contents when looking for calls, then prints a line number and a plain-language fix for each finding.

The project is written in C11 and has no third-party dependencies. It is a focused pattern checker, not a full C parser or a security audit.

## Why CedarCheck

Compiler warnings are useful, but they do not always explain why a call can be risky or what a beginner can try next. CedarCheck is meant to make a few common issues visible and explainable:

- unbounded input with `gets()`;
- unbounded copies with `strcpy()` and `strcat()`;
- unbounded formatting with `sprintf()`;
- `%s` and `%[` in `scanf()` family formats without a field width;
- non-literal format arguments in `printf()` family calls;
- shell command execution through `system()`.

## Build

You need GCC or Clang.

### Linux or macOS

```sh
cc -std=c11 -O2 -Wall -Wextra -Wpedantic cedarcheck.c -o cedarcheck
```

### Windows with MinGW-w64 GCC

```powershell
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic cedarcheck.c -o cedarcheck.exe
```

## Run

Scan one file or pass several files:

```sh
./cedarcheck examples/risky.c
./cedarcheck src/main.c include/project.h
```

On Windows, use `cedarcheck.exe` in place of `./cedarcheck`.

Example output:

```text
examples/risky.c:10: warning [C001] gets() cannot limit how much input is written.
  Safer next step: use fgets(buffer, sizeof buffer, stdin) and handle its newline.
examples/risky.c:11: warning [C002] this string copy/append call does not know the destination capacity.
  Safer next step: track the destination size and use a bounded operation with a checked remaining length.
examples/risky.c:12: warning [C003] sprintf() can write past the destination buffer.
  Safer next step: use snprintf() with the actual destination capacity and check its return value.
examples/risky.c:13: warning [C004] scanf format has %s or %[ without a field width.
  Safer next step: add a width smaller than the destination capacity, or read a line with fgets().
examples/risky.c:14: warning [C005] the format argument is not a string literal.
  Safer next step: if the value is user data, pass it as data, for example printf("%s", value).
examples/risky.c:15: warning [C006] system() sends a command string to a shell.
  Safer next step: prefer a library function; never build a shell command from untrusted input.
examples/risky.c: 6 warning(s).

CedarCheck found 6 warning(s). Review each one in context.
```

Exit statuses make it convenient to use in a simple script: `0` means no findings, `1` means findings were reported, and `2` means CedarCheck could not scan one or more files.

## Included examples

- `examples/risky.c` contains deliberately unsafe examples for CedarCheck to scan. **Do not compile or run that file.**
- `examples/clean.c` shows safer input and formatting patterns.

## What CedarCheck does not claim

CedarCheck checks visible source text. It does not expand macros, follow data through a program, understand every C expression, or prove that code is safe. A call through a function pointer or a risky pattern hidden behind a macro may be missed. Some findings need human review; for example, a non-literal format value may be a constant from another file.

Treat a warning as a useful question to investigate. A clean scan is not proof that a program has no bugs or security problems. Keep using compiler warnings, code review, and appropriate testing.

## License

MIT. See [LICENSE](LICENSE).
