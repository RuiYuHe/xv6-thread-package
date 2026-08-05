#ifndef THREADS_H_
#define THREADS_H_
#include "user/setjmp.h"

// Sentinel for "no handler registered" for a given signal — distinct from
// any real function pointer (including one that happens to be NULL).
#define NULL_FUNC ((void (*)(int))-1)

struct thread {
    void (*fp)(void *arg);
    void *arg;
    void *stack;    // base of the allocated stack, kept only so it can be free()d
    void *stack_p;  // this thread's stack pointer before it has ever run
    jmp_buf env;    // saved context of the thread function, set by thread_yield()
    int buf_set;    // 1 if env holds a valid saved context, 0 if never yielded yet
    int ID;
    struct thread *previous;
    struct thread *next;

    // Part 2: signals
    void (*sig_handler[2])(int); // sig_handler[0] is for signo = 0, sig_handler[1] is for signo = 1
    int signo;            // -1: no pending signal, otherwise the pending signal number (0 or 1)
    int suspended;         // 0: runnable, 1: suspended (skipped by schedule())
    jmp_buf handler_env;   // saved context while executing inside a signal handler
    int handler_buf_set;   // 1 if handler_env holds a valid saved context
};

struct thread *thread_create(void (*f)(void *), void *arg);
void thread_add_runqueue(struct thread *t);
void thread_yield(void);
void dispatch(void);
void schedule(void);
void thread_exit(void);
void thread_start_threading(void);
struct thread *get_current_thread();

// Part 2
void thread_register_handler(int signo, void (*f)(int));
void thread_kill(struct thread *t, int signo);
void thread_resume(struct thread *t);
void thread_suspend(struct thread *t);
#endif // THREADS_H_
