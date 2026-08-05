# xv6 User-Level Thread Package

This project implements a cooperative user-level threading library for xv6-riscv. It supports thread creation, scheduling, suspend/resume, and signal delivery, entirely in user space via `setjmp`/`longjmp` — no kernel-level thread support involved.

![Thread state transitions](docs/thread-states.svg)

## Background

Built for the Operating Systems course (CSIE3310) at National Taiwan University, on top of the xv6-riscv teaching kernel. The two files in `src/` (`threads.c`, `threads.h`) are the only code here — the kernel, build system, and course test harness belong to the course and aren't included.

Verified against the course's public test suite: 60/60.

## Features

- Thread creation, scheduling, and teardown on a circular runqueue
- Cooperative context switching via `setjmp`/`longjmp`
- Suspend and resume without losing thread state
- Per-thread signal handlers, inherited from parent, with deferred delivery

## Usage

```c
void worker(void *arg) {
    /* ... */
    thread_yield();
}

struct thread *t = thread_create(worker, arg);
thread_add_runqueue(t);
thread_start_threading();  /* returns once every thread has exited */
```

## Assumptions

- Single-core, cooperative scheduling only (see Engineering trade-off below)
- Targets xv6-riscv specifically: built against `kernel/types.h`, `user/user.h`, and xv6's `setjmp.h`
- Depends on xv6's `jmp_buf` exposing a writable `sp` field — not portable to a standard/opaque `jmp_buf`
- Exactly two signal numbers are supported (0 and 1), matching the fixed-size `sig_handler[2]` table

## Engineering trade-off

The scheduler is purely cooperative — a thread that never yields is never preempted, since nothing drives the scheduler but explicit `thread_yield()` calls. Reasonable for a user-level package with no kernel support, but it means one misbehaving thread can starve the rest of the runqueue.

See [docs/DESIGN.md](docs/DESIGN.md) for how the stack-bootstrapping, runqueue, and signal delivery mechanisms actually work.

## Layout

```
src/
  threads.c   thread lifecycle, scheduler, signal delivery
  threads.h   struct thread and public API
docs/
  DESIGN.md             implementation notes
  thread-states.svg     state diagram
  mechanism.svg         cooperative context switch, one round trip
  signal-timeline.svg   deferred signal delivery trace
```

## License

MIT — applies to `src/threads.c` and `src/threads.h`, which are original work.
