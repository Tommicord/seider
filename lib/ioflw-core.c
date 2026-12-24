/* SPDX-License-Identifier: Apache-2.0 */

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

#include <seider/ioflw.h>

#include "ioflw-internal.h"

#if IOFLW_OS_WINDOWS
#    if defined(__MINGW32__) || defined(__MINGW64__) || defined(_MSC_VER)
#        define IOFLW_WIN_IMPORT __declspec(dllimport)
#    else
#        define IOFLW_WIN_IMPORT
#    endif
#    if defined(_WIN64) || defined(_M_X64) || defined(__x86_64__)
#        define IOFLW_WINAPI
#    else
#        define IOFLW_WINAPI __stdcall
#    endif

struct ioflw_win_large_integer {
    long long quad_part;
};

struct ioflw_win_startup_info {
    unsigned long   cb;
    unsigned short *reserved;
    unsigned short *desktop;
    unsigned short *title;
    unsigned long   x;
    unsigned long   y;
    unsigned long   x_size;
    unsigned long   y_size;
    unsigned long   x_count_chars;
    unsigned long   y_count_chars;
    unsigned long   fill_attribute;
    unsigned long   flags;
    unsigned short  show_window;
    unsigned short  reserved2_size;
    unsigned char  *reserved2;
    void           *standard_input;
    void           *standard_output;
    void           *standard_error;
};

struct ioflw_win_process_info {
    void         *process;
    void         *thread;
    unsigned long process_id;
    unsigned long thread_id;
};

struct ioflw_win_file_info {
    unsigned long attributes;
    unsigned long creation_time_low;
    unsigned long creation_time_high;
    unsigned long last_access_time_low;
    unsigned long last_access_time_high;
    unsigned long last_write_time_low;
    unsigned long last_write_time_high;
    unsigned long volume_serial_number;
    unsigned long file_size_high;
    unsigned long file_size_low;
    unsigned long number_of_links;
    unsigned long file_index_high;
    unsigned long file_index_low;
};

IOFLW_WIN_IMPORT unsigned long IOFLW_WINAPI GetLastError(void);
IOFLW_WIN_IMPORT void *IOFLW_WINAPI CreateFileW(const unsigned short *name, unsigned long access, unsigned long share,
                                                void *security, unsigned long disposition, unsigned long flags,
                                                void *template_file);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   CloseHandle(void *handle);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   GetFileInformationByHandle(void *handle, struct ioflw_win_file_info *info);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   ReadFile(void *handle, void *buffer, unsigned long length, unsigned long *read_out,
                                             void *overlapped);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   WriteFile(void *handle, const void *buffer, unsigned long length,
                                              unsigned long *written_out, void *overlapped);
IOFLW_WIN_IMPORT int IOFLW_WINAPI SetFilePointerEx(void *handle, struct ioflw_win_large_integer distance,
                                                   struct ioflw_win_large_integer *new_position, unsigned long method);
IOFLW_WIN_IMPORT int IOFLW_WINAPI GetFileSizeEx(void *handle, struct ioflw_win_large_integer *size);
IOFLW_WIN_IMPORT int IOFLW_WINAPI SetEndOfFile(void *handle);
IOFLW_WIN_IMPORT int IOFLW_WINAPI FlushFileBuffers(void *handle);
IOFLW_WIN_IMPORT void *IOFLW_WINAPI         GetStdHandle(unsigned long which);
IOFLW_WIN_IMPORT unsigned long IOFLW_WINAPI GetFileType(void *handle);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   CreatePipe(void **read_end, void **write_end, void *security, unsigned long size);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   PeekNamedPipe(void *handle, void *buffer, unsigned long length,
                                                  unsigned long *read_out, unsigned long *available_out,
                                                  unsigned long *left_out);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   SetHandleInformation(void *handle, unsigned long mask, unsigned long flags);
IOFLW_WIN_IMPORT void *IOFLW_WINAPI GetCurrentProcess(void);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   DuplicateHandle(void *source_process, void *source_handle, void *target_process,
                                                    void **target_handle, unsigned long access, int inherit,
                                                    unsigned long options);
IOFLW_WIN_IMPORT unsigned long IOFLW_WINAPI WaitForSingleObject(void *handle, unsigned long timeout);
IOFLW_WIN_IMPORT void IOFLW_WINAPI          Sleep(unsigned long milliseconds);
IOFLW_WIN_IMPORT int IOFLW_WINAPI           GetExitCodeProcess(void *process, unsigned long *exit_code);
IOFLW_WIN_IMPORT int IOFLW_WINAPI           TerminateProcess(void *process, unsigned long exit_code);
IOFLW_WIN_IMPORT int IOFLW_WINAPI CreateProcessW(const unsigned short *application, unsigned short *command,
                                                 void *process_attributes, void *thread_attributes, int inherit_handles,
                                                 unsigned long creation_flags, void *environment,
                                                 const unsigned short          *current_directory,
                                                 struct ioflw_win_startup_info *startup,
                                                 struct ioflw_win_process_info *process_info);

#    define IOFLW_INVALID_HANDLE ((void *) (intptr_t) -1)
#    define IOFLW_GENERIC_READ 0x80000000ul
#    define IOFLW_GENERIC_WRITE 0x40000000ul
#    define IOFLW_FILE_SHARE_ALL 0x00000007ul
#    define IOFLW_OPEN_EXISTING 3ul
#    define IOFLW_OPEN_ALWAYS 4ul
#    define IOFLW_CREATE_NEW 1ul
#    define IOFLW_CREATE_ALWAYS 2ul
#    define IOFLW_TRUNCATE_EXISTING 5ul
#    define IOFLW_FILE_ATTRIBUTE_NORMAL 0x00000080ul
#    define IOFLW_FILE_ATTRIBUTE_DIRECTORY 0x00000010ul
#    define IOFLW_FILE_FLAG_BACKUP_SEMANTICS 0x02000000ul
#    define IOFLW_FILE_TYPE_DISK 1ul
#    define IOFLW_FILE_TYPE_CHAR 2ul
#    define IOFLW_FILE_TYPE_PIPE 3ul
#    define IOFLW_STANDARD_INPUT_HANDLE ((unsigned long) -10)
#    define IOFLW_STANDARD_OUTPUT_HANDLE ((unsigned long) -11)
#    define IOFLW_STANDARD_ERROR_HANDLE ((unsigned long) -12)
#    define IOFLW_WAIT_OBJECT_0 0ul
#    define IOFLW_WAIT_TIMEOUT 258ul
#    define IOFLW_WAIT_FAILED 0xFFFFFFFFul
#    define IOFLW_HANDLE_FLAG_INHERIT 1ul
#    define IOFLW_DUPLICATE_SAME_ACCESS 0x00000002ul
#    define IOFLW_STARTF_USESTDHANDLES 0x00000100ul
#    define IOFLW_INFINITE 0xFFFFFFFFul
#    define IOFLW_WIDE_PATH_CAPACITY 512u
#    define IOFLW_WIDE_COMMAND_CAPACITY 2048u

static void *handle_from_file(const struct ioflw_file *file) { return (void *) (intptr_t) file->native; }

static long long handle_to_native(void *handle) { return (long long) (intptr_t) handle; }

static int handle_is_pipe(void *handle) { return GetFileType(handle) == IOFLW_FILE_TYPE_PIPE; }
#endif

#if IOFLW_OS_POSIX
#    define IOFLW_F_DUPFD 0
#    define IOFLW_F_SETFD 2
#    define IOFLW_FD_CLOEXEC 1
#    if IOFLW_OS_MACOS
#        define IOFLW_O_CREAT 0x0200
#        define IOFLW_O_TRUNC 0x0400
#        define IOFLW_O_APPEND 0x0008
#        define IOFLW_O_EXCL 0x0800
#        define IOFLW_O_NONBLOCK 0x0004
#        define IOFLW_O_DIRECTORY 0x100000
#        define IOFLW_O_CLOEXEC 0x1000000
#        define IOFLW_F_GETFL 3
#        define IOFLW_F_SETFL 4
#        define IOFLW_EAGAIN 35
#        define IOFLW_ENOTEMPTY 66
#        define IOFLW_ELOOP 62
#        define IOFLW_EOVERFLOW 84
#        define IOFLW_ETIMEDOUT 60
#        define IOFLW_EOPNOTSUPP 45
#        define IOFLW_ENOSYS 78
#        define IOFLW_ENAMETOOLONG 63
extern int *__error(void);
#        define ioflw_errno_value() (*__error())
#    else
#        define IOFLW_O_CREAT 0100
#        define IOFLW_O_TRUNC 01000
#        define IOFLW_O_APPEND 02000
#        define IOFLW_O_EXCL 0200
#        define IOFLW_O_NONBLOCK 04000
#        define IOFLW_O_DIRECTORY 0200000
#        define IOFLW_O_CLOEXEC 02000000
#        define IOFLW_F_GETFL 3
#        define IOFLW_F_SETFL 4
#        define IOFLW_EAGAIN 11
#        define IOFLW_ENOTEMPTY 39
#        define IOFLW_ELOOP 40
#        define IOFLW_EOVERFLOW 75
#        define IOFLW_ETIMEDOUT 110
#        define IOFLW_EOPNOTSUPP 95
#        define IOFLW_ENOSYS 38
#        define IOFLW_ENAMETOOLONG 36
extern int *__errno_location(void);
#        define ioflw_errno_value() (*__errno_location())
#    endif

#    define IOFLW_O_RDONLY 0
#    define IOFLW_O_WRONLY 1
#    define IOFLW_O_RDWR 2

struct ioflw_os_pollfd {
    int   descriptor;
    short events;
    short revents;
};

#    if IOFLW_OS_MACOS
#        define IOFLW_POLL_COUNT_TYPE unsigned int
#    else
#        define IOFLW_POLL_COUNT_TYPE unsigned long
#    endif
#    if IOFLW_OS_MACOS || LONG_MAX == LLONG_MAX
typedef long long ioflw_off_t;
#        define IOFLW_OFF_MIN LLONG_MIN
#        define IOFLW_OFF_MAX LLONG_MAX
#    else
typedef long ioflw_off_t;
#        define IOFLW_OFF_MIN LONG_MIN
#        define IOFLW_OFF_MAX LONG_MAX
#    endif
extern int         open(const char *path, int flags, ...);
extern long        read(int descriptor, void *buffer, size_t length);
extern long        write(int descriptor, const void *buffer, size_t length);
extern int         close(int descriptor);
extern ioflw_off_t lseek(int descriptor, ioflw_off_t offset, int whence);
extern int         ftruncate(int descriptor, ioflw_off_t length);
extern int         fsync(int descriptor);
extern int         fcntl(int descriptor, int command, ...);
extern int         pipe(int descriptors[2]);
extern int         poll(struct ioflw_os_pollfd *descriptors, IOFLW_POLL_COUNT_TYPE count, int timeout);
extern int         kill(int process_id, int signal);
extern int         waitpid(int process_id, int *status, int options);
extern int         fork(void);
extern int         dup2(int old_descriptor, int new_descriptor);
extern int         execvp(const char *file, const char *const *arguments);
extern void        _exit(int status);
extern int         chdir(const char *path);

#    define IOFLW_WNOHANG 1
#    define IOFLW_SIGTERM 15
#    define IOFLW_SIGKILL 9
#    define IOFLW_POLLIN 0x001
#    define IOFLW_POLLOUT 0x004
#    define IOFLW_POLLERR 0x008
#    define IOFLW_POLLHUP 0x010
#    define IOFLW_POLLNVAL 0x020
#endif

#define IOFLW_PROCESS_STATE_CLOSED 0u
#define IOFLW_PROCESS_STATE_RUNNING 1u
#define IOFLW_PROCESS_STATE_REAPED 2u

void ioflw_memory_copy(void *destination, const void *source, size_t length) {
    unsigned char       *out = (unsigned char *) destination;
    const unsigned char *in = (const unsigned char *) source;
    size_t               i;

    for (i = 0; i < length; i++) {
        out[i] = in[i];
    }
}

void ioflw_memory_zero(void *destination, size_t length) {
    unsigned char *out = (unsigned char *) destination;
    size_t         i;

    for (i = 0; i < length; i++) {
        out[i] = 0;
    }
}

int ioflw_memory_equal(const void *left, const void *right, size_t length) {
    const unsigned char *a = (const unsigned char *) left;
    const unsigned char *b = (const unsigned char *) right;
    size_t               i;

    for (i = 0; i < length; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}

size_t ioflw_cstring_length(const char *text) {
    size_t length = 0;
    if (text == NULL) {
        return 0;
    }
    while (text[length] != '\0') {
        length++;
    }
    return length;
}

const char *ioflw_status_name(enum ioflw_status status) {
    switch (status) {
        case IOFLW_OK:
            return "ok";
        case IOFLW_EOF:
            return "end_of_file";
        case IOFLW_WOULD_BLOCK:
            return "would_block";
        case IOFLW_INVALID_ARGUMENT:
            return "invalid_argument";
        case IOFLW_NOT_FOUND:
            return "not_found";
        case IOFLW_ACCESS_DENIED:
            return "access_denied";
        case IOFLW_ALREADY_EXISTS:
            return "already_exists";
        case IOFLW_NOT_DIRECTORY:
            return "not_directory";
        case IOFLW_IS_DIRECTORY:
            return "is_directory";
        case IOFLW_NOT_EMPTY:
            return "not_empty";
        case IOFLW_BAD_DESCRIPTOR:
            return "bad_descriptor";
        case IOFLW_BROKEN_PIPE:
            return "broken_pipe";
        case IOFLW_INTERRUPTED:
            return "interrupted";
        case IOFLW_TIMED_OUT:
            return "timed_out";
        case IOFLW_UNSUPPORTED:
            return "unsupported";
        case IOFLW_NAME_TOO_LONG:
            return "name_too_long";
        case IOFLW_NO_SPACE:
            return "no_space";
        case IOFLW_TOO_MANY_OPEN:
            return "too_many_open";
        case IOFLW_OVERFLOW:
            return "overflow";
        case IOFLW_IO_ERROR:
            return "io_error";
    }
    return "unknown";
}

enum ioflw_status ioflw_system_status(void) {
#if IOFLW_OS_WINDOWS
    unsigned long code = GetLastError();
    switch (code) {
        case 2ul:
        case 3ul:
            return IOFLW_NOT_FOUND;
        case 5ul:
            return IOFLW_ACCESS_DENIED;
        case 80ul:
        case 183ul:
            return IOFLW_ALREADY_EXISTS;
        case 267ul:
            return IOFLW_NOT_DIRECTORY;
        case 145ul:
            return IOFLW_NOT_EMPTY;
        case 6ul:
            return IOFLW_BAD_DESCRIPTOR;
        case 109ul:
        case 232ul:
            return IOFLW_BROKEN_PIPE;
        case 995ul:
            return IOFLW_INTERRUPTED;
        case 146ul:
            return IOFLW_TIMED_OUT;
        case 1ul:
        case 50ul:
        case 120ul:
            return IOFLW_UNSUPPORTED;
        case 112ul:
            return IOFLW_NO_SPACE;
        case 206ul:
            return IOFLW_NAME_TOO_LONG;
        case 122ul:
            return IOFLW_OVERFLOW;
        case 87ul:
            return IOFLW_INVALID_ARGUMENT;
        case 4ul:
        case 8ul:
            return IOFLW_TOO_MANY_OPEN;
        default:
            return IOFLW_IO_ERROR;
    }
#elif IOFLW_OS_POSIX
    int code = ioflw_errno_value();
    switch (code) {
        case 2:
            return IOFLW_NOT_FOUND;
        case 1:
        case 13:
            return IOFLW_ACCESS_DENIED;
        case 17:
            return IOFLW_ALREADY_EXISTS;
        case 20:
            return IOFLW_NOT_DIRECTORY;
        case 21:
            return IOFLW_IS_DIRECTORY;
        case IOFLW_ENOTEMPTY:
            return IOFLW_NOT_EMPTY;
        case 9:
            return IOFLW_BAD_DESCRIPTOR;
        case 32:
            return IOFLW_BROKEN_PIPE;
        case 4:
            return IOFLW_INTERRUPTED;
        case IOFLW_EAGAIN:
            return IOFLW_WOULD_BLOCK;
        case IOFLW_ETIMEDOUT:
            return IOFLW_TIMED_OUT;
        case IOFLW_EOPNOTSUPP:
        case IOFLW_ENOSYS:
            return IOFLW_UNSUPPORTED;
        case IOFLW_ENAMETOOLONG:
            return IOFLW_NAME_TOO_LONG;
        case 28:
            return IOFLW_NO_SPACE;
        case 23:
        case 24:
            return IOFLW_TOO_MANY_OPEN;
        case 34:
        case IOFLW_EOVERFLOW:
            return IOFLW_OVERFLOW;
        case 22:
            return IOFLW_INVALID_ARGUMENT;
        default:
            return IOFLW_IO_ERROR;
    }
#else
    return IOFLW_UNSUPPORTED;
#endif
}

#if IOFLW_OS_WINDOWS
enum ioflw_status ioflw_utf8_to_wide(const char *input, unsigned short *output, size_t capacity, size_t *length_out) {
    size_t index = 0;
    size_t position = 0;

    if (input == NULL || output == NULL || length_out == NULL || capacity == 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
    while (input[index] != '\0') {
        unsigned char first = (unsigned char) input[index];
        unsigned int  code_point;
        size_t        consumed;

        if (first < 0x80u) {
            code_point = first;
            consumed = 1;
        } else if (first >= 0xC2u && first <= 0xDFu) {
            if (input[index + 1] == '\0') {
                return IOFLW_INVALID_ARGUMENT;
            }
            code_point = ((unsigned int) (first & 0x1Fu) << 6) |
                         (unsigned int) ((unsigned char) input[index + 1] & 0x3Fu);
            consumed = 2;
            if (((unsigned char) input[index + 1] & 0xC0u) != 0x80u) {
                return IOFLW_INVALID_ARGUMENT;
            }
        } else if (first >= 0xE0u && first <= 0xEFu) {
            unsigned char second;
            unsigned char third;

            if (input[index + 1] == '\0' || input[index + 2] == '\0') {
                return IOFLW_INVALID_ARGUMENT;
            }
            second = (unsigned char) input[index + 1];
            third = (unsigned char) input[index + 2];
            if ((second & 0xC0u) != 0x80u || (third & 0xC0u) != 0x80u) {
                return IOFLW_INVALID_ARGUMENT;
            }
            code_point = ((unsigned int) (first & 0x0Fu) << 12) | ((unsigned int) (second & 0x3Fu) << 6) |
                         (unsigned int) (third & 0x3Fu);
            consumed = 3;
            if (code_point < 0x800u || (code_point >= 0xD800u && code_point <= 0xDFFFu)) {
                return IOFLW_INVALID_ARGUMENT;
            }
        } else if (first >= 0xF0u && first <= 0xF4u) {
            unsigned char second;
            unsigned char third;
            unsigned char fourth;

            if (input[index + 1] == '\0' || input[index + 2] == '\0' || input[index + 3] == '\0') {
                return IOFLW_INVALID_ARGUMENT;
            }
            second = (unsigned char) input[index + 1];
            third = (unsigned char) input[index + 2];
            fourth = (unsigned char) input[index + 3];
            if ((second & 0xC0u) != 0x80u || (third & 0xC0u) != 0x80u || (fourth & 0xC0u) != 0x80u) {
                return IOFLW_INVALID_ARGUMENT;
            }
            code_point = ((unsigned int) (first & 0x07u) << 18) | ((unsigned int) (second & 0x3Fu) << 12) |
                         ((unsigned int) (third & 0x3Fu) << 6) | (unsigned int) (fourth & 0x3Fu);
            consumed = 4;
            if (code_point < 0x10000u || code_point > 0x10FFFFu) {
                return IOFLW_INVALID_ARGUMENT;
            }
        } else {
            return IOFLW_INVALID_ARGUMENT;
        }

        if (code_point <= 0xFFFFu) {
            if (position + 1u >= capacity) {
                return IOFLW_OVERFLOW;
            }
            output[position++] = (unsigned short) code_point;
        } else {
            unsigned int adjusted = code_point - 0x10000u;

            if (position + 2u >= capacity) {
                return IOFLW_OVERFLOW;
            }
            output[position++] = (unsigned short) (0xD800u + (adjusted >> 10));
            output[position++] = (unsigned short) (0xDC00u + (adjusted & 0x3FFu));
        }
        index += consumed;
    }
    output[position] = 0;
    *length_out = position;
    return IOFLW_OK;
}

enum ioflw_status ioflw_wide_to_utf8(const unsigned short *input, size_t input_length, char *output, size_t capacity,
                                     size_t *length_out) {
    size_t position = 0;
    size_t index;

    if (input == NULL || output == NULL || length_out == NULL || capacity == 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
    for (index = 0; index < input_length; index++) {
        unsigned int code_point = input[index];

        if (code_point >= 0xD800u && code_point <= 0xDBFFu) {
            unsigned int low;

            if (index + 1u >= input_length) {
                return IOFLW_INVALID_ARGUMENT;
            }
            low = input[index + 1];
            if (low < 0xDC00u || low > 0xDFFFu) {
                return IOFLW_INVALID_ARGUMENT;
            }
            code_point = 0x10000u + ((code_point - 0xD800u) << 10) + (low - 0xDC00u);
            index++;
        } else if (code_point >= 0xDC00u && code_point <= 0xDFFFu) {
            return IOFLW_INVALID_ARGUMENT;
        }

        if (code_point < 0x80u) {
            if (position + 1u >= capacity) {
                return IOFLW_OVERFLOW;
            }
            output[position++] = (char) code_point;
        } else if (code_point < 0x800u) {
            if (position + 2u >= capacity) {
                return IOFLW_OVERFLOW;
            }
            output[position++] = (char) (0xC0u | (code_point >> 6));
            output[position++] = (char) (0x80u | (code_point & 0x3Fu));
        } else if (code_point < 0x10000u) {
            if (position + 3u >= capacity) {
                return IOFLW_OVERFLOW;
            }
            output[position++] = (char) (0xE0u | (code_point >> 12));
            output[position++] = (char) (0x80u | ((code_point >> 6) & 0x3Fu));
            output[position++] = (char) (0x80u | (code_point & 0x3Fu));
        } else {
            if (position + 4u >= capacity) {
                return IOFLW_OVERFLOW;
            }
            output[position++] = (char) (0xF0u | (code_point >> 18));
            output[position++] = (char) (0x80u | ((code_point >> 12) & 0x3Fu));
            output[position++] = (char) (0x80u | ((code_point >> 6) & 0x3Fu));
            output[position++] = (char) (0x80u | (code_point & 0x3Fu));
        }
    }
    output[position] = '\0';
    *length_out = position;
    return IOFLW_OK;
}
#endif

static int file_is_open(const struct ioflw_file *file) { return file != NULL && file->kind != IOFLW_FILE_KIND_CLOSED; }

static void file_mark_closed(struct ioflw_file *file) {
    if (file == NULL) {
        return;
    }
    file->native = -1;
    file->kind = IOFLW_FILE_KIND_CLOSED;
    file->flags = 0;
    file->is_standard = 0;
    file->reserved = 0;
}

static enum ioflw_status validate_path_and_file(const char *path, struct ioflw_file *file) {
    if (path == NULL || path[0] == '\0' || file == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    return IOFLW_OK;
}

enum ioflw_status ioflw_open(const char *path, unsigned int flags, struct ioflw_file *file) {
    enum ioflw_status result;

    if (file == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    file_mark_closed(file);
    result = validate_path_and_file(path, file);
    if (result != IOFLW_OK) {
        return result;
    }
    if ((flags & (IOFLW_OPEN_READ | IOFLW_OPEN_WRITE)) == 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if ((flags & IOFLW_OPEN_TRUNCATE) != 0 && (flags & IOFLW_OPEN_WRITE) == 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned short wide_path[IOFLW_WIDE_PATH_CAPACITY];
        size_t         wide_length = 0;
        unsigned long  access = 0;
        unsigned long  disposition;
        unsigned long  attributes = IOFLW_FILE_ATTRIBUTE_NORMAL;
        void          *handle;

        result = ioflw_utf8_to_wide(path, wide_path, IOFLW_WIDE_PATH_CAPACITY, &wide_length);
        if (result != IOFLW_OK) {
            return result == IOFLW_OVERFLOW ? IOFLW_NAME_TOO_LONG : result;
        }
        (void) wide_length;
        if ((flags & IOFLW_OPEN_READ) != 0) {
            access |= IOFLW_GENERIC_READ;
        }
        if ((flags & IOFLW_OPEN_WRITE) != 0) {
            access |= IOFLW_GENERIC_WRITE;
        }
        if ((flags & IOFLW_OPEN_CREATE) != 0) {
            if ((flags & IOFLW_OPEN_EXCLUSIVE) != 0) {
                disposition = IOFLW_CREATE_NEW;
            } else if ((flags & IOFLW_OPEN_TRUNCATE) != 0) {
                disposition = IOFLW_CREATE_ALWAYS;
            } else {
                disposition = IOFLW_OPEN_ALWAYS;
            }
        } else if ((flags & IOFLW_OPEN_TRUNCATE) != 0) {
            disposition = IOFLW_TRUNCATE_EXISTING;
        } else {
            disposition = IOFLW_OPEN_EXISTING;
        }
        if ((flags & IOFLW_OPEN_DIRECTORY) != 0) {
            attributes |= IOFLW_FILE_FLAG_BACKUP_SEMANTICS;
        }
        handle = CreateFileW(wide_path, access, IOFLW_FILE_SHARE_ALL, NULL, disposition, attributes, NULL);
        if (handle == IOFLW_INVALID_HANDLE) {
            return ioflw_system_status();
        }
        if ((flags & IOFLW_OPEN_DIRECTORY) != 0) {
            struct ioflw_win_file_info information;
            enum ioflw_status          status;

            if (GetFileInformationByHandle(handle, &information) == 0) {
                status = ioflw_system_status();
                (void) CloseHandle(handle);
                return status;
            }
            if ((information.attributes & IOFLW_FILE_ATTRIBUTE_DIRECTORY) == 0) {
                (void) CloseHandle(handle);
                return IOFLW_NOT_DIRECTORY;
            }
        }
        file->native = handle_to_native(handle);
        file->kind = handle_is_pipe(handle) ? IOFLW_FILE_KIND_PIPE : IOFLW_FILE_KIND_DEVICE;
        file->flags = flags;
        file->is_standard = 0;
        file->reserved = 0;
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    {
        int oflags;
        int descriptor;

        oflags = ((flags & (IOFLW_OPEN_READ | IOFLW_OPEN_WRITE)) == (IOFLW_OPEN_READ | IOFLW_OPEN_WRITE))
                         ? IOFLW_O_RDWR
                         : (((flags & IOFLW_OPEN_READ) != 0) ? IOFLW_O_RDONLY : IOFLW_O_WRONLY);
        if ((flags & IOFLW_OPEN_CREATE) != 0) {
            oflags |= IOFLW_O_CREAT;
        }
        if ((flags & IOFLW_OPEN_TRUNCATE) != 0) {
            oflags |= IOFLW_O_TRUNC;
        }
        if ((flags & IOFLW_OPEN_APPEND) != 0) {
            oflags |= IOFLW_O_APPEND;
        }
        if ((flags & IOFLW_OPEN_EXCLUSIVE) != 0) {
            oflags |= IOFLW_O_EXCL;
        }
        if ((flags & IOFLW_OPEN_NONBLOCK) != 0) {
            oflags |= IOFLW_O_NONBLOCK;
        }
        if ((flags & IOFLW_OPEN_DIRECTORY) != 0) {
            oflags |= IOFLW_O_DIRECTORY;
        }
        oflags |= IOFLW_O_CLOEXEC;
        descriptor = open(path, oflags, 0666);
        if (descriptor < 0) {
            return ioflw_system_status();
        }
        file->native = (long long) descriptor;
        file->kind = IOFLW_FILE_KIND_DEVICE;
        file->flags = flags;
        file->is_standard = 0;
        file->reserved = 0;
        return IOFLW_OK;
    }
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_open_standard(unsigned int which, struct ioflw_file *file) {
    if (file == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    file_mark_closed(file);
    if (which > IOFLW_STANDARD_ERROR) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned long std_constant =
                which == IOFLW_STANDARD_INPUT
                        ? IOFLW_STANDARD_INPUT_HANDLE
                        : (which == IOFLW_STANDARD_OUTPUT ? IOFLW_STANDARD_OUTPUT_HANDLE : IOFLW_STANDARD_ERROR_HANDLE);
        void *handle = GetStdHandle(std_constant);

        if (handle == NULL || handle == IOFLW_INVALID_HANDLE) {
            return IOFLW_BAD_DESCRIPTOR;
        }
        file->native = handle_to_native(handle);
        file->kind = handle_is_pipe(handle) ? IOFLW_FILE_KIND_PIPE : IOFLW_FILE_KIND_DEVICE;
        file->flags = which == IOFLW_STANDARD_INPUT ? IOFLW_OPEN_READ : IOFLW_OPEN_WRITE;
        file->is_standard = 1;
        file->reserved = 0;
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    file->native = (long long) which;
    file->kind = IOFLW_FILE_KIND_DEVICE;
    file->flags = which == IOFLW_STANDARD_INPUT ? IOFLW_OPEN_READ : IOFLW_OPEN_WRITE;
    file->is_standard = 1;
    file->reserved = 0;
    return IOFLW_OK;
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_close(struct ioflw_file *file) {
    enum ioflw_status result = IOFLW_OK;

    if (file == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (!file_is_open(file)) {
        return IOFLW_BAD_DESCRIPTOR;
    }
    if (file->is_standard == 0) {
#if IOFLW_OS_WINDOWS
        if (CloseHandle(handle_from_file(file)) == 0) {
            result = ioflw_system_status();
        }
#elif IOFLW_OS_POSIX
        if (close((int) file->native) != 0) {
            result = ioflw_system_status();
        }
#else
        result = IOFLW_UNSUPPORTED;
#endif
    }
    file_mark_closed(file);
    return result;
}

enum ioflw_status ioflw_read(struct ioflw_file *file, void *buffer, size_t capacity, size_t *read_out) {
    if (read_out != NULL) {
        *read_out = 0;
    }
    if (!file_is_open(file) || read_out == NULL || (buffer == NULL && capacity != 0)) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (capacity == 0) {
        return IOFLW_OK;
    }
#if IOFLW_OS_WINDOWS
    {
        void         *handle = handle_from_file(file);
        unsigned long want = capacity > 0xFFFFFFFFu ? 0xFFFFFFFFu : (unsigned long) capacity;
        unsigned long got = 0;

        if (file->kind == IOFLW_FILE_KIND_PIPE && (file->flags & IOFLW_OPEN_NONBLOCK) != 0) {
            unsigned long available = 0;

            if (PeekNamedPipe(handle, NULL, 0, NULL, &available, NULL) == 0) {
                enum ioflw_status status = ioflw_system_status();
                return status == IOFLW_BROKEN_PIPE ? IOFLW_EOF : status;
            }
            if (available == 0) {
                return IOFLW_WOULD_BLOCK;
            }
            if (want > available) {
                want = available;
            }
        }
        if (ReadFile(handle, buffer, want, &got, NULL) == 0) {
            enum ioflw_status status = ioflw_system_status();

            if (status == IOFLW_BROKEN_PIPE) {
                return IOFLW_EOF;
            }
            return status;
        }
        if (got == 0) {
            return IOFLW_EOF;
        }
        *read_out = (size_t) got;
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    {
        size_t amount = capacity > (size_t) LONG_MAX ? (size_t) LONG_MAX : capacity;
        long   result = read((int) file->native, buffer, amount);

        if (result < 0) {
            return ioflw_system_status();
        }
        if (result == 0) {
            return IOFLW_EOF;
        }
        *read_out = (size_t) result;
        return IOFLW_OK;
    }
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_write(struct ioflw_file *file, const void *buffer, size_t length, size_t *written_out) {
    if (written_out != NULL) {
        *written_out = 0;
    }
    if (!file_is_open(file) || written_out == NULL || (buffer == NULL && length != 0)) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (length == 0) {
        return IOFLW_OK;
    }
#if IOFLW_OS_WINDOWS
    {
        void         *handle = handle_from_file(file);
        unsigned long want = length > 0xFFFFFFFFu ? 0xFFFFFFFFu : (unsigned long) length;
        unsigned long wrote = 0;

        if ((file->flags & IOFLW_OPEN_APPEND) != 0) {
            struct ioflw_win_large_integer distance;

            distance.quad_part = 0;
            if (SetFilePointerEx(handle, distance, NULL, IOFLW_SEEK_END) == 0) {
                return ioflw_system_status();
            }
        }
        if (WriteFile(handle, buffer, want, &wrote, NULL) == 0) {
            return ioflw_system_status();
        }
        *written_out = (size_t) wrote;
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    {
        size_t amount = length > (size_t) LONG_MAX ? (size_t) LONG_MAX : length;
        long   result = write((int) file->native, buffer, amount);

        if (result < 0) {
            return ioflw_system_status();
        }
        *written_out = (size_t) result;
        return IOFLW_OK;
    }
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_seek(struct ioflw_file *file, long long offset, unsigned int whence, long long *position_out) {
    if (position_out != NULL) {
        *position_out = 0;
    }
    if (!file_is_open(file) || position_out == NULL || whence > IOFLW_SEEK_END) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        struct ioflw_win_large_integer distance;
        struct ioflw_win_large_integer result;
        unsigned long                  method = whence;

        distance.quad_part = offset;
        result.quad_part = 0;
        if (SetFilePointerEx(handle_from_file(file), distance, &result, method) == 0) {
            return ioflw_system_status();
        }
        *position_out = result.quad_part;
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    {
        ioflw_off_t result;

        if (offset < IOFLW_OFF_MIN || offset > IOFLW_OFF_MAX) {
            return IOFLW_OVERFLOW;
        }
        result = lseek((int) file->native, (ioflw_off_t) offset, (int) whence);
        if (result < 0) {
            return ioflw_system_status();
        }
        *position_out = (long long) result;
        return IOFLW_OK;
    }
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_tell(struct ioflw_file *file, long long *position_out) {
    if (position_out == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    return ioflw_seek(file, 0, IOFLW_SEEK_CURRENT, position_out);
}

enum ioflw_status ioflw_truncate(struct ioflw_file *file, long long size) {
    if (!file_is_open(file) || size < 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        struct ioflw_win_large_integer saved;
        struct ioflw_win_large_integer target;
        struct ioflw_win_large_integer restored;
        void                          *handle = handle_from_file(file);
        enum ioflw_status              result = IOFLW_OK;

        saved.quad_part = 0;
        target.quad_part = size;
        restored.quad_part = 0;
        if (SetFilePointerEx(handle, saved, &saved, IOFLW_SEEK_CURRENT) == 0) {
            return ioflw_system_status();
        }
        if (SetFilePointerEx(handle, target, NULL, IOFLW_SEEK_SET) == 0) {
            return ioflw_system_status();
        }
        if (SetEndOfFile(handle) == 0) {
            result = ioflw_system_status();
        }
        if (SetFilePointerEx(handle, saved, &restored, IOFLW_SEEK_SET) == 0 && result == IOFLW_OK) {
            result = ioflw_system_status();
        }
        return result;
    }
#elif IOFLW_OS_POSIX
    if (size > IOFLW_OFF_MAX) {
        return IOFLW_OVERFLOW;
    }
    if (ftruncate((int) file->native, (ioflw_off_t) size) != 0) {
        return ioflw_system_status();
    }
    return IOFLW_OK;
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_sync(struct ioflw_file *file) {
    if (!file_is_open(file)) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    if (FlushFileBuffers(handle_from_file(file)) == 0) {
        return ioflw_system_status();
    }
    return IOFLW_OK;
#elif IOFLW_OS_POSIX
    if (fsync((int) file->native) != 0) {
        return ioflw_system_status();
    }
    return IOFLW_OK;
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_set_nonblocking(struct ioflw_file *file, int enable) {
    if (!file_is_open(file)) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    if (enable != 0) {
        file->flags |= IOFLW_OPEN_NONBLOCK;
    } else {
        file->flags &= ~IOFLW_OPEN_NONBLOCK;
    }
    return IOFLW_OK;
#elif IOFLW_OS_POSIX
    {
        int current = fcntl((int) file->native, IOFLW_F_GETFL);

        if (current < 0) {
            return ioflw_system_status();
        }
        if (enable != 0) {
            current |= IOFLW_O_NONBLOCK;
        } else {
            current &= ~IOFLW_O_NONBLOCK;
        }
        if (fcntl((int) file->native, IOFLW_F_SETFL, current) < 0) {
            return ioflw_system_status();
        }
        if (enable != 0) {
            file->flags |= IOFLW_OPEN_NONBLOCK;
        } else {
            file->flags &= ~IOFLW_OPEN_NONBLOCK;
        }
        return IOFLW_OK;
    }
#else
    (void) enable;
    return IOFLW_UNSUPPORTED;
#endif
}

static void delay_one_millisecond(void) {
#if IOFLW_OS_WINDOWS
    Sleep(1);
#elif IOFLW_OS_POSIX
    (void) poll(NULL, 0, 1);
#else
    (void) 0;
#endif
}

static unsigned int poll_events_once(struct ioflw_file *file, unsigned int events) {
#if IOFLW_OS_WINDOWS
    void         *handle = handle_from_file(file);
    unsigned long file_type = GetFileType(handle);
    unsigned int  revents = 0;

    if ((events & IOFLW_EVENT_READ) != 0) {
        if (file_type == IOFLW_FILE_TYPE_PIPE) {
            unsigned long available = 0;

            if (PeekNamedPipe(handle, NULL, 0, NULL, &available, NULL) == 0) {
                unsigned long code = GetLastError();

                if (code == 109ul || code == 232ul) {
                    revents |= IOFLW_EVENT_HANGUP;
                } else {
                    revents |= IOFLW_EVENT_ERROR;
                }
            } else if (available > 0) {
                revents |= IOFLW_EVENT_READ;
            }
        } else if (file_type == IOFLW_FILE_TYPE_CHAR) {
            if (WaitForSingleObject(handle, 0) == IOFLW_WAIT_OBJECT_0) {
                revents |= IOFLW_EVENT_READ;
            }
        } else if (file_type == IOFLW_FILE_TYPE_DISK) {
            revents |= IOFLW_EVENT_READ;
        } else {
            revents |= IOFLW_EVENT_ERROR;
        }
    }
    if ((events & IOFLW_EVENT_WRITE) != 0) {
        if (file_type == IOFLW_FILE_TYPE_DISK || file_type == IOFLW_FILE_TYPE_CHAR ||
            file_type == IOFLW_FILE_TYPE_PIPE) {
            revents |= IOFLW_EVENT_WRITE;
        } else {
            revents |= IOFLW_EVENT_ERROR;
        }
    }
    return revents;
#elif IOFLW_OS_POSIX
    struct ioflw_os_pollfd descriptor;
    int                    result;
    unsigned int           revents = 0;

    descriptor.descriptor = (int) file->native;
    descriptor.events = 0;
    descriptor.revents = 0;
    if ((events & IOFLW_EVENT_READ) != 0) {
        descriptor.events |= IOFLW_POLLIN;
    }
    if ((events & IOFLW_EVENT_WRITE) != 0) {
        descriptor.events |= IOFLW_POLLOUT;
    }
    result = poll(&descriptor, 1, 0);
    if (result < 0) {
        return IOFLW_EVENT_ERROR;
    }
    if ((descriptor.revents & IOFLW_POLLIN) != 0) {
        revents |= IOFLW_EVENT_READ;
    }
    if ((descriptor.revents & IOFLW_POLLOUT) != 0) {
        revents |= IOFLW_EVENT_WRITE;
    }
    if ((descriptor.revents & (IOFLW_POLLERR | IOFLW_POLLNVAL)) != 0) {
        revents |= IOFLW_EVENT_ERROR;
    }
    if ((descriptor.revents & IOFLW_POLLHUP) != 0) {
        revents |= IOFLW_EVENT_HANGUP;
    }
    return revents;
#else
    (void) file;
    (void) events;
    return IOFLW_EVENT_ERROR;
#endif
}

enum ioflw_status ioflw_poll(struct ioflw_poll_item *items, size_t count, long long timeout_ms, size_t *ready_out) {
    size_t i;

    if (ready_out == NULL || (items == NULL && count != 0)) {
        return IOFLW_INVALID_ARGUMENT;
    }
    *ready_out = 0;
    for (i = 0; i < count; i++) {
        if (!file_is_open(items[i].file)) {
            return IOFLW_BAD_DESCRIPTOR;
        }
        items[i].revents = 0;
    }
    if (timeout_ms == 0) {
        for (i = 0; i < count; i++) {
            items[i].revents = poll_events_once(items[i].file, items[i].events);
            if (items[i].revents != 0) {
                (*ready_out)++;
            }
        }
        return IOFLW_OK;
    }
    {
        long long remaining = timeout_ms;

        for (;;) {
            size_t ready = 0;

            for (i = 0; i < count; i++) {
                items[i].revents = poll_events_once(items[i].file, items[i].events);
                if (items[i].revents != 0) {
                    ready++;
                }
            }
            if (ready != 0) {
                *ready_out = ready;
                return IOFLW_OK;
            }
            if (remaining == 0) {
                return IOFLW_OK;
            }
            delay_one_millisecond();
            if (remaining > 0) {
                remaining--;
            }
        }
    }
}

static enum ioflw_status async_attempt(struct ioflw_async_request *request) {
    struct ioflw_poll_item item;
    unsigned int           want_events;
    size_t                 ready = 0;
    size_t                 length = 0;
    enum ioflw_status      result;

    if (request->length == 0) {
        request->transferred = 0;
        request->state = IOFLW_ASYNC_DONE;
        request->status = IOFLW_OK;
        return IOFLW_OK;
    }
    want_events = request->operation == IOFLW_ASYNC_READ ? IOFLW_EVENT_READ : IOFLW_EVENT_WRITE;
    item.file = request->file;
    item.events = want_events;
    item.revents = 0;
    result = ioflw_poll(&item, 1, 0, &ready);
    if (result != IOFLW_OK) {
        request->state = IOFLW_ASYNC_FAILED;
        request->status = result;
        return IOFLW_OK;
    }
    if (ready == 0) {
        return IOFLW_OK;
    }
#if IOFLW_OS_WINDOWS
    if (request->operation == IOFLW_ASYNC_READ && file_is_open(request->file) &&
        request->file->kind == IOFLW_FILE_KIND_PIPE) {
        void         *handle = handle_from_file(request->file);
        unsigned long available = 0;
        unsigned long want;
        unsigned long got = 0;

        if (PeekNamedPipe(handle, NULL, 0, NULL, &available, NULL) == 0) {
            enum ioflw_status status = ioflw_system_status();

            if (status == IOFLW_BROKEN_PIPE) {
                request->transferred = 0;
                request->state = IOFLW_ASYNC_DONE;
                request->status = IOFLW_EOF;
            } else {
                request->state = IOFLW_ASYNC_FAILED;
                request->status = status;
            }
            return IOFLW_OK;
        }
        if (available == 0) {
            return IOFLW_OK;
        }
        want = request->length > 0xFFFFFFFFu ? 0xFFFFFFFFu : (unsigned long) request->length;
        if (want > available) {
            want = available;
        }
        if (ReadFile(handle, request->buffer, want, &got, NULL) == 0) {
            enum ioflw_status status = ioflw_system_status();

            if (status == IOFLW_BROKEN_PIPE) {
                request->transferred = 0;
                request->state = IOFLW_ASYNC_DONE;
                request->status = IOFLW_EOF;
            } else {
                request->state = IOFLW_ASYNC_FAILED;
                request->status = status;
            }
            return IOFLW_OK;
        }
        if (got == 0) {
            request->transferred = 0;
            request->state = IOFLW_ASYNC_DONE;
            request->status = IOFLW_EOF;
            return IOFLW_OK;
        }
        request->transferred = (size_t) got;
        request->state = IOFLW_ASYNC_DONE;
        request->status = IOFLW_OK;
        return IOFLW_OK;
    }
#endif
    if (request->operation == IOFLW_ASYNC_READ) {
        result = ioflw_read(request->file, request->buffer, request->length, &length);
        if (result == IOFLW_OK) {
            request->transferred = length;
            request->state = IOFLW_ASYNC_DONE;
            request->status = IOFLW_OK;
        } else if (result == IOFLW_EOF) {
            request->transferred = 0;
            request->state = IOFLW_ASYNC_DONE;
            request->status = IOFLW_EOF;
        } else if (result == IOFLW_WOULD_BLOCK) {
            request->state = IOFLW_ASYNC_PENDING;
            request->status = IOFLW_OK;
        } else {
            request->state = IOFLW_ASYNC_FAILED;
            request->status = result;
        }
    } else {
        result = ioflw_write(request->file, request->buffer, request->length, &length);
        if (result == IOFLW_OK) {
            request->transferred = length;
            request->state = IOFLW_ASYNC_DONE;
            request->status = IOFLW_OK;
        } else if (result == IOFLW_WOULD_BLOCK) {
            request->state = IOFLW_ASYNC_PENDING;
            request->status = IOFLW_OK;
        } else {
            request->state = IOFLW_ASYNC_FAILED;
            request->status = result;
        }
    }
    return IOFLW_OK;
}

enum ioflw_status ioflw_async_submit(struct ioflw_async_request *request) {
    if (request == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    request->transferred = 0;
    request->state = IOFLW_ASYNC_PENDING;
    request->status = IOFLW_OK;
    if (request->file == NULL || !file_is_open(request->file) ||
        (request->operation != IOFLW_ASYNC_READ && request->operation != IOFLW_ASYNC_WRITE) ||
        (request->buffer == NULL && request->length != 0)) {
        request->state = IOFLW_ASYNC_FAILED;
        request->status = IOFLW_INVALID_ARGUMENT;
        return IOFLW_INVALID_ARGUMENT;
    }
    (void) async_attempt(request);
    return IOFLW_OK;
}

enum ioflw_status ioflw_async_poll(struct ioflw_async_request *requests, size_t count, long long timeout_ms,
                                   size_t *completed_out) {
    size_t    i;
    long long remaining = timeout_ms;

    if (completed_out == NULL || (requests == NULL && count != 0)) {
        return IOFLW_INVALID_ARGUMENT;
    }
    *completed_out = 0;
    if (count == 0) {
        return IOFLW_OK;
    }
    for (i = 0; i < count; i++) {
        if (requests[i].state == IOFLW_ASYNC_PENDING) {
            (void) async_attempt(&requests[i]);
        }
    }
    if (timeout_ms != 0) {
        for (;;) {
            size_t cursor = 0;
            int    pending_found = 0;
            int    made_progress = 0;

            while (cursor < count) {
                struct ioflw_poll_item      batch_items[16];
                struct ioflw_async_request *batch_requests[16];
                size_t                      batch_count = 0;
                size_t                      ready = 0;
                size_t                      j;
                enum ioflw_status           poll_status;

                while (cursor < count && batch_count < 16) {
                    if (requests[cursor].state == IOFLW_ASYNC_PENDING) {
                        batch_requests[batch_count] = &requests[cursor];
                        batch_items[batch_count].file = requests[cursor].file;
                        batch_items[batch_count].events =
                                requests[cursor].operation == IOFLW_ASYNC_READ ? IOFLW_EVENT_READ : IOFLW_EVENT_WRITE;
                        batch_items[batch_count].revents = 0;
                        batch_count++;
                        pending_found = 1;
                    }
                    cursor++;
                }
                if (batch_count == 0) {
                    continue;
                }
                poll_status = ioflw_poll(batch_items, batch_count, 0, &ready);
                if (poll_status != IOFLW_OK) {
                    for (i = 0; i < count; i++) {
                        if (requests[i].state == IOFLW_ASYNC_DONE || requests[i].state == IOFLW_ASYNC_FAILED) {
                            (*completed_out)++;
                        }
                    }
                    return poll_status;
                }
                if (ready == 0) {
                    continue;
                }
                for (j = 0; j < batch_count; j++) {
                    if (batch_items[j].revents != 0 && batch_requests[j]->state == IOFLW_ASYNC_PENDING) {
                        (void) async_attempt(batch_requests[j]);
                        if (batch_requests[j]->state != IOFLW_ASYNC_PENDING) {
                            made_progress = 1;
                        }
                    }
                }
            }
            if (pending_found == 0) {
                break;
            }
            if (made_progress != 0) {
                remaining = 0;
                continue;
            }
            if (remaining == 0) {
                break;
            }
            delay_one_millisecond();
            if (remaining > 0) {
                remaining--;
            }
        }
    }
    for (i = 0; i < count; i++) {
        if (requests[i].state == IOFLW_ASYNC_DONE || requests[i].state == IOFLW_ASYNC_FAILED) {
            (*completed_out)++;
        }
    }
    return IOFLW_OK;
}

#if IOFLW_OS_POSIX
static enum ioflw_status open_pipe_cloexec(int descriptors[2]) {
    descriptors[0] = -1;
    descriptors[1] = -1;
    if (pipe(descriptors) != 0) {
        return ioflw_system_status();
    }
    if (fcntl(descriptors[0], IOFLW_F_SETFD, IOFLW_FD_CLOEXEC) < 0 ||
        fcntl(descriptors[1], IOFLW_F_SETFD, IOFLW_FD_CLOEXEC) < 0) {
        enum ioflw_status result = ioflw_system_status();

        (void) close(descriptors[0]);
        (void) close(descriptors[1]);
        descriptors[0] = -1;
        descriptors[1] = -1;
        return result;
    }
    return IOFLW_OK;
}
#endif

enum ioflw_status ioflw_pipe_open(struct ioflw_file *read_end, struct ioflw_file *write_end, unsigned int flags) {
    if (read_end == NULL || write_end == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    file_mark_closed(read_end);
    file_mark_closed(write_end);
    if ((flags & ~IOFLW_OPEN_NONBLOCK) != 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        void *reader = NULL;
        void *writer = NULL;

        if (CreatePipe(&reader, &writer, NULL, 0) == 0) {
            return ioflw_system_status();
        }
        read_end->native = handle_to_native(reader);
        read_end->kind = IOFLW_FILE_KIND_PIPE;
        read_end->flags = flags | IOFLW_OPEN_READ;
        read_end->is_standard = 0;
        write_end->native = handle_to_native(writer);
        write_end->kind = IOFLW_FILE_KIND_PIPE;
        write_end->flags = flags | IOFLW_OPEN_WRITE;
        write_end->is_standard = 0;
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    {
        int               descriptors[2];
        enum ioflw_status status;

        status = open_pipe_cloexec(descriptors);
        if (status != IOFLW_OK) {
            return status;
        }
        if ((flags & IOFLW_OPEN_NONBLOCK) != 0) {
            int read_flags = fcntl(descriptors[0], IOFLW_F_GETFL);
            int write_flags = fcntl(descriptors[1], IOFLW_F_GETFL);

            if (read_flags < 0 || write_flags < 0 ||
                fcntl(descriptors[0], IOFLW_F_SETFL, read_flags | IOFLW_O_NONBLOCK) < 0 ||
                fcntl(descriptors[1], IOFLW_F_SETFL, write_flags | IOFLW_O_NONBLOCK) < 0) {
                enum ioflw_status result = ioflw_system_status();

                (void) close(descriptors[0]);
                (void) close(descriptors[1]);
                return result;
            }
        }
        read_end->native = (long long) descriptors[0];
        read_end->kind = IOFLW_FILE_KIND_PIPE;
        read_end->flags = flags | IOFLW_OPEN_READ;
        read_end->is_standard = 0;
        write_end->native = (long long) descriptors[1];
        write_end->kind = IOFLW_FILE_KIND_PIPE;
        write_end->flags = flags | IOFLW_OPEN_WRITE;
        write_end->is_standard = 0;
        return IOFLW_OK;
    }
#else
    return IOFLW_UNSUPPORTED;
#endif
}

#if IOFLW_OS_WINDOWS
static enum ioflw_status wide_append_byte(unsigned short *buffer, size_t capacity, size_t *position,
                                          unsigned short value) {
    if (*position + 1u >= capacity) {
        return IOFLW_OVERFLOW;
    }
    buffer[(*position)++] = value;
    return IOFLW_OK;
}

static enum ioflw_status wide_append_text(unsigned short *buffer, size_t capacity, size_t *position, const char *text,
                                          size_t length) {
    size_t index = 0;

    while (index < length) {
        unsigned char first = (unsigned char) text[index];
        unsigned int  code_point;
        size_t        consumed;

        if (first < 0x80u) {
            code_point = first;
            consumed = 1;
        } else if (first >= 0xC2u && first <= 0xDFu) {
            if (length - index < 2u || ((unsigned char) text[index + 1] & 0xC0u) != 0x80u) {
                return IOFLW_INVALID_ARGUMENT;
            }
            code_point = ((unsigned int) (first & 0x1Fu) << 6) |
                         (unsigned int) ((unsigned char) text[index + 1] & 0x3Fu);
            consumed = 2;
        } else if (first >= 0xE0u && first <= 0xEFu) {
            unsigned char second;
            unsigned char third;

            if (length - index < 3u) {
                return IOFLW_INVALID_ARGUMENT;
            }
            second = (unsigned char) text[index + 1];
            third = (unsigned char) text[index + 2];
            if ((second & 0xC0u) != 0x80u || (third & 0xC0u) != 0x80u) {
                return IOFLW_INVALID_ARGUMENT;
            }
            code_point = ((unsigned int) (first & 0x0Fu) << 12) | ((unsigned int) (second & 0x3Fu) << 6) |
                         (unsigned int) (third & 0x3Fu);
            consumed = 3;
            if (code_point < 0x800u || (code_point >= 0xD800u && code_point <= 0xDFFFu)) {
                return IOFLW_INVALID_ARGUMENT;
            }
        } else if (first >= 0xF0u && first <= 0xF4u) {
            unsigned char second;
            unsigned char third;
            unsigned char fourth;

            if (length - index < 4u) {
                return IOFLW_INVALID_ARGUMENT;
            }
            second = (unsigned char) text[index + 1];
            third = (unsigned char) text[index + 2];
            fourth = (unsigned char) text[index + 3];
            if ((second & 0xC0u) != 0x80u || (third & 0xC0u) != 0x80u || (fourth & 0xC0u) != 0x80u) {
                return IOFLW_INVALID_ARGUMENT;
            }
            code_point = ((unsigned int) (first & 0x07u) << 18) | ((unsigned int) (second & 0x3Fu) << 12) |
                         ((unsigned int) (third & 0x3Fu) << 6) | (unsigned int) (fourth & 0x3Fu);
            consumed = 4;
            if (code_point < 0x10000u || code_point > 0x10FFFFu) {
                return IOFLW_INVALID_ARGUMENT;
            }
        } else {
            return IOFLW_INVALID_ARGUMENT;
        }
        if (code_point <= 0xFFFFu) {
            enum ioflw_status result = wide_append_byte(buffer, capacity, position, (unsigned short) code_point);

            if (result != IOFLW_OK) {
                return result;
            }
        } else {
            unsigned int      adjusted = code_point - 0x10000u;
            enum ioflw_status result =
                    wide_append_byte(buffer, capacity, position, (unsigned short) (0xD800u + (adjusted >> 10)));

            if (result != IOFLW_OK) {
                return result;
            }
            result = wide_append_byte(buffer, capacity, position, (unsigned short) (0xDC00u + (adjusted & 0x3FFu)));
            if (result != IOFLW_OK) {
                return result;
            }
        }
        index += consumed;
    }
    return IOFLW_OK;
}

static enum ioflw_status wide_append_quoted(unsigned short *buffer, size_t capacity, size_t *position,
                                            const char *argument) {
    size_t index = 0;
    int    needs_quotes = argument[0] == '\0';

    while (argument[index] != '\0') {
        if (argument[index] == ' ' || argument[index] == '\t' || argument[index] == '"') {
            needs_quotes = 1;
        }
        index++;
    }
    if (!needs_quotes) {
        return wide_append_text(buffer, capacity, position, argument, index);
    }
    {
        enum ioflw_status result = wide_append_byte(buffer, capacity, position, '"');

        if (result != IOFLW_OK) {
            return result;
        }
        index = 0;
        while (argument[index] != '\0') {
            size_t backslashes = 0;

            while (argument[index] == '\\') {
                backslashes++;
                index++;
            }
            if (argument[index] == '"' || argument[index] == '\0') {
                size_t count = backslashes * 2u + (argument[index] == '"' ? 1u : 0u);
                size_t k;

                for (k = 0; k < count; k++) {
                    result = wide_append_byte(buffer, capacity, position, '\\');
                    if (result != IOFLW_OK) {
                        return result;
                    }
                }
                if (argument[index] == '"') {
                    result = wide_append_byte(buffer, capacity, position, '"');
                    if (result != IOFLW_OK) {
                        return result;
                    }
                    index++;
                }
            } else {
                size_t k;
                size_t start;

                for (k = 0; k < backslashes; k++) {
                    result = wide_append_byte(buffer, capacity, position, '\\');
                    if (result != IOFLW_OK) {
                        return result;
                    }
                }
                start = index;
                while (argument[index] != '\0' && argument[index] != '\\' && argument[index] != '"') {
                    index++;
                }
                result = wide_append_text(buffer, capacity, position, argument + start, index - start);
                if (result != IOFLW_OK) {
                    return result;
                }
            }
        }
        return wide_append_byte(buffer, capacity, position, '"');
    }
}

static enum ioflw_status duplicate_standard_handle(unsigned long which, void **duplicate_out) {
    void *source = GetStdHandle(which);
    void *duplicate = NULL;

    *duplicate_out = NULL;
    if (source == NULL || source == IOFLW_INVALID_HANDLE) {
        return IOFLW_OK;
    }
    if (DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), &duplicate, 0, 1,
                        IOFLW_DUPLICATE_SAME_ACCESS) == 0) {
        return ioflw_system_status();
    }
    *duplicate_out = duplicate;
    return IOFLW_OK;
}
#endif

static enum ioflw_status process_close_endpoints(struct ioflw_process *process) {
    enum ioflw_status first_error = IOFLW_OK;
    enum ioflw_status result;

    if (process->input.kind != IOFLW_FILE_KIND_CLOSED) {
        result = ioflw_close(&process->input);
        if (first_error == IOFLW_OK && result != IOFLW_OK) {
            first_error = result;
        }
    }
    if (process->output.kind != IOFLW_FILE_KIND_CLOSED) {
        result = ioflw_close(&process->output);
        if (first_error == IOFLW_OK && result != IOFLW_OK) {
            first_error = result;
        }
    }
    if (process->error.kind != IOFLW_FILE_KIND_CLOSED) {
        result = ioflw_close(&process->error);
        if (first_error == IOFLW_OK && result != IOFLW_OK) {
            first_error = result;
        }
    }
    return first_error;
}

static void process_mark_closed(struct ioflw_process *process) {
    process->process_handle = -1;
    process->process_id = -1;
    file_mark_closed(&process->input);
    file_mark_closed(&process->output);
    file_mark_closed(&process->error);
    process->state = IOFLW_PROCESS_STATE_CLOSED;
    process->reserved = 0;
}

enum ioflw_status ioflw_process_spawn(const struct ioflw_process_options *options, struct ioflw_process *process) {
    if (options == NULL || process == NULL || options->program == NULL || options->program[0] == '\0') {
        return IOFLW_INVALID_ARGUMENT;
    }
    process_mark_closed(process);
#if IOFLW_OS_WINDOWS
    {
        unsigned short                program_wide[IOFLW_WIDE_PATH_CAPACITY];
        unsigned short                cwd_wide[IOFLW_WIDE_PATH_CAPACITY];
        unsigned short                command[IOFLW_WIDE_COMMAND_CAPACITY];
        size_t                        program_length = 0;
        size_t                        cwd_length = 0;
        size_t                        command_length = 0;
        void                         *stdin_read = NULL;
        void                         *stdin_write = NULL;
        void                         *stdout_read = NULL;
        void                         *stdout_write = NULL;
        void                         *stderr_read = NULL;
        void                         *stderr_write = NULL;
        void                         *stdin_duplicate = NULL;
        void                         *stdout_duplicate = NULL;
        void                         *stderr_duplicate = NULL;
        struct ioflw_win_startup_info startup;
        struct ioflw_win_process_info info;
        enum ioflw_status             result;
        int                           inherit_handles = 0;
        int                           options_uses_cwd = 1;
        unsigned long                 creation_flags = 0;

        result = ioflw_utf8_to_wide(options->program, program_wide, IOFLW_WIDE_PATH_CAPACITY, &program_length);
        if (result != IOFLW_OK) {
            return result == IOFLW_OVERFLOW ? IOFLW_NAME_TOO_LONG : result;
        }
        (void) program_length;
        if (options->working_directory != NULL && options->working_directory[0] != '\0') {
            result = ioflw_utf8_to_wide(options->working_directory, cwd_wide, IOFLW_WIDE_PATH_CAPACITY, &cwd_length);
            if (result != IOFLW_OK) {
                return result == IOFLW_OVERFLOW ? IOFLW_NAME_TOO_LONG : result;
            }
            (void) cwd_length;
        } else {
            cwd_wide[0] = 0;
            options_uses_cwd = 0;
        }
        if (options->arguments != NULL && options->arguments[0] != NULL) {
            size_t argument_index = 0;

            while (options->arguments[argument_index] != NULL) {
                if (argument_index != 0) {
                    result = wide_append_byte(command, IOFLW_WIDE_COMMAND_CAPACITY, &command_length, ' ');
                    if (result != IOFLW_OK) {
                        return result == IOFLW_OVERFLOW ? IOFLW_NAME_TOO_LONG : result;
                    }
                }
                result = wide_append_quoted(command, IOFLW_WIDE_COMMAND_CAPACITY, &command_length,
                                            options->arguments[argument_index]);
                if (result != IOFLW_OK) {
                    return result == IOFLW_OVERFLOW ? IOFLW_NAME_TOO_LONG : result;
                }
                argument_index++;
            }
        } else {
            result = wide_append_quoted(command, IOFLW_WIDE_COMMAND_CAPACITY, &command_length, options->program);
            if (result != IOFLW_OK) {
                return result == IOFLW_OVERFLOW ? IOFLW_NAME_TOO_LONG : result;
            }
        }
        command[command_length] = 0;
        if (options->capture_stdin != 0) {
            if (CreatePipe(&stdin_read, &stdin_write, NULL, 0) == 0) {
                return ioflw_system_status();
            }
            if (SetHandleInformation(stdin_write, IOFLW_HANDLE_FLAG_INHERIT, 0) == 0 ||
                SetHandleInformation(stdin_read, IOFLW_HANDLE_FLAG_INHERIT, IOFLW_HANDLE_FLAG_INHERIT) == 0) {
                result = ioflw_system_status();
                (void) CloseHandle(stdin_read);
                (void) CloseHandle(stdin_write);
                return result;
            }
            inherit_handles = 1;
        }
        if (options->capture_stdout != 0) {
            if (CreatePipe(&stdout_read, &stdout_write, NULL, 0) == 0) {
                result = ioflw_system_status();
                if (stdin_read != NULL) {
                    (void) CloseHandle(stdin_read);
                    (void) CloseHandle(stdin_write);
                }
                return result;
            }
            if (SetHandleInformation(stdout_read, IOFLW_HANDLE_FLAG_INHERIT, 0) == 0 ||
                SetHandleInformation(stdout_write, IOFLW_HANDLE_FLAG_INHERIT, IOFLW_HANDLE_FLAG_INHERIT) == 0) {
                result = ioflw_system_status();
                (void) CloseHandle(stdout_read);
                (void) CloseHandle(stdout_write);
                if (stdin_read != NULL) {
                    (void) CloseHandle(stdin_read);
                    (void) CloseHandle(stdin_write);
                }
                return result;
            }
            inherit_handles = 1;
        }
        if (options->capture_stderr != 0) {
            if (CreatePipe(&stderr_read, &stderr_write, NULL, 0) == 0) {
                result = ioflw_system_status();
                if (stdin_read != NULL) {
                    (void) CloseHandle(stdin_read);
                    (void) CloseHandle(stdin_write);
                }
                if (stdout_read != NULL) {
                    (void) CloseHandle(stdout_read);
                    (void) CloseHandle(stdout_write);
                }
                return result;
            }
            if (SetHandleInformation(stderr_read, IOFLW_HANDLE_FLAG_INHERIT, 0) == 0 ||
                SetHandleInformation(stderr_write, IOFLW_HANDLE_FLAG_INHERIT, IOFLW_HANDLE_FLAG_INHERIT) == 0) {
                result = ioflw_system_status();
                (void) CloseHandle(stderr_read);
                (void) CloseHandle(stderr_write);
                if (stdin_read != NULL) {
                    (void) CloseHandle(stdin_read);
                    (void) CloseHandle(stdin_write);
                }
                if (stdout_read != NULL) {
                    (void) CloseHandle(stdout_read);
                    (void) CloseHandle(stdout_write);
                }
                return result;
            }
            inherit_handles = 1;
        }
        ioflw_memory_zero(&startup, sizeof(startup));
        startup.cb = (unsigned long) sizeof(startup);
        if (inherit_handles != 0) {
            startup.flags = IOFLW_STARTF_USESTDHANDLES;
            result = IOFLW_OK;
            if (options->capture_stdin == 0) {
                result = duplicate_standard_handle(IOFLW_STANDARD_INPUT_HANDLE, &stdin_duplicate);
            }
            if (result == IOFLW_OK && options->capture_stdout == 0) {
                result = duplicate_standard_handle(IOFLW_STANDARD_OUTPUT_HANDLE, &stdout_duplicate);
            }
            if (result == IOFLW_OK && options->capture_stderr == 0) {
                result = duplicate_standard_handle(IOFLW_STANDARD_ERROR_HANDLE, &stderr_duplicate);
            }
            if (result != IOFLW_OK) {
                if (stdin_duplicate != NULL) {
                    (void) CloseHandle(stdin_duplicate);
                }
                if (stdout_duplicate != NULL) {
                    (void) CloseHandle(stdout_duplicate);
                }
                if (stderr_duplicate != NULL) {
                    (void) CloseHandle(stderr_duplicate);
                }
                if (stdin_read != NULL) {
                    (void) CloseHandle(stdin_read);
                    (void) CloseHandle(stdin_write);
                }
                if (stdout_read != NULL) {
                    (void) CloseHandle(stdout_read);
                    (void) CloseHandle(stdout_write);
                }
                if (stderr_read != NULL) {
                    (void) CloseHandle(stderr_read);
                    (void) CloseHandle(stderr_write);
                }
                return result;
            }
            startup.standard_input =
                    options->capture_stdin != 0
                            ? stdin_read
                            : (stdin_duplicate != NULL ? stdin_duplicate : GetStdHandle(IOFLW_STANDARD_INPUT_HANDLE));
            startup.standard_output = options->capture_stdout != 0
                                              ? stdout_write
                                              : (stdout_duplicate != NULL ? stdout_duplicate
                                                                          : GetStdHandle(IOFLW_STANDARD_OUTPUT_HANDLE));
            startup.standard_error =
                    options->capture_stderr != 0
                            ? stderr_write
                            : (stderr_duplicate != NULL ? stderr_duplicate : GetStdHandle(IOFLW_STANDARD_ERROR_HANDLE));
        }
        ioflw_memory_zero(&info, sizeof(info));
        creation_flags = 0;
        if (CreateProcessW(program_wide, command, NULL, NULL, inherit_handles ? 1 : 0, creation_flags, NULL,
                           options_uses_cwd != 0 ? cwd_wide : NULL, &startup, &info) == 0) {
            result = ioflw_system_status();
            if (stdin_duplicate != NULL) {
                (void) CloseHandle(stdin_duplicate);
            }
            if (stdout_duplicate != NULL) {
                (void) CloseHandle(stdout_duplicate);
            }
            if (stderr_duplicate != NULL) {
                (void) CloseHandle(stderr_duplicate);
            }
            if (stdin_read != NULL) {
                (void) CloseHandle(stdin_read);
                (void) CloseHandle(stdin_write);
            }
            if (stdout_read != NULL) {
                (void) CloseHandle(stdout_read);
                (void) CloseHandle(stdout_write);
            }
            if (stderr_read != NULL) {
                (void) CloseHandle(stderr_read);
                (void) CloseHandle(stderr_write);
            }
            return result;
        }
        (void) CloseHandle(info.thread);
        if (stdin_duplicate != NULL) {
            (void) CloseHandle(stdin_duplicate);
        }
        if (stdout_duplicate != NULL) {
            (void) CloseHandle(stdout_duplicate);
        }
        if (stderr_duplicate != NULL) {
            (void) CloseHandle(stderr_duplicate);
        }
        if (stdin_read != NULL) {
            (void) CloseHandle(stdin_read);
        }
        if (stdout_write != NULL) {
            (void) CloseHandle(stdout_write);
        }
        if (stderr_write != NULL) {
            (void) CloseHandle(stderr_write);
        }
        process->process_handle = handle_to_native(info.process);
        process->process_id = (long long) info.process_id;
        process->state = IOFLW_PROCESS_STATE_RUNNING;
        if (stdin_write != NULL) {
            process->input.native = handle_to_native(stdin_write);
            process->input.kind = IOFLW_FILE_KIND_PIPE;
            process->input.flags = IOFLW_OPEN_WRITE;
            process->input.is_standard = 0;
            process->input.reserved = 0;
        }
        if (stdout_read != NULL) {
            process->output.native = handle_to_native(stdout_read);
            process->output.kind = IOFLW_FILE_KIND_PIPE;
            process->output.flags = IOFLW_OPEN_READ;
            process->output.is_standard = 0;
            process->output.reserved = 0;
        }
        if (stderr_read != NULL) {
            process->error.native = handle_to_native(stderr_read);
            process->error.kind = IOFLW_FILE_KIND_PIPE;
            process->error.flags = IOFLW_OPEN_READ;
            process->error.is_standard = 0;
            process->error.reserved = 0;
        }
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    {
        int stdin_descriptors[2] = {-1, -1};
        int stdout_descriptors[2] = {-1, -1};
        int stderr_descriptors[2] = {-1, -1};
        int process_id;
        int child_error = 0;

        if (options->capture_stdin != 0) {
            enum ioflw_status pipe_status = open_pipe_cloexec(stdin_descriptors);

            if (pipe_status != IOFLW_OK) {
                return pipe_status;
            }
        }
        if (options->capture_stdout != 0) {
            enum ioflw_status pipe_status = open_pipe_cloexec(stdout_descriptors);

            if (pipe_status != IOFLW_OK) {
                if (stdin_descriptors[0] >= 0) {
                    (void) close(stdin_descriptors[0]);
                    (void) close(stdin_descriptors[1]);
                }
                return pipe_status;
            }
        }
        if (options->capture_stderr != 0) {
            enum ioflw_status pipe_status = open_pipe_cloexec(stderr_descriptors);

            if (pipe_status != IOFLW_OK) {
                if (stdin_descriptors[0] >= 0) {
                    (void) close(stdin_descriptors[0]);
                    (void) close(stdin_descriptors[1]);
                }
                if (stdout_descriptors[0] >= 0) {
                    (void) close(stdout_descriptors[0]);
                    (void) close(stdout_descriptors[1]);
                }
                return pipe_status;
            }
        }
        process_id = fork();
        if (process_id < 0) {
            enum ioflw_status result = ioflw_system_status();

            if (stdin_descriptors[0] >= 0) {
                (void) close(stdin_descriptors[0]);
                (void) close(stdin_descriptors[1]);
            }
            if (stdout_descriptors[0] >= 0) {
                (void) close(stdout_descriptors[0]);
                (void) close(stdout_descriptors[1]);
            }
            if (stderr_descriptors[0] >= 0) {
                (void) close(stderr_descriptors[0]);
                (void) close(stderr_descriptors[1]);
            }
            return result;
        }
        if (process_id == 0) {
            int   *descriptor_slots[6];
            size_t slot;

            descriptor_slots[0] = &stdin_descriptors[0];
            descriptor_slots[1] = &stdin_descriptors[1];
            descriptor_slots[2] = &stdout_descriptors[0];
            descriptor_slots[3] = &stdout_descriptors[1];
            descriptor_slots[4] = &stderr_descriptors[0];
            descriptor_slots[5] = &stderr_descriptors[1];
            for (slot = 0; slot < 6; slot++) {
                int descriptor = *descriptor_slots[slot];

                if (descriptor >= 0 && descriptor <= 2) {
                    int moved = fcntl(descriptor, IOFLW_F_DUPFD, 3);

                    if (moved < 0) {
                        child_error = 1;
                        break;
                    }
                    (void) close(descriptor);
                    *descriptor_slots[slot] = moved;
                }
            }
            if (!child_error && options->capture_stdin != 0 && dup2(stdin_descriptors[0], 0) < 0) {
                child_error = 1;
            }
            if (!child_error && options->capture_stdout != 0 && dup2(stdout_descriptors[1], 1) < 0) {
                child_error = 1;
            }
            if (!child_error && options->capture_stderr != 0 && dup2(stderr_descriptors[1], 2) < 0) {
                child_error = 1;
            }
            for (slot = 0; slot < 6; slot++) {
                if (*descriptor_slots[slot] >= 0) {
                    (void) close(*descriptor_slots[slot]);
                }
            }
            if (child_error || (options->working_directory != NULL && options->working_directory[0] != '\0' &&
                                chdir(options->working_directory) != 0)) {
                _exit(126);
            }
            if (options->arguments != NULL && options->arguments[0] != NULL) {
                execvp(options->program, options->arguments);
            } else {
                const char *const default_arguments[2] = {options->program, NULL};

                execvp(options->program, default_arguments);
            }
            _exit(127);
        }
        if (stdin_descriptors[1] >= 0) {
            (void) close(stdin_descriptors[0]);
            process->input.native = (long long) stdin_descriptors[1];
            process->input.kind = IOFLW_FILE_KIND_PIPE;
            process->input.flags = IOFLW_OPEN_WRITE;
            process->input.is_standard = 0;
        }
        if (stdout_descriptors[0] >= 0) {
            (void) close(stdout_descriptors[1]);
            process->output.native = (long long) stdout_descriptors[0];
            process->output.kind = IOFLW_FILE_KIND_PIPE;
            process->output.flags = IOFLW_OPEN_READ;
            process->output.is_standard = 0;
        }
        if (stderr_descriptors[0] >= 0) {
            (void) close(stderr_descriptors[1]);
            process->error.native = (long long) stderr_descriptors[0];
            process->error.kind = IOFLW_FILE_KIND_PIPE;
            process->error.flags = IOFLW_OPEN_READ;
            process->error.is_standard = 0;
        }
        process->process_handle = -1;
        process->process_id = (long long) process_id;
        process->state = IOFLW_PROCESS_STATE_RUNNING;
        return IOFLW_OK;
    }
#else
    (void) options;
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_process_wait(struct ioflw_process *process, long long timeout_ms, int *exited_out,
                                     unsigned int *exit_code_out, int *signaled_out) {
    if (process == NULL || exited_out == NULL || exit_code_out == NULL || signaled_out == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    *exited_out = 0;
    *exit_code_out = 0;
    *signaled_out = 0;
    if (process->state != IOFLW_PROCESS_STATE_RUNNING) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned long wait_time = timeout_ms < 0
                                          ? IOFLW_INFINITE
                                          : (timeout_ms > 0xFFFFFFFEll ? 0xFFFFFFFEul : (unsigned long) timeout_ms);
        unsigned long wait_result = WaitForSingleObject((void *) (intptr_t) process->process_handle, wait_time);

        if (wait_result == IOFLW_WAIT_TIMEOUT) {
            return IOFLW_TIMED_OUT;
        }
        if (wait_result == IOFLW_WAIT_FAILED) {
            return ioflw_system_status();
        }
        if (wait_result != IOFLW_WAIT_OBJECT_0) {
            return IOFLW_IO_ERROR;
        }
        {
            unsigned long code = 0;

            if (GetExitCodeProcess((void *) (intptr_t) process->process_handle, &code) == 0) {
                return ioflw_system_status();
            }
            process->state = IOFLW_PROCESS_STATE_REAPED;
            *exited_out = 1;
            *exit_code_out = (unsigned int) code;
            *signaled_out = 0;
            return IOFLW_OK;
        }
    }
#elif IOFLW_OS_POSIX
    {
        long long iterations = timeout_ms;
        int       status = 0;
        int       waited;

        if (timeout_ms < 0) {
            waited = waitpid((int) process->process_id, &status, 0);
            if (waited < 0) {
                return ioflw_system_status();
            }
        } else {
            if (iterations > 0) {
                for (;;) {
                    waited = waitpid((int) process->process_id, &status, IOFLW_WNOHANG);
                    if (waited < 0) {
                        return ioflw_system_status();
                    }
                    if (waited != 0) {
                        break;
                    }
                    if (iterations == 0) {
                        return IOFLW_TIMED_OUT;
                    }
                    delay_one_millisecond();
                    iterations--;
                }
            } else {
                waited = waitpid((int) process->process_id, &status, IOFLW_WNOHANG);
                if (waited < 0) {
                    return ioflw_system_status();
                }
                if (waited == 0) {
                    return IOFLW_TIMED_OUT;
                }
            }
        }
        if ((status & 0x7F) != 0) {
            *signaled_out = 1;
            *exit_code_out = (unsigned int) (status & 0x7F);
        } else {
            *signaled_out = 0;
            *exit_code_out = (unsigned int) ((status >> 8) & 0xFF);
        }
        *exited_out = 1;
        process->state = IOFLW_PROCESS_STATE_REAPED;
        return IOFLW_OK;
    }
#else
    (void) timeout_ms;
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_process_kill(struct ioflw_process *process, int force) {
    if (process == NULL || process->state != IOFLW_PROCESS_STATE_RUNNING) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    (void) force;
    if (TerminateProcess((void *) (intptr_t) process->process_handle, 1ul) == 0) {
        return ioflw_system_status();
    }
    return IOFLW_OK;
#elif IOFLW_OS_POSIX
    if (kill((int) process->process_id, force != 0 ? IOFLW_SIGKILL : IOFLW_SIGTERM) != 0) {
        return ioflw_system_status();
    }
    return IOFLW_OK;
#else
    (void) force;
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_process_close(struct ioflw_process *process) {
    enum ioflw_status result;

    if (process == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    result = process_close_endpoints(process);
#if IOFLW_OS_WINDOWS
    if (process->process_handle > -1) {
        if (CloseHandle((void *) (intptr_t) process->process_handle) == 0 && result == IOFLW_OK) {
            result = ioflw_system_status();
        }
    }
#endif
    process_mark_closed(process);
    return result;
}
