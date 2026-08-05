# Design Notes

Implementation details for `src/threads.c` / `src/threads.h`. Start with the top-level [README](../README.md) if you haven't — this covers the internals it points to.

![Cooperative context switch](mechanism.svg)

This is the whole engine in one picture: `thread_yield()` saves the caller's context, `schedule()` picks the next thread, and `dispatch()` either resumes it or bootstraps it. The `longjmp()` back into *this* thread's `env` can happen many turns later — it's still the same `thread_yield()` call returning to its original caller, just delayed. The sections below walk through the pieces this diagram compresses.

## Bootstrapping a thread onto its own stack

A freshly created thread hasn't executed yet, so there's no saved `jmp_buf` to `longjmp` back into. `dispatch()` handles this with a double `setjmp`/`longjmp`: it captures the current call frame into a scratch buffer, overwrites just the saved stack pointer field with the thread's own allocated stack, and jumps to that buffer. Execution resumes on the new stack, and the thread's function is called from there — bootstrapping without ever hand-writing an activation record.

## The runqueue

Threads are held in a circular doubly-linked list, with a static `current_thread` pointer always pointing at whichever thread is running. `schedule()` just advances `current_thread` to the next node, skipping over any that are marked suspended. `thread_add_runqueue` inserts new threads immediately before `current_thread`, i.e. at the tail — so a newly created thread runs last in the current round.

## Deferred signal delivery

![Deferred signal delivery timeline](signal-timeline.svg)

*(Illustrative trace, not the exact output of any test case.)*

Signals are the least trivial part of this design. `thread_kill(t, signo)` does *not* immediately switch to or run anything in `t` — it only records the pending signal (`t->signo = signo`). Delivery happens lazily, the next time `t` reaches `dispatch()`:

- If `t` has a handler registered for that signal, the handler runs on top of `t`'s existing stack (using the same stack-splicing trick as initial bootstrap), and when the handler returns, `t`'s original thread function resumes exactly where it was interrupted.
- If no handler is registered, `t` is killed outright (`thread_exit()` is called on its behalf).

Separate execution contexts are maintained for normal execution and signal handlers (`env` vs. `handler_env`). This prevents a `yield` inside a handler from overwriting the interrupted thread's saved state, so execution can resume correctly after the handler returns.
