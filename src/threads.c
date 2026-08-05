#include "kernel/types.h"
#include "user/setjmp.h"
#include "user/threads.h"
#include "user/user.h"
#define NULL 0

static struct thread *current_thread = NULL;
static int id = 1;

// env_st: saved once by thread_start_threading() so the final thread_exit()
// can longjmp back into the caller (main) once every thread has exited.
// env_tmp: scratch buffer used only to splice a thread's own stack pointer
// into a fresh call frame the first time that thread (or its handler) runs.
static jmp_buf env_st;
static jmp_buf env_tmp;

struct thread *get_current_thread()
{
    return current_thread;
}

struct thread *thread_create(void (*f)(void *), void *arg)
{
    struct thread *t = (struct thread *)malloc(sizeof(struct thread));
    unsigned long new_stack_p;
    unsigned long new_stack;
    new_stack = (unsigned long)malloc(sizeof(unsigned long) * 0x100);
    // Reserve two words at the top and keep sp 8-byte aligned, per the
    // RISC-V calling convention.
    new_stack_p = new_stack + 0x100 * 8 - 0x2 * 8;
    t->fp = f;
    t->arg = arg;
    t->ID = id;
    t->buf_set = 0;
    t->stack = (void *)new_stack;
    t->stack_p = (void *)new_stack_p;
    id++;

    // Part 2: a child inherits its parent's signal handlers at creation
    // time; after that the two threads' handler tables are independent.
    t->suspended = 0;
    if (current_thread == NULL) {
        t->sig_handler[0] = NULL_FUNC;
        t->sig_handler[1] = NULL_FUNC;
    }
    else {
        t->sig_handler[0] = current_thread->sig_handler[0];
        t->sig_handler[1] = current_thread->sig_handler[1];
    }
    t->signo = -1;
    t->handler_buf_set = 0;
    return t;
}

void thread_add_runqueue(struct thread *t)
{
    if (current_thread == NULL)
    {
        current_thread = t;
        current_thread->next = current_thread;
        current_thread->previous = current_thread;
    }
    else
    {
        struct thread *tail = current_thread->previous;
        tail->next = t;
        t->previous = tail;
        t->next = current_thread;
        current_thread->previous = t;
    }
}

void thread_yield(void)
{
    // A thread can be interrupted either while running its own function or
    // while running a signal handler. Each needs its own jmp_buf, otherwise
    // resuming the handler would clobber the saved state of the interrupted
    // thread function (and vice versa).
    if (current_thread->signo != -1) {
        if (setjmp(current_thread->handler_env) == 0) {
            current_thread->handler_buf_set = 1;
            schedule();
            dispatch();
        }
    }
    else {
        if (setjmp(current_thread->env) == 0) {
            current_thread->buf_set = 1;
            schedule();
            dispatch();
        }
    }
}

void dispatch(void)
{
    // Defensive: schedule() already skips suspended threads before every
    // call site of dispatch(), but guard here too in case current_thread
    // is suspended when dispatch() is entered directly.
    if (current_thread->suspended) {
        schedule();
    }

    if (current_thread->signo != -1) {
        if (current_thread->sig_handler[current_thread->signo] != NULL_FUNC) {
            if (current_thread->handler_buf_set == 0) {
                // First run of this handler: splice its stack pointer to
                // wherever the thread function currently is (its saved env
                // if it has run before, otherwise its fresh stack_p), then
                // jump there so the handler executes on top of that stack.
                if (setjmp(env_tmp) == 0) {
                    env_tmp->sp = current_thread->buf_set ? current_thread->env->sp : (unsigned long)current_thread->stack_p;
                    longjmp(env_tmp, 1);
                }
                else {
                    current_thread->sig_handler[current_thread->signo](current_thread->signo);
                    // Handler returned: clear the signal and fall through to
                    // resume the interrupted thread function where it left off.
                    current_thread->signo = -1;
                    current_thread->handler_buf_set = 0;
                    dispatch();
                }
            }
            else {
                longjmp(current_thread->handler_env, 1);
            }
        }
        else {
            // No handler registered for this signal: the thread is killed.
            thread_exit();
        }
    }
    else {
        if (current_thread->buf_set == 0) {
            // Same stack-splicing trick as above, to bootstrap the thread's
            // own function on its own stack the first time it runs.
            if (setjmp(env_tmp) == 0) {
                env_tmp->sp = (unsigned long)current_thread->stack_p;
                longjmp(env_tmp, 1);
            }
            else {
                current_thread->fp(current_thread->arg);
                thread_exit();
            }
        }
        else {
            longjmp(current_thread->env, 1);
        }
    }
}

// Round-robin: advance to the next thread in the circular runqueue,
// skipping any that are currently suspended.
void schedule(void) {
    current_thread = current_thread->next;
    while (current_thread->suspended) {
        current_thread = current_thread->next;
    }
}

void thread_exit(void) {
    if (current_thread->next != current_thread) {
        free(current_thread->stack);
        struct thread *dead = current_thread;
        current_thread->previous->next = current_thread->next;
        current_thread->next->previous = current_thread->previous;
        free(dead);
        schedule();
        dispatch();
    }
    else {
        // Last thread standing: free it and jump back into
        // thread_start_threading()'s caller instead of dispatching.
        free(current_thread->stack);
        free(current_thread);
        longjmp(env_st, 1);
    }
}

void thread_start_threading(void) {
    if (setjmp(env_st) == 0) {
        if (current_thread == NULL) {
            return;
        }
        dispatch();
    }
}

// ---- Part 2: suspend/resume and signals ----

void thread_register_handler(int signo, void (*handler)(int))
{
    current_thread->sig_handler[signo] = handler;
}

void thread_kill(struct thread *t, int signo)
{
    // Only record the signal here; it's delivered the next time t is
    // dispatched, unless t is the caller itself, in which case that's now.
    t->signo = signo;
    if (t == current_thread) {
        dispatch();
    }
}

void thread_suspend(struct thread *t)
{
    t->suspended = 1;
    if (t == current_thread) {
        thread_yield();
    }
}

void thread_resume(struct thread *t)
{
    t->suspended = 0;
}
