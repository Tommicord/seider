/* SPDX-License-Identifier: Apache-2.0 */

#ifndef __SEIDER_IOFLW_H__
#define __SEIDER_IOFLW_H__

#ifndef __SEIDER_SIZE_T_DEFINED__
#    define __SEIDER_SIZE_T_DEFINED__
typedef __SIZE_TYPE__ size_t;
#endif

#ifndef __SEIDER_VA_LIST_DEFINED__
#    define __SEIDER_VA_LIST_DEFINED__
typedef __builtin_va_list va_list;
#endif

/* Status codes returned by every ioflw operation. Negative values are
 * failures, zero is success, and positive values are non-fatal stream states
 * that callers must handle explicitly. */
enum ioflw_status {
    IOFLW_OK = 0,
    IOFLW_EOF = 1,
    IOFLW_WOULD_BLOCK = 2,
    IOFLW_INVALID_ARGUMENT = -1,
    IOFLW_NOT_FOUND = -2,
    IOFLW_ACCESS_DENIED = -3,
    IOFLW_ALREADY_EXISTS = -4,
    IOFLW_NOT_DIRECTORY = -5,
    IOFLW_IS_DIRECTORY = -6,
    IOFLW_NOT_EMPTY = -7,
    IOFLW_BAD_DESCRIPTOR = -8,
    IOFLW_BROKEN_PIPE = -9,
    IOFLW_INTERRUPTED = -10,
    IOFLW_TIMED_OUT = -11,
    IOFLW_UNSUPPORTED = -12,
    IOFLW_NAME_TOO_LONG = -13,
    IOFLW_NO_SPACE = -14,
    IOFLW_TOO_MANY_OPEN = -15,
    IOFLW_OVERFLOW = -16,
    IOFLW_IO_ERROR = -17
};

/* Open flags for ioflw_open and ioflw_stream_open. Read and write may be
 * combined; rejecting a combination is reported by the open call. */
#define IOFLW_OPEN_READ 0x0001u
#define IOFLW_OPEN_WRITE 0x0002u
#define IOFLW_OPEN_CREATE 0x0004u
#define IOFLW_OPEN_TRUNCATE 0x0008u
#define IOFLW_OPEN_APPEND 0x0010u
#define IOFLW_OPEN_EXCLUSIVE 0x0020u
#define IOFLW_OPEN_NONBLOCK 0x0040u
#define IOFLW_OPEN_DIRECTORY 0x0080u

#define IOFLW_SEEK_SET 0u
#define IOFLW_SEEK_CURRENT 1u
#define IOFLW_SEEK_END 2u

#define IOFLW_BUFFERING_NONE 0u
#define IOFLW_BUFFERING_LINE 1u
#define IOFLW_BUFFERING_FULL 2u

#define IOFLW_STANDARD_INPUT 0u
#define IOFLW_STANDARD_OUTPUT 1u
#define IOFLW_STANDARD_ERROR 2u

#define IOFLW_KIND_UNKNOWN 0u
#define IOFLW_KIND_FILE 1u
#define IOFLW_KIND_DIRECTORY 2u
#define IOFLW_KIND_SYMLINK 3u
#define IOFLW_KIND_OTHER 4u

#define IOFLW_PERMISSION_READ 0x01u
#define IOFLW_PERMISSION_WRITE 0x02u
#define IOFLW_PERMISSION_EXECUTE 0x04u

#define IOFLW_EVENT_READ 0x01u
#define IOFLW_EVENT_WRITE 0x02u
#define IOFLW_EVENT_ERROR 0x04u
#define IOFLW_EVENT_HANGUP 0x08u

#define IOFLW_ASYNC_READ 1u
#define IOFLW_ASYNC_WRITE 2u

/* Raw operating-system handle wrapper. Callers own the storage and must treat
 * the fields as opaque. native is placeholder storage for a Windows handle or
 * POSIX descriptor; kind is zero when the wrapper is not open. */
struct ioflw_file {
    long long    native;
    unsigned int kind;
    unsigned int flags;
    unsigned int is_standard;
    unsigned int reserved;
};

/* Caller-owned buffered stream state. buffer must stay valid until the stream
 * is closed; capacity is the size of buffer in bytes. */
struct ioflw_stream {
    struct ioflw_file file;
    unsigned char    *buffer;
    size_t            capacity;
    size_t            read_position;
    size_t            read_length;
    size_t            write_length;
    int               unget_character;
    unsigned int      buffering;
    unsigned int      owns_file;
    enum ioflw_status last_status;
    unsigned int      reserved;
};

/* Caller-owned directory iteration state. The buffer supplied to
 * ioflw_directory_open stores the platform directory-entry batch; it must stay
 * valid until ioflw_directory_close. */
struct ioflw_directory {
    long long    native;
    void        *buffer;
    size_t       capacity;
    size_t       position;
    size_t       used;
    size_t       first_name_length;
    unsigned int kind;
    unsigned int state;
    unsigned int first_kind;
    unsigned int reserved;
};

struct ioflw_path_info {
    unsigned int       kind;
    unsigned int       permissions;
    unsigned long long size;
    unsigned int       reserved;
};

struct ioflw_poll_item {
    struct ioflw_file *file;
    unsigned int       events;
    unsigned int       revents;
};

enum ioflw_async_state { IOFLW_ASYNC_IDLE = 0, IOFLW_ASYNC_PENDING = 1, IOFLW_ASYNC_DONE = 2, IOFLW_ASYNC_FAILED = 3 };

/* Caller-owned asynchronous request completed by ioflw_async_poll. The buffer
 * for a read request must remain writable and the buffer for a write request
 * must remain readable until the request reaches DONE or FAILED. */
struct ioflw_async_request {
    struct ioflw_file     *file;
    unsigned int           operation;
    void                  *buffer;
    size_t                 length;
    size_t                 transferred;
    enum ioflw_async_state state;
    enum ioflw_status      status;
    unsigned long long     reserved[8];
};

struct ioflw_process_options {
    const char *program;
    /* NULL-terminated argument vector including argv[0]. When NULL the child
     * receives argv[0] set to program and no further arguments. */
    const char *const *arguments;
    const char        *working_directory;
    int                capture_stdin;
    int                capture_stdout;
    int                capture_stderr;
    unsigned int       reserved;
};

struct ioflw_process {
    long long         process_handle;
    long long         process_id;
    struct ioflw_file input;
    struct ioflw_file output;
    struct ioflw_file error;
    unsigned int      state;
    unsigned int      reserved;
};

/* Returns a static lowercase name for a status value. */
const char *ioflw_status_name(enum ioflw_status status);

/* Raw file operations. All functions validate their arguments and never
 * silently truncate. Byte counts are written through out-parameters only on a
 * successful status; on failure they are set to zero when non-null. */
enum ioflw_status ioflw_open(const char *path, unsigned int flags, struct ioflw_file *file);
enum ioflw_status ioflw_open_standard(unsigned int which, struct ioflw_file *file);
enum ioflw_status ioflw_close(struct ioflw_file *file);
enum ioflw_status ioflw_read(struct ioflw_file *file, void *buffer, size_t capacity, size_t *read_out);
enum ioflw_status ioflw_write(struct ioflw_file *file, const void *buffer, size_t length, size_t *written_out);
enum ioflw_status ioflw_seek(struct ioflw_file *file, long long offset, unsigned int whence, long long *position_out);
enum ioflw_status ioflw_tell(struct ioflw_file *file, long long *position_out);
enum ioflw_status ioflw_truncate(struct ioflw_file *file, long long size);
enum ioflw_status ioflw_sync(struct ioflw_file *file);
enum ioflw_status ioflw_set_nonblocking(struct ioflw_file *file, int enable);

/* Readiness polling and caller-owned asynchronous requests. timeout_ms is
 * negative for an infinite wait. revents receives a combination of
 * IOFLW_EVENT_* bits. ioflw_poll returns OK even when no item became ready. */
enum ioflw_status ioflw_poll(struct ioflw_poll_item *items, size_t count, long long timeout_ms, size_t *ready_out);
enum ioflw_status ioflw_async_submit(struct ioflw_async_request *request);
enum ioflw_status ioflw_async_poll(struct ioflw_async_request *requests, size_t count, long long timeout_ms,
                                   size_t *completed_out);

/* Pipes and child processes. A captured process endpoint is owned by the
 * parent and closed by ioflw_close or ioflw_process_close. */
enum ioflw_status ioflw_pipe_open(struct ioflw_file *read_end, struct ioflw_file *write_end, unsigned int flags);
enum ioflw_status ioflw_process_spawn(const struct ioflw_process_options *options, struct ioflw_process *process);
enum ioflw_status ioflw_process_wait(struct ioflw_process *process, long long timeout_ms, int *exited_out,
                                     unsigned int *exit_code_out, int *signaled_out);
enum ioflw_status ioflw_process_kill(struct ioflw_process *process, int force);
enum ioflw_status ioflw_process_close(struct ioflw_process *process);

/* Buffered streams built on raw files. Passing a NULL buffer or zero capacity
 * selects unbuffered operation. Buffering modes are ignored for unbuffered
 * streams. Stream reads return IOFLW_EOF with zero bytes when the input ends;
 * stream writes report success only when every byte was accepted. */
enum ioflw_status ioflw_stream_open(struct ioflw_stream *stream, const char *path, unsigned int flags, void *buffer,
                                    size_t capacity, unsigned int buffering);
enum ioflw_status ioflw_stream_open_standard(struct ioflw_stream *stream, unsigned int which, void *buffer,
                                             size_t capacity, unsigned int buffering);
enum ioflw_status ioflw_stream_close(struct ioflw_stream *stream);
enum ioflw_status ioflw_stream_read(struct ioflw_stream *stream, void *buffer, size_t capacity, size_t *read_out);
enum ioflw_status ioflw_stream_write(struct ioflw_stream *stream, const void *buffer, size_t length,
                                     size_t *written_out);
enum ioflw_status ioflw_stream_getc(struct ioflw_stream *stream, int *character_out);
enum ioflw_status ioflw_stream_putc(struct ioflw_stream *stream, int character);
enum ioflw_status ioflw_stream_ungetc(struct ioflw_stream *stream, int character);
enum ioflw_status ioflw_stream_puts(struct ioflw_stream *stream, const char *text);
enum ioflw_status ioflw_stream_gets(struct ioflw_stream *stream, char *buffer, size_t capacity, size_t *length_out);
enum ioflw_status ioflw_stream_flush(struct ioflw_stream *stream);
enum ioflw_status ioflw_stream_seek(struct ioflw_stream *stream, long long offset, unsigned int whence,
                                    long long *position_out);
enum ioflw_status ioflw_stream_tell(struct ioflw_stream *stream, long long *position_out);
enum ioflw_status ioflw_stream_printf(struct ioflw_stream *stream, const char *format, ...);
enum ioflw_status ioflw_stream_vprintf(struct ioflw_stream *stream, const char *format, va_list args);
int               ioflw_stream_eof(const struct ioflw_stream *stream);
int               ioflw_stream_error(const struct ioflw_stream *stream);
void              ioflw_stream_clear_error(struct ioflw_stream *stream);

/* File-system and path operations. Paths are UTF-8 on every platform. Buffer
 * outputs NUL-terminate on success and report IOFLW_OVERFLOW without writing
 * partial output when capacity is insufficient. */
enum ioflw_status ioflw_path_exists(const char *path, int *exists_out);
enum ioflw_status ioflw_path_info(const char *path, struct ioflw_path_info *info);
enum ioflw_status ioflw_mkdir(const char *path);
enum ioflw_status ioflw_rmdir(const char *path);
enum ioflw_status ioflw_unlink(const char *path);
enum ioflw_status ioflw_rename(const char *old_path, const char *new_path);
enum ioflw_status ioflw_curdir(char *output, size_t capacity, size_t *length_out);
enum ioflw_status ioflw_chdir(const char *path);
enum ioflw_status ioflw_opendir(struct ioflw_directory *directory, const char *path, void *buffer,
                                       size_t capacity);
enum ioflw_status ioflw_nextdir(struct ioflw_directory *directory, char *name, size_t capacity,
                                       size_t *length_out, unsigned int *kind_out);
enum ioflw_status ioflw_closedir(struct ioflw_directory *directory);
int               ioflw_path_is_absolute(const char *path);
enum ioflw_status ioflw_path_join(char *output, size_t capacity, size_t *length_out, const char *base,
                                  const char *name);
enum ioflw_status ioflw_path_parent(char *output, size_t capacity, size_t *length_out, const char *path);
enum ioflw_status ioflw_path_basename(char *output, size_t capacity, size_t *length_out, const char *path);

#endif /* __SEIDER_IOFLW_H__ */
