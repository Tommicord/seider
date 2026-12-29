/* SPDX-License-Identifier: Apache-2.0 */

#if defined(_WIN32) || defined(__WIN32__)
#    define SIGNLMAN_WINDOWS 1
#else
#    define SIGNLMAN_WINDOWS 0
#endif

#if defined(__APPLE__) && defined(__MACH__)
#    define SIGNLMAN_APPLE 1
#else
#    define SIGNLMAN_APPLE 0
#endif

#if defined(__unix__) || defined(__unix) || defined(__linux__) || SIGNLMAN_APPLE
#    define SIGNLMAN_UNIX 1
#else
#    define SIGNLMAN_UNIX 0
#endif

#if SIGNLMAN_UNIX
#    if !defined(_POSIX_C_SOURCE)
#        define _POSIX_C_SOURCE 200809L
#    endif
#    if SIGNLMAN_APPLE
#        if !defined(_DARWIN_C_SOURCE)
#            define _DARWIN_C_SOURCE 1
#        endif
#    elif defined(__linux__) || defined(__ANDROID__)
#        if !defined(_GNU_SOURCE)
#            define _GNU_SOURCE 1
#        endif
#    endif
#endif

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <seider/signlman.h>
#include <seider/sprintf.h>
#include <seider/stkwalk.h>

#include "signlasync.h"

#if SIGNLMAN_UNIX
#    include <signal.h>
#    include <ucontext.h>
#endif

#define SIGNLMAN_DUMP_FRAMES 64u
#define SIGNLMAN_LINE_CAPACITY 512u
#define SIGNLMAN_STACK_OVERFLOW_FRAMES 16u
#define SIGNLMAN_STACK_OVERFLOW_LINE_CAPACITY 256u

#if SIGNLMAN_UNIX
#    define SIGNLMAN_MAX_SAVED 32u
/* Apple requires at least 32 KiB and recommends 128 KiB; the dump path also
 * needs room beyond the kernel signal frame. */
#    define SIGNLMAN_ALT_STACK_SIZE 0x20000u
#endif

#if SIGNLMAN_WINDOWS
#    if defined(__MINGW32__) || defined(__MINGW64__) || defined(_MSC_VER)
#        define SIGNLMAN_WIN_IMPORT __declspec(dllimport)
#    else
#        define SIGNLMAN_WIN_IMPORT
#    endif
#    if defined(_WIN64) || defined(_M_X64) || defined(__x86_64__) || defined(__aarch64__)
#        define SIGNLMAN_WINAPI
#        define SIGNLMAN_WIN_64 1
#    else
#        define SIGNLMAN_WINAPI __stdcall
#        define SIGNLMAN_WIN_64 0
#    endif
#endif

#define SIGNLMAN_ATOMIC_LOAD(pointer) __atomic_load_n((pointer), __ATOMIC_ACQUIRE)
#define SIGNLMAN_ATOMIC_STORE(pointer, value) __atomic_store_n((pointer), (value), __ATOMIC_RELEASE)

/* Shared reentrancy state: 0 while idle, 1 while a handler or dump owns the
 * crash-output path. */
static unsigned int signlman_entered;
static unsigned int signlman_installed;

static int signlman_try_enter(void) {
    unsigned int expected = 0u;
    return __atomic_compare_exchange_n(&signlman_entered, &expected, 1u, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
}

static void signlman_leave(void) { SIGNLMAN_ATOMIC_STORE(&signlman_entered, 0u); }

static void signlman_write_bytes(const char *data, size_t length) {
    if (data == NULL || length == 0u) {
        return;
    }
#if SIGNLMAN_UNIX || SIGNLMAN_WINDOWS
    /* Crash output has no recovery path when the operating system rejects the
     * write, so the failure is deliberately discarded. */
    (void) signlasync_write(SIGNLASYNC_STREAM_STDERR, (const unsigned char *) data, length);
#else
    (void) data;
    (void) length;
#endif
}

struct signlman_line {
    char  *data;
    size_t capacity;
    size_t length;
};

static void signlman_line_init(struct signlman_line *line, char *buffer, size_t capacity) {
    line->data = buffer;
    line->capacity = capacity;
    line->length = 0u;
}

static void signlman_line_append(struct signlman_line *line, const char *text, size_t length) {
    size_t space;
    size_t take;
    if (text == NULL || length == 0u || line->length >= line->capacity) {
        return;
    }
    space = line->capacity - line->length;
    take = length < space ? length : space;
    memcpy(line->data + line->length, text, take);
    line->length += take;
}

static void signlman_line_append_text(struct signlman_line *line, const char *text) {
    signlman_line_append(line, text, strlen(text));
}

static void signlman_line_append_format(struct signlman_line *line, const char *format, ...) {
    char    scratch[128];
    va_list args;
    int     written;

    va_start(args, format);
    written = vsnprintf(scratch, sizeof(scratch), format, args);
    va_end(args);
    if (written <= 0) {
        return;
    }
    signlman_line_append(line, scratch, (size_t) written < sizeof(scratch) ? (size_t) written : sizeof(scratch) - 1u);
}

static void signlman_line_finish(struct signlman_line *line) {
    if (line->capacity == 0u) {
        line->length = 0u;
        return;
    }
    if (line->length < line->capacity) {
        line->data[line->length] = '\n';
        line->length++;
    } else {
        line->data[line->capacity - 1u] = '\n';
    }
    signlman_write_bytes(line->data, line->length);
    line->length = 0u;
}

static void signlman_write_line(const char *format, ...) {
    char    buffer[SIGNLMAN_LINE_CAPACITY];
    va_list args;
    int     needed;
    size_t  content_length;

    va_start(args, format);
    needed = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    if (needed < 0) {
        return;
    }
    content_length = (size_t) needed;
    if (content_length >= sizeof(buffer)) {
        content_length = sizeof(buffer) - 1u;
    }
    buffer[content_length] = '\n';
    signlman_write_bytes(buffer, content_length + 1u);
}

static void signlman_write_frame(const struct stkwalk_frame *frame, size_t index, char *line_buffer, size_t capacity,
                                 int hash_prefix) {
    struct signlman_line line;
#if SIGNLMAN_UNIX || SIGNLMAN_WINDOWS
    const char *symbol = NULL;
    size_t      symbol_length = 0u;
    const char *module = NULL;
    size_t      module_length = 0u;
#endif

    signlman_line_init(&line, line_buffer, capacity);
    if (hash_prefix) {
        signlman_line_append_text(&line, "#");
    }
    signlman_line_append_format(&line, "   %3llu: ip=0x%016llx sp=0x%016llx", (unsigned long long) index,
                                (unsigned long long) frame->ip, (unsigned long long) frame->sp);
    if (frame->has_module_base) {
        if (frame->ip >= frame->module_base) {
            size_t offset = frame->ip - frame->module_base;
            signlman_line_append_format(&line, "+0x%llx", (unsigned long long) offset);
        }
#if SIGNLMAN_UNIX || SIGNLMAN_WINDOWS
        if (signlasync_resolve_symbol(frame->ip, &symbol, &symbol_length) == 0) {
            if (symbol != NULL && symbol_length > 0u) {
                signlman_line_append_text(&line, " <");
                signlman_line_append(&line, symbol, symbol_length);
                signlman_line_append_text(&line, ">");
            }
        }
#endif
    }
#if SIGNLMAN_UNIX || SIGNLMAN_WINDOWS
    if (signlasync_resolve_module(frame->ip, &module, &module_length) == 0 && module != NULL) {
        signlman_line_append_text(&line, " (");
        signlman_line_append(&line, module, module_length);
        signlman_line_append_text(&line, ")");
    }
#endif
    signlman_line_finish(&line);
}

static int signlman_dump_frames(void) {
    struct stkwalk_frame frames[SIGNLMAN_DUMP_FRAMES];
    char                 line_buffer[SIGNLMAN_LINE_CAPACITY];
    size_t               count;
    size_t               index;
    count = stkwalk_capture_frames(frames, SIGNLMAN_DUMP_FRAMES);
    if (count == 0u) {
        return 0;
    }
    for (index = 0u; index < count; index++) {
        signlman_write_frame(&frames[index], index, line_buffer, sizeof(line_buffer), 0);
    }
    return 1;
}

#if SIGNLMAN_UNIX

static int              signlman_saved_signals[SIGNLMAN_MAX_SAVED];
static struct sigaction signlman_saved_actions[SIGNLMAN_MAX_SAVED];
static size_t           signlman_saved_count;

_Alignas(16) static unsigned char signlman_default_alt_stack[SIGNLMAN_ALT_STACK_SIZE];

static void signlman_push_signal(int *signals, size_t capacity, size_t *count, int signal_number) {
    if (*count < capacity) {
        signals[*count] = signal_number;
        (*count)++;
    }
}

static size_t signlman_collect_signals(int *signals, size_t capacity) {
    size_t count = 0u;

    signlman_push_signal(signals, capacity, &count, SIGILL);
    signlman_push_signal(signals, capacity, &count, SIGTRAP);
    signlman_push_signal(signals, capacity, &count, SIGABRT);
    signlman_push_signal(signals, capacity, &count, SIGBUS);
    signlman_push_signal(signals, capacity, &count, SIGFPE);
    signlman_push_signal(signals, capacity, &count, SIGSEGV);
    signlman_push_signal(signals, capacity, &count, SIGSYS);
    signlman_push_signal(signals, capacity, &count, SIGXCPU);
    signlman_push_signal(signals, capacity, &count, SIGXFSZ);
    signlman_push_signal(signals, capacity, &count, SIGHUP);
    signlman_push_signal(signals, capacity, &count, SIGINT);
    signlman_push_signal(signals, capacity, &count, SIGQUIT);
    signlman_push_signal(signals, capacity, &count, SIGTERM);
    signlman_push_signal(signals, capacity, &count, SIGUSR1);
    signlman_push_signal(signals, capacity, &count, SIGUSR2);
    signlman_push_signal(signals, capacity, &count, SIGALRM);
    signlman_push_signal(signals, capacity, &count, SIGVTALRM);
    signlman_push_signal(signals, capacity, &count, SIGPROF);
#    if defined(__linux__) || defined(__ANDROID__)
    signlman_push_signal(signals, capacity, &count, SIGPWR);
    signlman_push_signal(signals, capacity, &count, SIGIO);
#    endif
    signlman_push_signal(signals, capacity, &count, SIGTSTP);
    signlman_push_signal(signals, capacity, &count, SIGTTIN);
    signlman_push_signal(signals, capacity, &count, SIGTTOU);
    return count;
}

static const char *signlman_signal_name(int signal_number) {
    switch (signal_number) {
        case SIGHUP:
            return "SIGHUP";
        case SIGINT:
            return "SIGINT";
        case SIGQUIT:
            return "SIGQUIT";
        case SIGILL:
            return "SIGILL";
        case SIGTRAP:
            return "SIGTRAP";
        case SIGABRT:
            return "SIGABRT";
        case SIGBUS:
            return "SIGBUS";
        case SIGFPE:
            return "SIGFPE";
        case SIGKILL:
            return "SIGKILL";
        case SIGUSR1:
            return "SIGUSR1";
        case SIGSEGV:
            return "SIGSEGV";
        case SIGUSR2:
            return "SIGUSR2";
        case SIGPIPE:
            return "SIGPIPE";
        case SIGALRM:
            return "SIGALRM";
        case SIGTERM:
            return "SIGTERM";
        case SIGCHLD:
            return "SIGCHLD";
        case SIGCONT:
            return "SIGCONT";
        case SIGSTOP:
            return "SIGSTOP";
        case SIGTSTP:
            return "SIGTSTP";
        case SIGTTIN:
            return "SIGTTIN";
        case SIGTTOU:
            return "SIGTTOU";
        case SIGURG:
            return "SIGURG";
        case SIGXCPU:
            return "SIGXCPU";
        case SIGXFSZ:
            return "SIGXFSZ";
        case SIGVTALRM:
            return "SIGVTALRM";
        case SIGPROF:
            return "SIGPROF";
        case SIGWINCH:
            return "SIGWINCH";
        case SIGSYS:
            return "SIGSYS";
#    if defined(__linux__) || defined(__ANDROID__)
        case SIGSTKFLT:
            return "SIGSTKFLT";
        case SIGPWR:
            return "SIGPWR";
        case SIGIO:
            return "SIGIO";
#    endif
        default:
            return "SIGUNKNOWN";
    }
}

static int signlman_is_fault_signal(int signal_number) {
    switch (signal_number) {
        case SIGILL:
        case SIGTRAP:
        case SIGABRT:
        case SIGBUS:
        case SIGFPE:
        case SIGSEGV:
        case SIGSYS:
        case SIGXCPU:
        case SIGXFSZ:
            return 1;
#    if defined(__linux__) || defined(__ANDROID__)
        case SIGSTKFLT:
            return 1;
#    endif
        default:
            return 0;
    }
}

static size_t signlman_fault_address(const siginfo_t *info) {
#    if defined(__linux__) || defined(__ANDROID__) || SIGNLMAN_APPLE || defined(__FreeBSD__)
    if (info == NULL) {
        return 0u;
    }
    return (size_t) (uintptr_t) info->si_addr;
#    else
    (void) info;
    return 0u;
#    endif
}

static size_t signlman_fault_ip(void *context) {
#    if !SIGNLMAN_APPLE && (defined(__linux__) || defined(__ANDROID__)) && defined(__x86_64__)
    const ucontext_t *ucontext = (const ucontext_t *) context;
    if (ucontext == NULL) {
        return 0u;
    }
    return (size_t) ucontext->uc_mcontext.gregs[REG_RIP];
#    elif !SIGNLMAN_APPLE && (defined(__linux__) || defined(__ANDROID__)) && defined(__aarch64__)
    const ucontext_t *ucontext = (const ucontext_t *) context;
    if (ucontext == NULL) {
        return 0u;
    }
    return (size_t) ucontext->uc_mcontext.pc;
#    elif SIGNLMAN_APPLE && defined(__x86_64__)
    const ucontext_t *ucontext = (const ucontext_t *) context;
    if (ucontext == NULL || ucontext->uc_mcontext == NULL) {
        return 0u;
    }
    return (size_t) ucontext->uc_mcontext->__ss.__rip;
#    elif SIGNLMAN_APPLE && defined(__aarch64__)
    const ucontext_t *ucontext = (const ucontext_t *) context;
    if (ucontext == NULL || ucontext->uc_mcontext == NULL) {
        return 0u;
    }
    return (size_t) ucontext->uc_mcontext->__ss.__pc;
#    else
    (void) context;
    return 0u;
#    endif
}

static void signlman_reset_and_raise(int signal_number) {
    struct sigaction action;
    sigset_t         set;

    memset(&action, 0, sizeof(action));
    (void) sigemptyset(&action.sa_mask);
    action.sa_handler = SIG_DFL;
    /* The default disposition and re-raise are the terminal action for a
     * fatal signal; failure to reset it cannot be recovered here. */
    (void) sigaction(signal_number, &action, NULL);
    (void) sigemptyset(&set);
    (void) sigaddset(&set, signal_number);
    (void) sigprocmask(SIG_UNBLOCK, &set, NULL);
    (void) raise(signal_number);
}

static void signlman_unix_handler(int signal_number, siginfo_t *info, void *context) {
    size_t address;
    size_t instruction_pointer;

    if (!signlman_try_enter()) {
        static const char message[] = "recursive signal during handling\n";
        signlman_write_bytes(message, sizeof(message) - 1u);
        signlman_reset_and_raise(signal_number);
        return;
    }

    address = signlman_is_fault_signal(signal_number) ? signlman_fault_address(info) : 0u;
    instruction_pointer = signlman_fault_ip(context);
    signlman_write_line("Caught signal %s (%d)", signlman_signal_name(signal_number), signal_number);
    if (address != 0u) {
        signlman_write_line("fault address: 0x%016llx", (unsigned long long) address);
    }
    if (instruction_pointer != 0u) {
        signlman_write_line("fault IP:      0x%016llx", (unsigned long long) instruction_pointer);
    }
    signlman_write_line("Backtrace: ");
    (void) signlman_dump_frames();

    signlman_reset_and_raise(signal_number);
    signlman_leave();
}

static int signlman_unix_install(void) {
    int              signals[SIGNLMAN_MAX_SAVED];
    size_t           count;
    size_t           index;
    stack_t          stack;
    struct sigaction action;

    stack.ss_sp = signlman_default_alt_stack;
    stack.ss_size = sizeof(signlman_default_alt_stack);
    stack.ss_flags = 0;
    if (sigaltstack(&stack, NULL) != 0) {
        return 0;
    }
    count = signlman_collect_signals(signals, SIGNLMAN_MAX_SAVED);
    if (count == 0u) {
        return 1;
    }

    memset(&action, 0, sizeof(action));
    action.sa_sigaction = signlman_unix_handler;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    if (sigemptyset(&action.sa_mask) != 0) {
        return 0;
    }
    for (index = 0u; index < count; index++) {
        if (sigaddset(&action.sa_mask, signals[index]) != 0) {
            return 0;
        }
    }

    signlman_saved_count = 0u;
    for (index = 0u; index < count; index++) {
        struct sigaction previous;
        memset(&previous, 0, sizeof(previous));
        if (sigaction(signals[index], &action, &previous) != 0) {
            size_t restore_index = signlman_saved_count;
            while (restore_index > 0u) {
                restore_index--;
                (void) sigaction(signlman_saved_signals[restore_index], &signlman_saved_actions[restore_index], NULL);
            }
            signlman_saved_count = 0u;
            return 0;
        }
        signlman_saved_signals[signlman_saved_count] = signals[index];
        signlman_saved_actions[signlman_saved_count] = previous;
        signlman_saved_count++;
    }
    return 1;
}

static int signlman_unix_uninstall(void) {
    size_t index = signlman_saved_count;
    int    failed = 0;

    while (index > 0u) {
        index--;
        if (sigaction(signlman_saved_signals[index], &signlman_saved_actions[index], NULL) != 0) {
            failed = 1;
        }
    }
    if (failed) {
        return 0;
    }
    signlman_saved_count = 0u;
    return 1;
}

#endif

#if SIGNLMAN_WINDOWS

#    define SIGNLMAN_EXCEPTION_CONTINUE_SEARCH 0L
#    define SIGNLMAN_EXCEPTION_DATATYPE_MISALIGNMENT 0x80000002ul
#    define SIGNLMAN_EXCEPTION_BREAKPOINT 0x80000003ul
#    define SIGNLMAN_EXCEPTION_SINGLE_STEP 0x80000004ul
#    define SIGNLMAN_EXCEPTION_ACCESS_VIOLATION 0xC0000005ul
#    define SIGNLMAN_EXCEPTION_IN_PAGE_ERROR 0xC0000006ul
#    define SIGNLMAN_EXCEPTION_ARRAY_BOUNDS_EXCEEDED 0xC000008Cul
#    define SIGNLMAN_EXCEPTION_FLT_DENORMAL_OPERAND 0xC000008Dul
#    define SIGNLMAN_EXCEPTION_FLT_DIVIDE_BY_ZERO 0xC000008Eul
#    define SIGNLMAN_EXCEPTION_FLT_OVERFLOW 0xC000008Ful
#    define SIGNLMAN_EXCEPTION_FLT_UNDERFLOW 0xC0000090ul
#    define SIGNLMAN_EXCEPTION_FLT_INVALID_OPERATION 0xC0000091ul
#    define SIGNLMAN_EXCEPTION_FLT_STACK_CHECK 0xC0000092ul
#    define SIGNLMAN_EXCEPTION_FLT_INEXACT_RESULT 0xC0000093ul
#    define SIGNLMAN_EXCEPTION_INT_DIVIDE_BY_ZERO 0xC0000094ul
#    define SIGNLMAN_EXCEPTION_INT_OVERFLOW 0xC0000095ul
#    define SIGNLMAN_EXCEPTION_PRIV_INSTRUCTION 0xC0000096ul
#    define SIGNLMAN_EXCEPTION_ILLEGAL_INSTRUCTION 0xC000001Dul
#    define SIGNLMAN_EXCEPTION_STACK_OVERFLOW 0xC00000FDul

struct signlman_exception_record;
struct signlman_exception_pointers;

typedef long(SIGNLMAN_WINAPI *signlman_exception_callback)(struct signlman_exception_pointers *);
typedef int(SIGNLMAN_WINAPI *signlman_console_control_callback)(unsigned long);

struct signlman_exception_record {
    unsigned long                     exception_code;
    unsigned long                     exception_flags;
    struct signlman_exception_record *exception_record;
    void                             *exception_address;
    unsigned long                     number_parameters;
#    if SIGNLMAN_WIN_64
    unsigned long alignment_reserved;
#    endif
    size_t exception_information[15];
};

struct signlman_exception_pointers {
    struct signlman_exception_record *exception_record;
    void                             *context_record;
};

SIGNLMAN_WIN_IMPORT void *SIGNLMAN_WINAPI         AddVectoredExceptionHandler(unsigned long               first,
                                                                              signlman_exception_callback handler);
SIGNLMAN_WIN_IMPORT unsigned long SIGNLMAN_WINAPI RemoveVectoredExceptionHandler(void *handle);
SIGNLMAN_WIN_IMPORT signlman_exception_callback SIGNLMAN_WINAPI
SetUnhandledExceptionFilter(signlman_exception_callback filter);
SIGNLMAN_WIN_IMPORT int SIGNLMAN_WINAPI   SetConsoleCtrlHandler(signlman_console_control_callback handler, int add);
SIGNLMAN_WIN_IMPORT int SIGNLMAN_WINAPI   IsDebuggerPresent(void);
SIGNLMAN_WIN_IMPORT int SIGNLMAN_WINAPI   TerminateProcess(void *process, unsigned int exit_code);
SIGNLMAN_WIN_IMPORT void *SIGNLMAN_WINAPI GetCurrentProcess(void);

static void                       *vectored_handle;
static signlman_exception_callback previous_filter;

/* Stack-overflow output uses static scratch storage so the handler does not
 * consume the already exhausted stack. Only the handler holding the
 * reentrancy guard touches these buffers. */
static struct stkwalk_frame stack_overflow_frames[SIGNLMAN_STACK_OVERFLOW_FRAMES];
static char                 stack_overflow_line[SIGNLMAN_STACK_OVERFLOW_LINE_CAPACITY];

static int signlman_windows_is_fault_code(unsigned long code) {
    switch (code) {
        case SIGNLMAN_EXCEPTION_DATATYPE_MISALIGNMENT:
        case SIGNLMAN_EXCEPTION_BREAKPOINT:
        case SIGNLMAN_EXCEPTION_SINGLE_STEP:
        case SIGNLMAN_EXCEPTION_ACCESS_VIOLATION:
        case SIGNLMAN_EXCEPTION_IN_PAGE_ERROR:
        case SIGNLMAN_EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        case SIGNLMAN_EXCEPTION_FLT_DENORMAL_OPERAND:
        case SIGNLMAN_EXCEPTION_FLT_DIVIDE_BY_ZERO:
        case SIGNLMAN_EXCEPTION_FLT_OVERFLOW:
        case SIGNLMAN_EXCEPTION_FLT_UNDERFLOW:
        case SIGNLMAN_EXCEPTION_FLT_INVALID_OPERATION:
        case SIGNLMAN_EXCEPTION_FLT_STACK_CHECK:
        case SIGNLMAN_EXCEPTION_FLT_INEXACT_RESULT:
        case SIGNLMAN_EXCEPTION_INT_DIVIDE_BY_ZERO:
        case SIGNLMAN_EXCEPTION_INT_OVERFLOW:
        case SIGNLMAN_EXCEPTION_PRIV_INSTRUCTION:
        case SIGNLMAN_EXCEPTION_ILLEGAL_INSTRUCTION:
        case SIGNLMAN_EXCEPTION_STACK_OVERFLOW:
            return 1;
        default:
            return 0;
    }
}

static const char *signlman_windows_exception_name(unsigned long code) {
    switch (code) {
        case SIGNLMAN_EXCEPTION_ACCESS_VIOLATION:
        case SIGNLMAN_EXCEPTION_IN_PAGE_ERROR:
            return "SIGSEGV";
        case SIGNLMAN_EXCEPTION_ILLEGAL_INSTRUCTION:
        case SIGNLMAN_EXCEPTION_PRIV_INSTRUCTION:
            return "SIGILL";
        case SIGNLMAN_EXCEPTION_INT_DIVIDE_BY_ZERO:
        case SIGNLMAN_EXCEPTION_FLT_DIVIDE_BY_ZERO:
        case SIGNLMAN_EXCEPTION_FLT_OVERFLOW:
        case SIGNLMAN_EXCEPTION_FLT_UNDERFLOW:
        case SIGNLMAN_EXCEPTION_FLT_INVALID_OPERATION:
        case SIGNLMAN_EXCEPTION_FLT_DENORMAL_OPERAND:
        case SIGNLMAN_EXCEPTION_FLT_STACK_CHECK:
        case SIGNLMAN_EXCEPTION_FLT_INEXACT_RESULT:
        case SIGNLMAN_EXCEPTION_INT_OVERFLOW:
            return "SIGFPE";
        case SIGNLMAN_EXCEPTION_BREAKPOINT:
        case SIGNLMAN_EXCEPTION_SINGLE_STEP:
            return "SIGTRAP";
        case SIGNLMAN_EXCEPTION_STACK_OVERFLOW:
            return "SIGSEGV";
        case SIGNLMAN_EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        case SIGNLMAN_EXCEPTION_DATATYPE_MISALIGNMENT:
            return "SIGBUS";
        default:
            return "SIGUNKNOWN";
    }
}

static size_t signlman_windows_fault_address(unsigned long code, const struct signlman_exception_record *record) {
    if (record == NULL) {
        return 0u;
    }
    if (code != SIGNLMAN_EXCEPTION_ACCESS_VIOLATION && code != SIGNLMAN_EXCEPTION_IN_PAGE_ERROR) {
        return 0u;
    }
    if (record->number_parameters < 2ul) {
        return 0u;
    }
    return record->exception_information[1];
}

static void signlman_windows_dump_stack_overflow(size_t fault_ip) {
    static const char message[] = "seider: stack overflow\n";
    size_t            count;
    size_t            index;

    signlman_write_bytes(message, sizeof(message) - 1u);
    if (fault_ip != 0u) {
        signlman_write_line("fault IP:      0x%016llx", (unsigned long long) fault_ip);
    }
    count = stkwalk_capture_frames(stack_overflow_frames, SIGNLMAN_STACK_OVERFLOW_FRAMES);
    for (index = 0u; index < count; index++) {
        signlman_write_frame(&stack_overflow_frames[index], index, stack_overflow_line, sizeof(stack_overflow_line), 1);
    }
}

static void signlman_windows_report_fault(unsigned long code, size_t fault_address, size_t fault_ip) {
    signlman_write_line("Caught signal %s (%lu)", signlman_windows_exception_name(code), code);
    if (fault_address != 0u) {
        signlman_write_line("fault address: 0x%016llx", (unsigned long long) fault_address);
    }
    if (fault_ip != 0u) {
        signlman_write_line("fault IP:      0x%016llx", (unsigned long long) fault_ip);
    }
    signlman_write_line("Backtrace: ");
    (void) signlman_dump_frames();
}

static long signlman_windows_handle_exception(struct signlman_exception_pointers *pointers, int respect_debugger) {
    const struct signlman_exception_record *record;
    unsigned long                           code;
    size_t                                  fault_ip;
    size_t                                  fault_address;

    if (pointers == NULL || pointers->exception_record == NULL) {
        return SIGNLMAN_EXCEPTION_CONTINUE_SEARCH;
    }
    record = pointers->exception_record;
    code = record->exception_code;
    if (!signlman_windows_is_fault_code(code)) {
        return SIGNLMAN_EXCEPTION_CONTINUE_SEARCH;
    }
    if (respect_debugger && (code == SIGNLMAN_EXCEPTION_BREAKPOINT || code == SIGNLMAN_EXCEPTION_SINGLE_STEP) &&
        IsDebuggerPresent() != 0) {
        return SIGNLMAN_EXCEPTION_CONTINUE_SEARCH;
    }
    if (!signlman_try_enter()) {
        static const char message[] = "seider: recursive exception during handling\n";
        signlman_write_bytes(message, sizeof(message) - 1u);
        (void) TerminateProcess(GetCurrentProcess(), (unsigned int) code);
        return SIGNLMAN_EXCEPTION_CONTINUE_SEARCH;
    }

    fault_ip = (size_t) (uintptr_t) record->exception_address;
    if (code == SIGNLMAN_EXCEPTION_STACK_OVERFLOW) {
        signlman_windows_dump_stack_overflow(fault_ip);
    } else {
        fault_address = signlman_windows_fault_address(code, record);
        signlman_windows_report_fault(code, fault_address, fault_ip);
    }

    (void) TerminateProcess(GetCurrentProcess(), (unsigned int) code);
    signlman_leave();
    return SIGNLMAN_EXCEPTION_CONTINUE_SEARCH;
}

static long SIGNLMAN_WINAPI signlman_vectored_handler(struct signlman_exception_pointers *pointers) {
    return signlman_windows_handle_exception(pointers, 1);
}

static long SIGNLMAN_WINAPI signlman_unhandled_filter(struct signlman_exception_pointers *pointers) {
    return signlman_windows_handle_exception(pointers, 0);
}

static int SIGNLMAN_WINAPI signlman_console_handler(unsigned long control_type) {
    const char  *name;
    unsigned int exit_code;

    switch (control_type) {
        case 0ul:
            name = "CTRL_C_EVENT";
            exit_code = 128u + 2u;
            break;
        case 1ul:
            name = "CTRL_BREAK_EVENT";
            exit_code = 128u + 3u;
            break;
        case 2ul:
            name = "CTRL_CLOSE_EVENT";
            exit_code = 128u + 1u;
            break;
        case 5ul:
            name = "CTRL_LOGOFF_EVENT";
            exit_code = 128u + 1u;
            break;
        case 6ul:
            name = "CTRL_SHUTDOWN_EVENT";
            exit_code = 128u + 1u;
            break;
        default:
            return 0;
    }

    if (!signlman_try_enter()) {
        static const char message[] = "Recursive signal during handling\n";
        signlman_write_bytes(message, sizeof(message) - 1u);
        (void) TerminateProcess(GetCurrentProcess(), exit_code);
        return 1;
    }
    signlman_write_line("%s", name);
    (void) signlman_dump_frames();
    (void) TerminateProcess(GetCurrentProcess(), exit_code);
    signlman_leave();
    return 1;
}

static int signlman_windows_install(void) {
    void                       *vectored;
    signlman_exception_callback previous;

    vectored = AddVectoredExceptionHandler(1ul, signlman_vectored_handler);
    if (vectored == NULL) {
        return 0;
    }
    vectored_handle = vectored;
    previous = SetUnhandledExceptionFilter(signlman_unhandled_filter);
    previous_filter = previous;
    if (SetConsoleCtrlHandler(signlman_console_handler, 1) == 0) {
        (void) SetUnhandledExceptionFilter(previous);
        previous_filter = NULL;
        (void) RemoveVectoredExceptionHandler(vectored);
        vectored_handle = NULL;
        return 0;
    }
    return 1;
}

static int signlman_windows_uninstall(void) {
    if (vectored_handle != NULL) {
        (void) RemoveVectoredExceptionHandler(vectored_handle);
        vectored_handle = NULL;
    }
    (void) SetUnhandledExceptionFilter(previous_filter);
    previous_filter = NULL;
    (void) SetConsoleCtrlHandler(signlman_console_handler, 0);
    return 1;
}

#endif

void signlman_install_handler(void) {
    if (SIGNLMAN_ATOMIC_LOAD(&signlman_installed) != 0u) {
        return;
    }
#if SIGNLMAN_UNIX || SIGNLMAN_WINDOWS
    signlasync_module_init();
#endif
#if SIGNLMAN_UNIX
    if (signlman_unix_install() != 0) {
        SIGNLMAN_ATOMIC_STORE(&signlman_installed, 1u);
    }
#elif SIGNLMAN_WINDOWS
    if (signlman_windows_install() != 0) {
        SIGNLMAN_ATOMIC_STORE(&signlman_installed, 1u);
    }
#endif
}

void signlman_install(void) { signlman_install_handler(); }

void signlman_uninstall(void) {
    if (SIGNLMAN_ATOMIC_LOAD(&signlman_installed) == 0u) {
        return;
    }
#if SIGNLMAN_UNIX
    if (signlman_unix_uninstall() != 0) {
        SIGNLMAN_ATOMIC_STORE(&signlman_installed, 0u);
    }
#elif SIGNLMAN_WINDOWS
    if (signlman_windows_uninstall() != 0) {
        SIGNLMAN_ATOMIC_STORE(&signlman_installed, 0u);
    }
#endif
}

void signlman_backtrace(void) {
    if (!signlman_try_enter()) {
        return;
    }
#if SIGNLMAN_UNIX || SIGNLMAN_WINDOWS
    signlasync_module_init();
#endif
    if (!signlman_dump_frames()) {
        static const char message[] = "<backtrace not available>\n";
        signlman_write_bytes(message, sizeof(message) - 1u);
    }
    signlman_leave();
}
