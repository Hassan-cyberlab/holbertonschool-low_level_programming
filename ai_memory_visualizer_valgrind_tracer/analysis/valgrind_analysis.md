# Valgrind Analysis

Tool: Valgrind 3.26.0 (Memcheck)

```
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./<program>
```

`aliasing_example` does not compile with the Makefile here (`-Werror=use-after-free`), so it was built with:

```
make aliasing_example CFLAGS="-Wall -Wextra -pedantic -std=gnu89 -g"
```

## Summary

| Program | Errors | Classification |
|---|---|---|
| `stack_example` | 0 | no leaks, no invalid accesses |
| `heap_example` | 1 | leak (definitely lost) |
| `aliasing_example` | 3 | use-after-free: 2 invalid reads, 1 invalid write |
| `crash_example` | 1 | invalid write through NULL, `SIGSEGV` |

No run reported use of uninitialized memory.

## heap_example

### Warning 1: leak due to lost ownership

```
6 bytes in 1 blocks are definitely lost
   at malloc
   by person_new (heap_example.c:21)
   by main (heap_example.c:51)
```

- **Object:** the heap copy of `"Alice"` (5 characters + `'\0'`).
- **Owner:** `alice->name`, the only pointer to the block.
- **Misuse:** `person_free_partial(alice)` (line 69) frees the `Person` struct at line 41 without freeing `p->name`. The only pointer to the string was stored inside the freed struct, so the block can no longer be freed.
- **Lifetime:** allocated at line 21, never ended by the program.
- **Fix:** `free(p->name);` before `free(p);`.
- **Not affected:** bob's two blocks are freed at lines 66 and 67, in the correct order.

## aliasing_example

Common to all three warnings:

- **Object:** 20-byte heap block (5 ints), allocated in `make_numbers` (line 12) from the call at line 30.
- **Ownership:** returned to `main` through `a`; `b = a` (line 34) creates an alias, not a second block.
- **Lifetime violation:** `free(a)` at line 38 ends the block. `b` still holds its address and is dereferenced afterwards.

| # | Valgrind message | Line | Access | Offset in freed block |
|---|---|---|---|---|
| 1 | Invalid read of size 4 | 42 | read `b[2]` | 8 bytes |
| 2 | Invalid write of size 4 | 44 | `b[3] = 1234` | 12 bytes |
| 3 | Invalid read of size 4 | 45 | read `b[3]` for `printf` | 12 bytes |

- All three are **use-after-free**, which is undefined behavior. Seeing the expected values printed does not make the accesses valid.
- Heap summary: 2 allocs, 2 frees, so there is no leak and no double free. The second allocation is the `stdio` buffer.
- **Fix:** complete lines 42-45 before `free(a)`, then set `a = NULL; b = NULL;`.

## crash_example

### Warning 1: invalid write (NULL dereference)

```
Invalid write of size 4
   at main (crash_example.c:32)
 Address 0x0 is not stack'd, malloc'd or (recently) free'd
Process terminating with default action of signal 11 (SIGSEGV)
```

- **Object:** none. `nums` is `NULL`.
- **Cause chain:** `n = 0` (line 25) -> `allocate_numbers(0)` returns `NULL` (lines 9-10) -> `main` does not check it -> `nums[0] = 42` writes to address `0x0` (line 32).
- **Not a use-after-free:** nothing was allocated or freed for `nums`.

### Still reachable: `stdio` buffer

```
4,096 bytes in 1 blocks are still reachable
   by _IO_file_doallocate
   by puts
   by main (crash_example.c:27)
```

- Allocated by the C library on the first output. The process was killed before normal exit cleanup could release it.
- It is not a leak in the program's code. Its size depends on where output goes (1,024 bytes was seen when running in a terminal).

## stack_example

0 errors. 1 alloc, 1 free: the `stdio` buffer. This matches the memory map: the program's own objects are all on the stack.

## AI explanations that were wrong or incomplete

### Instance 1: missing invalid access (incomplete)

**AI explanation:** listed the use-after-free accesses in `aliasing_example` as the read of `b[2]` (line 42) and the write to `b[3]` (line 44).

**Why it is incomplete:** line 45 passes `b[3]` to `printf`, which reads the freed block again. Valgrind reports 3 errors, not 2.

**Verification:** `aliasing_example.c:45` and the third Valgrind record (invalid read, 12 bytes inside a freed block of size 20).

### Instance 2: origin of the extra allocation (imprecise)

**AI explanation:** the 1,024 bytes "still reachable" in `crash_example` is "most likely `printf`'s buffer".

**Why it is imprecise:** it was a guess. With `--show-leak-kinds=all`, the allocation stack shows `puts` called from line 27: the compiler emitted `puts` for that constant-string `printf`, and `stdio` allocated the output buffer there.
