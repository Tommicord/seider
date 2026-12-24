/* SPDX-License-Identifier: Apache-2.0 */

#include <limits.h>
#include <stdarg.h>
#include <stddef.h>

#include <seider/ioflw.h>
#include <seider/sprintf.h>

#include "ioflw-internal.h"

static void stream_mark_closed(struct ioflw_stream *stream) {
    stream->file.native = -1;
    stream->file.kind = IOFLW_FILE_KIND_CLOSED;
    stream->file.flags = 0;
    stream->file.is_standard = 0;
    stream->file.reserved = 0;
    stream->buffer = NULL;
    stream->capacity = 0;
    stream->read_position = 0;
    stream->read_length = 0;
    stream->write_length = 0;
    stream->unget_character = -1;
    stream->buffering = IOFLW_BUFFERING_NONE;
    stream->owns_file = 0;
    stream->last_status = IOFLW_OK;
    stream->reserved = 0;
}

static int stream_is_open(const struct ioflw_stream *stream) {
    return stream != NULL && stream->file.kind != IOFLW_FILE_KIND_CLOSED;
}

static enum ioflw_status stream_record(struct ioflw_stream *stream, enum ioflw_status status) {
    stream->last_status = status;
    return status;
}

static enum ioflw_status stream_setup_buffering(struct ioflw_stream *stream, void *buffer, size_t capacity,
                                                unsigned int buffering) {
    if (buffering > IOFLW_BUFFERING_FULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (buffer == NULL || capacity == 0 || buffering == IOFLW_BUFFERING_NONE) {
        stream->buffer = NULL;
        stream->capacity = 0;
        stream->buffering = IOFLW_BUFFERING_NONE;
        return IOFLW_OK;
    }
    stream->buffer = (unsigned char *) buffer;
    stream->capacity = capacity;
    stream->buffering = buffering;
    return IOFLW_OK;
}

enum ioflw_status ioflw_stream_open(struct ioflw_stream *stream, const char *path, unsigned int flags, void *buffer,
                                    size_t capacity, unsigned int buffering) {
    enum ioflw_status status;

    if (stream == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    stream_mark_closed(stream);
    if (path == NULL || path[0] == '\0') {
        return IOFLW_INVALID_ARGUMENT;
    }
    status = stream_setup_buffering(stream, buffer, capacity, buffering);
    if (status != IOFLW_OK) {
        return status;
    }
    status = ioflw_open(path, flags, &stream->file);
    if (status != IOFLW_OK) {
        stream_mark_closed(stream);
        return status;
    }
    stream->owns_file = 1;
    stream->last_status = IOFLW_OK;
    return IOFLW_OK;
}

enum ioflw_status ioflw_stream_open_standard(struct ioflw_stream *stream, unsigned int which, void *buffer,
                                             size_t capacity, unsigned int buffering) {
    enum ioflw_status status;

    if (stream == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    stream_mark_closed(stream);
    status = stream_setup_buffering(stream, buffer, capacity, buffering);
    if (status != IOFLW_OK) {
        return status;
    }
    status = ioflw_open_standard(which, &stream->file);
    if (status != IOFLW_OK) {
        stream_mark_closed(stream);
        return status;
    }
    stream->owns_file = 1;
    stream->last_status = IOFLW_OK;
    return IOFLW_OK;
}

static enum ioflw_status stream_flush_write(struct ioflw_stream *stream) {
    while (stream->write_length > 0) {
        size_t            written = 0;
        enum ioflw_status status = ioflw_write(&stream->file, stream->buffer, stream->write_length, &written);

        if (written > 0) {
            if (written < stream->write_length) {
                ioflw_memory_copy(stream->buffer, stream->buffer + written, stream->write_length - written);
                stream->write_length -= written;
            } else {
                stream->write_length = 0;
            }
        }
        if (status != IOFLW_OK) {
            return status;
        }
        if (written == 0) {
            return IOFLW_IO_ERROR;
        }
    }
    return IOFLW_OK;
}

static enum ioflw_status stream_discard_read(struct ioflw_stream *stream) {
    size_t unread = 0;

    if (stream->read_length > stream->read_position) {
        unread += stream->read_length - stream->read_position;
    }
    if (stream->unget_character != -1) {
        unread++;
    }
    if (unread == 0) {
        stream->read_position = 0;
        stream->read_length = 0;
        return IOFLW_OK;
    }
    if (unread > (size_t) LLONG_MAX) {
        return IOFLW_OVERFLOW;
    }
    {
        long long         position = 0;
        enum ioflw_status status = ioflw_seek(&stream->file, -(long long) unread, IOFLW_SEEK_CURRENT, &position);

        if (status != IOFLW_OK) {
            return status;
        }
    }
    stream->read_position = 0;
    stream->read_length = 0;
    stream->unget_character = -1;
    return IOFLW_OK;
}

enum ioflw_status ioflw_stream_close(struct ioflw_stream *stream) {
    enum ioflw_status first_error = IOFLW_OK;
    enum ioflw_status status;

    if (stream == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (!stream_is_open(stream)) {
        return IOFLW_BAD_DESCRIPTOR;
    }
    status = stream_flush_write(stream);
    if (status != IOFLW_OK) {
        first_error = status;
    }
    if (stream->owns_file != 0) {
        status = ioflw_close(&stream->file);
        if (status != IOFLW_OK && first_error == IOFLW_OK) {
            first_error = status;
        }
    }
    stream_mark_closed(stream);
    return first_error;
}

enum ioflw_status ioflw_stream_read(struct ioflw_stream *stream, void *buffer, size_t capacity, size_t *read_out) {
    unsigned char *out = (unsigned char *) buffer;
    size_t         total = 0;

    if (read_out != NULL) {
        *read_out = 0;
    }
    if (!stream_is_open(stream) || read_out == NULL || (buffer == NULL && capacity != 0) ||
        (stream->file.flags & IOFLW_OPEN_READ) == 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (capacity == 0) {
        return IOFLW_OK;
    }
    if (stream->write_length > 0) {
        enum ioflw_status status = stream_flush_write(stream);

        if (status != IOFLW_OK) {
            return stream_record(stream, status);
        }
    }
    if (stream->unget_character != -1 && total < capacity) {
        out[total++] = (unsigned char) stream->unget_character;
        stream->unget_character = -1;
        if (total == capacity) {
            *read_out = total;
            return stream_record(stream, IOFLW_OK);
        }
    }
    if (stream->buffering != IOFLW_BUFFERING_NONE && stream->buffer != NULL) {
        while (total < capacity) {
            size_t available = stream->read_length - stream->read_position;

            if (available > 0) {
                size_t wanted = capacity - total;
                size_t copy = wanted < available ? wanted : available;

                ioflw_memory_copy(out + total, stream->buffer + stream->read_position, copy);
                stream->read_position += copy;
                total += copy;
                if (total == capacity) {
                    *read_out = total;
                    return stream_record(stream, IOFLW_OK);
                }
                continue;
            }
            {
                size_t            refilled = 0;
                enum ioflw_status status;

                stream->read_position = 0;
                stream->read_length = 0;
                status = ioflw_read(&stream->file, stream->buffer, stream->capacity, &refilled);
                if (status == IOFLW_OK) {
                    stream->read_length = refilled;
                    stream->read_position = 0;
                    continue;
                }
                if (status == IOFLW_EOF) {
                    *read_out = total;
                    if (total == 0) {
                        return stream_record(stream, IOFLW_EOF);
                    }
                    stream->last_status = IOFLW_EOF;
                    return IOFLW_OK;
                }
                if (status == IOFLW_WOULD_BLOCK && total > 0) {
                    *read_out = total;
                    stream->last_status = IOFLW_OK;
                    return IOFLW_OK;
                }
                *read_out = total;
                return stream_record(stream, status);
            }
        }
        *read_out = total;
        return stream_record(stream, IOFLW_OK);
    }
    {
        size_t            got = 0;
        enum ioflw_status status = ioflw_read(&stream->file, out + total, capacity - total, &got);

        if (status == IOFLW_OK) {
            total += got;
            *read_out = total;
            return stream_record(stream, IOFLW_OK);
        }
        *read_out = total;
        if (status == IOFLW_EOF) {
            if (total == 0) {
                return stream_record(stream, IOFLW_EOF);
            }
            stream->last_status = IOFLW_EOF;
            return IOFLW_OK;
        }
        if (status == IOFLW_WOULD_BLOCK && total > 0) {
            stream->last_status = IOFLW_OK;
            return IOFLW_OK;
        }
        return stream_record(stream, status);
    }
}

enum ioflw_status ioflw_stream_write(struct ioflw_stream *stream, const void *buffer, size_t length,
                                     size_t *written_out) {
    const unsigned char *input = (const unsigned char *) buffer;
    size_t               total = 0;

    if (written_out != NULL) {
        *written_out = 0;
    }
    if (!stream_is_open(stream) || written_out == NULL || (buffer == NULL && length != 0) ||
        (stream->file.flags & IOFLW_OPEN_WRITE) == 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (length == 0) {
        return IOFLW_OK;
    }
    if (stream->read_length > stream->read_position || stream->unget_character != -1) {
        enum ioflw_status status = stream_discard_read(stream);

        if (status != IOFLW_OK) {
            return stream_record(stream, status);
        }
    }
    if (stream->buffering != IOFLW_BUFFERING_NONE && stream->buffer != NULL) {
        while (total < length) {
            size_t            space = stream->capacity - stream->write_length;
            size_t            chunk;
            size_t            scan;
            int               saw_newline = 0;
            enum ioflw_status status;

            if (space == 0) {
                status = stream_flush_write(stream);
                if (status != IOFLW_OK) {
                    *written_out = total;
                    return stream_record(stream, status);
                }
                space = stream->capacity;
            }
            chunk = length - total < space ? length - total : space;
            if (stream->buffering == IOFLW_BUFFERING_LINE) {
                for (scan = 0; scan < chunk; scan++) {
                    if (input[total + scan] == '\n') {
                        saw_newline = 1;
                        break;
                    }
                }
            }
            ioflw_memory_copy(stream->buffer + stream->write_length, input + total, chunk);
            stream->write_length += chunk;
            total += chunk;
            if (saw_newline != 0) {
                status = stream_flush_write(stream);
                if (status != IOFLW_OK) {
                    *written_out = total;
                    return stream_record(stream, status);
                }
            }
        }
        *written_out = total;
        return stream_record(stream, IOFLW_OK);
    }
    while (total < length) {
        size_t            written = 0;
        enum ioflw_status status = ioflw_write(&stream->file, input + total, length - total, &written);

        if (written > 0) {
            total += written;
        }
        if (status != IOFLW_OK) {
            *written_out = total;
            return stream_record(stream, status);
        }
        if (written == 0) {
            *written_out = total;
            return stream_record(stream, IOFLW_IO_ERROR);
        }
    }
    *written_out = total;
    return stream_record(stream, IOFLW_OK);
}

enum ioflw_status ioflw_stream_getc(struct ioflw_stream *stream, int *character_out) {
    unsigned char     byte = 0;
    size_t            read = 0;
    enum ioflw_status status;

    if (character_out == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    status = ioflw_stream_read(stream, &byte, 1, &read);
    if (status != IOFLW_OK) {
        return status;
    }
    if (read != 1) {
        return stream_record(stream, IOFLW_EOF);
    }
    *character_out = (int) byte;
    return IOFLW_OK;
}

enum ioflw_status ioflw_stream_putc(struct ioflw_stream *stream, int character) {
    unsigned char     byte = (unsigned char) character;
    size_t            written = 0;
    enum ioflw_status status = ioflw_stream_write(stream, &byte, 1, &written);

    if (status != IOFLW_OK) {
        return status;
    }
    if (written != 1) {
        return stream_record(stream, IOFLW_IO_ERROR);
    }
    return IOFLW_OK;
}

enum ioflw_status ioflw_stream_ungetc(struct ioflw_stream *stream, int character) {
    if (!stream_is_open(stream) || (stream->file.flags & IOFLW_OPEN_READ) == 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (character == -1 || stream->unget_character != -1) {
        return stream_record(stream, IOFLW_INVALID_ARGUMENT);
    }
    if (stream->write_length > 0) {
        enum ioflw_status status = stream_flush_write(stream);

        if (status != IOFLW_OK) {
            return stream_record(stream, status);
        }
    }
    stream->unget_character = (int) (unsigned char) character;
    return stream_record(stream, IOFLW_OK);
}

enum ioflw_status ioflw_stream_puts(struct ioflw_stream *stream, const char *text) {
    size_t            length;
    size_t            written = 0;
    enum ioflw_status status;

    if (text == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    length = ioflw_cstring_length(text);
    status = ioflw_stream_write(stream, text, length, &written);
    if (status != IOFLW_OK) {
        return status;
    }
    return ioflw_stream_putc(stream, '\n');
}

enum ioflw_status ioflw_stream_gets(struct ioflw_stream *stream, char *buffer, size_t capacity, size_t *length_out) {
    size_t            total = 0;
    enum ioflw_status status = IOFLW_OK;

    if (length_out != NULL) {
        *length_out = 0;
    }
    if (!stream_is_open(stream) || buffer == NULL || capacity == 0 || length_out == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    while (total + 1 < capacity) {
        int character = 0;

        status = ioflw_stream_getc(stream, &character);
        if (status != IOFLW_OK) {
            break;
        }
        buffer[total++] = (char) character;
        if (character == '\n') {
            break;
        }
    }
    buffer[total] = '\0';
    *length_out = total;
    if (total > 0 && status == IOFLW_EOF) {
        stream->last_status = IOFLW_EOF;
        return IOFLW_OK;
    }
    if (total > 0 && status == IOFLW_WOULD_BLOCK) {
        stream->last_status = IOFLW_OK;
        return IOFLW_OK;
    }
    return status;
}

enum ioflw_status ioflw_stream_flush(struct ioflw_stream *stream) {
    enum ioflw_status status;

    if (!stream_is_open(stream)) {
        return IOFLW_INVALID_ARGUMENT;
    }
    status = stream_flush_write(stream);
    if (status != IOFLW_OK) {
        return stream_record(stream, status);
    }
    return stream_record(stream, IOFLW_OK);
}

enum ioflw_status ioflw_stream_seek(struct ioflw_stream *stream, long long offset, unsigned int whence,
                                    long long *position_out) {
    size_t            unread = 0;
    long long         adjusted = offset;
    long long         position = 0;
    enum ioflw_status status;

    if (position_out != NULL) {
        *position_out = 0;
    }
    if (!stream_is_open(stream) || position_out == NULL || whence > IOFLW_SEEK_END) {
        return IOFLW_INVALID_ARGUMENT;
    }
    status = stream_flush_write(stream);
    if (status != IOFLW_OK) {
        return stream_record(stream, status);
    }
    if (stream->read_length > stream->read_position) {
        unread += stream->read_length - stream->read_position;
    }
    if (stream->unget_character != -1) {
        unread++;
    }
    if (whence == IOFLW_SEEK_CURRENT && unread > 0) {
        if (unread > (size_t) LLONG_MAX || offset < LLONG_MIN + (long long) unread) {
            return stream_record(stream, IOFLW_OVERFLOW);
        }
        adjusted = offset - (long long) unread;
    }
    status = ioflw_seek(&stream->file, adjusted, whence, &position);
    if (status != IOFLW_OK) {
        return stream_record(stream, status);
    }
    stream->read_position = 0;
    stream->read_length = 0;
    stream->write_length = 0;
    stream->unget_character = -1;
    *position_out = position;
    return stream_record(stream, IOFLW_OK);
}

enum ioflw_status ioflw_stream_tell(struct ioflw_stream *stream, long long *position_out) {
    long long         raw = 0;
    long long         position = 0;
    enum ioflw_status status;

    if (position_out != NULL) {
        *position_out = 0;
    }
    if (!stream_is_open(stream) || position_out == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    status = ioflw_tell(&stream->file, &raw);
    if (status != IOFLW_OK) {
        return stream_record(stream, status);
    }
    if (stream->write_length > 0) {
        if (stream->write_length > (size_t) LLONG_MAX || raw > LLONG_MAX - (long long) stream->write_length) {
            return stream_record(stream, IOFLW_OVERFLOW);
        }
        position = raw + (long long) stream->write_length;
    } else {
        size_t unread = 0;

        if (stream->read_length > stream->read_position) {
            unread += stream->read_length - stream->read_position;
        }
        if (stream->unget_character != -1) {
            unread++;
        }
        if (unread > (size_t) LLONG_MAX || raw < LLONG_MIN + (long long) unread) {
            return stream_record(stream, IOFLW_OVERFLOW);
        }
        position = raw - (long long) unread;
    }
    *position_out = position;
    return stream_record(stream, IOFLW_OK);
}

enum ioflw_status ioflw_stream_vprintf(struct ioflw_stream *stream, const char *format, va_list args) {
    char              scratch[512];
    int               required;
    size_t            written = 0;
    enum ioflw_status status;

    if (!stream_is_open(stream) || format == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    required = vsnprintf(scratch, sizeof(scratch), format, args);
    if (required < 0) {
        return stream_record(stream, IOFLW_IO_ERROR);
    }
    if ((size_t) required >= sizeof(scratch)) {
        return stream_record(stream, IOFLW_OVERFLOW);
    }
    status = ioflw_stream_write(stream, scratch, (size_t) required, &written);
    if (status != IOFLW_OK) {
        return status;
    }
    if (written != (size_t) required) {
        return stream_record(stream, IOFLW_IO_ERROR);
    }
    return IOFLW_OK;
}

enum ioflw_status ioflw_stream_printf(struct ioflw_stream *stream, const char *format, ...) {
    va_list           args;
    enum ioflw_status status;

    va_start(args, format);
    status = ioflw_stream_vprintf(stream, format, args);
    va_end(args);
    return status;
}

int ioflw_stream_eof(const struct ioflw_stream *stream) { return stream != NULL && stream->last_status == IOFLW_EOF; }

int ioflw_stream_error(const struct ioflw_stream *stream) { return stream != NULL && (int) stream->last_status < 0; }

void ioflw_stream_clear_error(struct ioflw_stream *stream) {
    if (stream != NULL) {
        stream->last_status = IOFLW_OK;
    }
}
