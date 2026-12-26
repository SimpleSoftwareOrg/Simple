# tools/ramlimit

Compares the fixed memory of a program with what its service may use, before the change lands.

Only Python's standard library (3.12) is used. It reads 64-bit little-endian ELF program files.

```
python3 -I -B tools/ramlimit/ramlimit.py PROGRAM... --limits FILE [--before PROGRAM]
```

Exit 0: every program fits. Exit 1: one needs more than its limit, or no limit is named for it. Exit 2: wrong call, or a
file cannot be read.

## Limits file

One line per program, separated by tabs: file name (without its folder), limit in bytes, reserve in bytes. Empty lines
and lines starting with `#` are ignored.

```
# invented example
alpha	1052767	4096
```

## Example output

```
alpha: red, 1048672 fixed and 4096 in reserve are 1052768 bytes, 1 over the limit of 1052767
  1048576 buffer
  48 table
  8 alias
```

## Notes

- **What is counted:** all writable parts as they are in memory. Our programs take no memory later, so this is what they
  need, plus the reserve.
- **What belongs into the reserve:** stacks, memory of each thread, the C library and other shared libraries, buffers of
  the system. This program cannot see them.
- It does not round to pages, so a program can need up to two pages more for each part. Give the reserve room for it.
- The limit is not checked against the service. Whoever writes `FILE` takes the number from the start file of the
  service, not from memory.
- Names need a symbol table; a stripped program is judged all the same.
- A compiler may put a number behind the name of a local `static` variable. So with `--before` a variable can seem new
  because another one was added.
- Run tests: `python3 -I -B tools/ramlimit/tests/test_ramlimit.py -v`. Nothing calls this program in the CI yet.
