# Crash Report: crash_example

## Description

`crash_example` receives `SIGSEGV` after printing:

```
crash_example: deterministic NULL dereference (segmentation fault)
  requesting n=0
```

Valgrind:

```
Invalid write of size 4
   at main (crash_example.c:32)
 Address 0x0 is not stack'd, malloc'd or (recently) free'd
Process terminating with default action of signal 11 (SIGSEGV)
```

## Invalid access

- **Statement:** `nums[0] = 42;` (line 32)
- **Access:** write of 4 bytes (one `int`) to address `0x0`
- **Memory involved:** the pointer variable `nums` is on the stack and is itself valid. The target, address `0x0`, is neither stack nor heap memory. No heap allocation is made by this program's code.

## Root cause

`main` uses the result of `allocate_numbers` without checking it for `NULL`, and calls it with a size for which it always returns `NULL`.

### Causal chain

1. Line 25: `n = 0`.
2. Line 30: `main` calls `allocate_numbers(0)`.
3. Line 6: `arr = NULL`.
4. Lines 9-10: `n <= 0` is true, so the function returns `NULL`. `malloc` (line 12) is never reached.
5. Line 30: `nums = NULL`. The frame of `allocate_numbers` has ended.
6. Line 32: `nums[0]` means `*(nums + 0)`, a dereference of a null pointer.
7. The address `0x0` is not mapped into the process, so the CPU faults and the OS delivers `SIGSEGV`.
8. Lines 34-37 never execute.

## Why the access is invalid

A null pointer points to no object. There is no `int` with a lifetime at that address, so it cannot be read or written.

**Category of undefined behavior:** null pointer dereference (write).

The outcome is deterministic for this input and platform because `n` is a constant and the `NULL` return does not depend on available memory. The C standard itself does not guarantee a segmentation fault for undefined behavior.

## Critique of AI suggestions

An AI assistant was asked for possible causes and fixes. Each was checked against the source.

### Proposed causes

| AI suggestion | Verdict | Reason |
|---|---|---|
| `nums` is `NULL` when written | Correct | lines 9-10, 30, 32 |
| `malloc` failed (out of memory) | Incorrect | `n <= 0` returns before line 12; `malloc` is not called |
| `nums` is uninitialized | Incorrect | it is set to `NULL` at line 24 and assigned at line 30; Valgrind reports no uninitialized value |
| Use-after-free | Incorrect | nothing was allocated or freed for `nums`; `free` (line 36) is never reached |
| Stack overflow (mentioned in the generic Valgrind text) | Incorrect | there is no recursion or large local object, and the faulting address is `0x0` |

### Proposed fixes

| AI suggestion | Verdict | Reason |
|---|---|---|
| Check `nums` for `NULL` before using it | Correct | removes the invalid access for every cause of a `NULL` return |
| Change `n` to a positive value | Incomplete | avoids this run, but a failed `malloc` would still crash |
| Remove the `n <= 0` check and call `malloc(0)` | Incorrect | `malloc(0)` may return `NULL` or a pointer to zero usable bytes; writing `nums[0]` is invalid either way |

### Imprecise explanation

An earlier AI explanation said the 1,024 bytes "still reachable" were "most likely `printf`'s buffer". This was a guess. `--show-leak-kinds=all` shows the allocation comes from `puts`, called at line 27, inside `stdio`. It is unrelated to the crash.

## Suggested fix (not applied)

```c
nums = allocate_numbers(n);
if (nums == NULL)
{
    fprintf(stderr, "allocation of %d ints failed\n", n);
    return 1;
}
nums[0] = 42;
```

With `n = 0` the program would then exit with status 1 and no invalid access.
