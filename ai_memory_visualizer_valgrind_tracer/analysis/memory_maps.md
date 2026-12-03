# Memory Maps

Addresses are from sample runs and change between runs.

## 1. stack_example

Call chain: `main` -> `walk_stack(0..3, 3)` -> `dump_frame`

| Point | Stack change |
|---|---|
| `walk_stack(d)` entry | New frame: `depth`, `max_depth`, `marker = d * 10` |
| `dump_frame("enter", d)` entry | New frame: `label`, `depth`, `local_int = 100 + d`, `local_buf[16]`, `p_local` |
| `p_local = &local_int` | `*p_local` aliases `local_int` |
| `local_buf[0..1]` assigned | `'A' + d`, `'\0'`; other 14 bytes uninitialized |
| `dump_frame` return | Its frame and variables end |
| `walk_stack(d + 1)` (d < 3) | New frame; caller frames stay alive |
| `dump_frame("exit", d)` | New frame; variables are created again |
| `walk_stack(d)` return | `marker` ends; order is 3, 2, 1, 0 |

| depth | `&local_int` = `p_local` | `local_int` | `local_buf[0]` | `&marker` | `marker` |
|---|---|---|---|---|---|
| 0 | `0x7ffecfb05ba4` | 100 | A | `0x7ffecfb05bf4` | 0 |
| 1 | `0x7ffecfb05b74` | 101 | B | `0x7ffecfb05bc4` | 10 |
| 2 | `0x7ffecfb05b44` | 102 | C | `0x7ffecfb05b94` | 20 |
| 3 | `0x7ffecfb05b14` | 103 | D | `0x7ffecfb05b64` | 30 |

Deepest point, while `dump_frame` runs at depth 3:

```
higher addresses
  main
  walk_stack(0)  marker=0
  walk_stack(1)  marker=10
  walk_stack(2)  marker=20
  walk_stack(3)  marker=30
  dump_frame     local_int=103, p_local -> local_int
lower addresses
```

- Each depth is `0x30` bytes lower than the previous one in this run.
- `local_int` has the same address on enter and exit at a given depth, but it is a different object: the stack space is reused.
- The program makes no explicit heap allocation.

| Object | Storage | Lifetime |
|---|---|---|
| `depth`, `max_depth`, `marker` | stack (`walk_stack`) | one set per call, until that call returns |
| `label`, `depth`, `local_int`, `local_buf`, `p_local` | stack (`dump_frame`) | until that `dump_frame` call returns |

## 2. heap_example

| Line | Event | Heap state |
|---|---|---|
| 51, 14 | `malloc` `Person` (16 bytes) | alice struct live |
| 51, 21 | `malloc(6)` | `"Alice"` live |
| 52, 14 | `malloc` `Person` (16 bytes) | bob struct live |
| 52, 21 | `malloc(4)` | `"Bob"` live |
| 66 | `free(bob->name)` | `"Bob"` ended |
| 67 | `free(bob)` | bob struct ended; `bob` dangles |
| 69, 41 | `person_free_partial(alice)` | alice struct ended; `alice` dangles; `"Alice"` leaked |

```
STACK (main)      HEAP (before line 66)
alice  ------->   Person { name --> "Alice", age 30 }
bob    ------->   Person { name --> "Bob",   age 41 }
```

- Aliases: in `person_new`, the returned `p` becomes `alice` or `bob`. In `person_free_partial`, `p` aliases `*alice`.
- `p`, `i`, `len` end when `person_new` returns; the heap blocks stay alive.
- `name` argument points to a string literal (static storage); it is copied to the heap.

| Object | Storage | Lifetime |
|---|---|---|
| `alice`, `bob` (pointers) | stack (`main`) | until `main` returns |
| `p`, `name`, `age`, `i`, `len` | stack (`person_new`) | until that call returns |
| alice `Person` | heap | line 14 to line 41 |
| `"Alice"` copy | heap | line 21 to program exit (never freed) |
| bob `Person` | heap | line 14 to line 67 |
| `"Bob"` copy | heap | line 21 to line 66 |

**Valgrind:** 6 bytes definitely lost, allocated at `heap_example.c:21`, called from line 51. 5 allocs, 4 frees. The fifth, 1024-byte allocation is most likely the `stdio` buffer.

**Cause:** `person_free_partial` frees the struct but not `p->name`.
**Fix:** `free(p->name);` before `free(p);`.

## 3. aliasing_example

**Build note:** the provided Makefile fails here on a GCC that reports `-Werror=use-after-free`. Because `make` stops at this error, `make all` also does not reach `crash_example`. Built without changing any file:

```
make aliasing_example CFLAGS="-Wall -Wextra -pedantic -std=gnu89 -g"
```

| Line | Event | State |
|---|---|---|
| 24-26 | `a = NULL`, `b = NULL`, `n = 5` | stack variables in `main` |
| 30, 12 | `make_numbers(5)` allocates 20 bytes | `arr` points to the block |
| 16-17 | fill | `{0, 11, 22, 33, 44}` |
| 19, 30 | return `arr`, assign to `a` | `arr`, `i` end; block stays alive |
| 34 | `b = a` | `*a` and `*b` alias the same block |
| 38 | `free(a)` | block ended; `a` and `b` both dangle |
| 40 | print value of `b` | uses an indeterminate pointer value |
| 42 | read `b[2]` | use-after-free read |
| 44 | `b[3] = 1234` | use-after-free write |
| 45 | read `b[3]` | use-after-free read |

| Object | Storage | Lifetime |
|---|---|---|
| `a`, `b`, `n` | stack (`main`) | until `main` returns |
| `arr`, `i`, `n` | stack (`make_numbers`) | until it returns (line 19) |
| 5-int block | heap | line 12 to line 38 |

**Valgrind:** 3 errors: invalid read (line 42, 8 bytes inside the freed 20-byte block), invalid write (line 44, 12 bytes inside), invalid read (line 45, 12 bytes inside). No leaks.

- The observed output (`b[2]=22`, `b[3]=1234`) does not make the access valid; it is undefined behavior.
- `free(b)` would be a double free.

**Fix:** finish all uses through `a` and `b`, call `free` once, then set both to `NULL`.

## 4. crash_example

| Line | Event | State |
|---|---|---|
| 24-25 | `nums = NULL`, `n = 0` | stack variables in `main` |
| 30 | `allocate_numbers(0)` | new frame: `n`, `arr = NULL`, `i = 0` |
| 9-10 | `n <= 0`, return `NULL` | no `malloc`; frame ends |
| 30 | assign result | `nums = NULL` |
| 32 | `nums[0] = 42` | NULL dereference, `SIGSEGV` |
| 34-37 | not reached | |

| Object | Storage | Lifetime |
|---|---|---|
| `nums`, `n` | stack (`main`) | until the process is killed at line 32 |
| `n`, `arr`, `i` | stack (`allocate_numbers`) | until it returns at line 10 |
| heap array | none | never allocated |

**Valgrind:** invalid write of size 4 at address `0x0`, `crash_example.c:32`. 1024 bytes still reachable, most likely the `stdio` buffer. The program allocates no heap memory itself and has no pointer aliases to a heap object.

**Cause:** `main` does not check the return value of `allocate_numbers`.
**Fix:** `if (nums == NULL) return 1;` before line 32.

## Review corrections to AI explanations

### Example 1: lifetime of `local_int` (incorrect)

**AI explanation** (given before it had read `stack_example.c`, assuming `local_int` was declared in the recursive function): "At the deepest point, three separate `local_int` variables are alive at once."

**Why it is wrong:** `local_int` is declared in `dump_frame` (line 5), not in `walk_stack`. `dump_frame` returns (line 22 call completes) before `walk_stack` recurses (line 26).

**Correction:** at most one `local_int` is alive at any moment. The variables that accumulate with depth are `walk_stack`'s `depth`, `max_depth` and `marker`; with `max_depth = 3`, four of each are alive at the deepest point.

### Example 2: building with the Makefile (incorrect)

**AI explanation:** plain `make` builds all four programs.

**Why it is wrong:** on the GCC used here, `-Werror` turns the `-Wuse-after-free` warning in `aliasing_example.c` into an error, so `make` stops before `crash_example`.

**Correction:** build the other targets individually, and build `aliasing_example` by overriding `CFLAGS` without `-Werror` (section 3).
