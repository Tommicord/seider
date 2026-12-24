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

struct ioflw_win_find_data {
    unsigned long  attributes;
    unsigned long  creation_low;
    unsigned long  creation_high;
    unsigned long  access_low;
    unsigned long  access_high;
    unsigned long  write_low;
    unsigned long  write_high;
    unsigned long  size_high;
    unsigned long  size_low;
    unsigned long  reserved0;
    unsigned long  reserved1;
    unsigned short name[260];
    unsigned short alternate_name[14];
};

struct ioflw_win_attributes_data {
    unsigned long attributes;
    unsigned long creation_low;
    unsigned long creation_high;
    unsigned long access_low;
    unsigned long access_high;
    unsigned long write_low;
    unsigned long write_high;
    unsigned long size_high;
    unsigned long size_low;
};

#    define IOFLW_INVALID_HANDLE ((void *) (intptr_t) -1)
#    define IOFLW_FILE_ATTRIBUTE_READONLY 0x00000001ul
#    define IOFLW_FILE_ATTRIBUTE_DIRECTORY 0x00000010ul
#    define IOFLW_FILE_ATTRIBUTE_REPARSE_POINT 0x00000400ul
#    define IOFLW_MOVEFILE_REPLACE_EXISTING 0x00000001ul
#    define IOFLW_WIDE_PATH_CAPACITY 512u

IOFLW_WIN_IMPORT unsigned long IOFLW_WINAPI GetLastError(void);
IOFLW_WIN_IMPORT unsigned long IOFLW_WINAPI GetFileAttributesW(const unsigned short *path);
IOFLW_WIN_IMPORT int IOFLW_WINAPI           GetFileAttributesExW(const unsigned short *path, int level, void *info);
IOFLW_WIN_IMPORT void *IOFLW_WINAPI FindFirstFileW(const unsigned short *pattern, struct ioflw_win_find_data *data);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   FindNextFileW(void *handle, struct ioflw_win_find_data *data);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   FindClose(void *handle);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   CreateDirectoryW(const unsigned short *path, void *security);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   RemoveDirectoryW(const unsigned short *path);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   DeleteFileW(const unsigned short *path);
IOFLW_WIN_IMPORT int IOFLW_WINAPI   MoveFileExW(const unsigned short *existing_path, const unsigned short *new_path,
                                                unsigned long flags);
IOFLW_WIN_IMPORT unsigned long IOFLW_WINAPI GetCurrentDirectoryW(unsigned long capacity, unsigned short *buffer);
IOFLW_WIN_IMPORT int IOFLW_WINAPI           SetCurrentDirectoryW(const unsigned short *path);
#endif

#if IOFLW_OS_POSIX
#    if IOFLW_OS_MACOS
#        define IOFLW_O_DIRECTORY 0x100000
#        define IOFLW_O_NONBLOCK 0x0004
#        define IOFLW_O_CLOEXEC 0x1000000
#        define IOFLW_SYS_GETDENTS64 0
#    else
#        define IOFLW_O_DIRECTORY 0200000
#        define IOFLW_O_NONBLOCK 04000
#        define IOFLW_O_CLOEXEC 02000000
#        if defined(__x86_64__) || defined(_M_X64)
#            define IOFLW_SYS_GETDENTS64 217
#        elif defined(__aarch64__) || defined(_M_ARM64)
#            define IOFLW_SYS_GETDENTS64 61
#        else
#            define IOFLW_SYS_GETDENTS64 0
#        endif
#    endif

#    define IOFLW_O_RDONLY 0
#    define IOFLW_F_OK 0
#    define IOFLW_X_OK 1
#    define IOFLW_W_OK 2
#    define IOFLW_R_OK 4

extern int       open(const char *path, int flags, ...);
extern int       close(int descriptor);
extern long long lseek(int descriptor, long long offset, int whence);
extern long long lseek64(int descriptor, long long offset, int whence);
extern int       mkdir(const char *path, unsigned int mode);
extern int       rmdir(const char *path);
extern int       unlink(const char *path);
extern int       rename(const char *old_path, const char *new_path);
extern int       access(const char *path, int mode);
extern int       chdir(const char *path);
extern char     *getcwd(char *buffer, size_t capacity);
#    if !IOFLW_OS_MACOS && !defined(__LP64__) && !defined(_LP64)
#        define IOFLW_LSEEK lseek64
#    else
#        define IOFLW_LSEEK lseek
#    endif
#    if IOFLW_OS_MACOS
extern int getdirentries(int descriptor, char *buffer, int length, long *base);
#    else
extern long syscall(long number, ...);
#    endif
#endif

static void directory_mark_closed(struct ioflw_directory *directory) {
    directory->native = -1;
    directory->buffer = NULL;
    directory->capacity = 0;
    directory->position = 0;
    directory->used = 0;
    directory->first_name_length = 0;
    directory->kind = 0;
    directory->state = IOFLW_DIRECTORY_STATE_CLOSED;
    directory->first_kind = 0;
    directory->reserved = 0;
}

static int path_separator_matches(char character) {
#if IOFLW_OS_WINDOWS
    return character == '/' || character == '\\';
#else
    return character == '/';
#endif
}

static char path_separator_character(void) {
#if IOFLW_OS_WINDOWS
    return '\\';
#else
    return '/';
#endif
}

#if IOFLW_OS_WINDOWS
static int path_is_drive_letter(char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
}

/* Returns the length of the Windows root prefix, or zero for relative paths. */
static size_t path_root_length(const char *path, size_t length) {
    size_t position;

    if (length == 0) {
        return 0;
    }
    if (path_separator_matches(path[0])) {
        if (length >= 2u && path_separator_matches(path[1])) {
            if (length <= 2u || path_separator_matches(path[2])) {
                return 1u;
            }
            if (length >= 4u && (path[2] == '?' || path[2] == '.') && path_separator_matches(path[3])) {
                if (length >= 8u && (path[4] == 'U' || path[4] == 'u') && (path[5] == 'N' || path[5] == 'n') &&
                    (path[6] == 'C' || path[6] == 'c') && path_separator_matches(path[7])) {
                    position = 8u;
                    while (position < length && !path_separator_matches(path[position])) {
                        position++;
                    }
                    if (position >= length) {
                        return length;
                    }
                    while (position < length && path_separator_matches(path[position])) {
                        position++;
                    }
                    if (position >= length) {
                        return length;
                    }
                    while (position < length && !path_separator_matches(path[position])) {
                        position++;
                    }
                    return position;
                }
                position = 4u;
                while (position < length && !path_separator_matches(path[position])) {
                    position++;
                }
                return position < length ? position + 1u : length;
            }
            position = 2u;
            while (position < length && !path_separator_matches(path[position])) {
                position++;
            }
            if (position >= length) {
                return length;
            }
            while (position < length && path_separator_matches(path[position])) {
                position++;
            }
            if (position >= length) {
                return length;
            }
            while (position < length && !path_separator_matches(path[position])) {
                position++;
            }
            return position;
        }
        return 1u;
    }
    if (length >= 2u && path_is_drive_letter(path[0]) && path[1] == ':') {
        if (length >= 3u && path_separator_matches(path[2])) {
            return 3u;
        }
        return 2u;
    }
    return 0;
}
#endif

static enum ioflw_status path_copy_result(char *output, size_t capacity, size_t *length_out, const char *source,
                                          size_t length) {
    if (output == NULL || length_out == NULL || capacity == 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (length >= capacity) {
        return IOFLW_OVERFLOW;
    }
    if (length > 0) {
        ioflw_memory_copy(output, source, length);
    }
    output[length] = '\0';
    *length_out = length;
    return IOFLW_OK;
}

int ioflw_path_is_absolute(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
#if IOFLW_OS_WINDOWS
    if (path[0] == '\\' || path[0] == '/') {
        return 1;
    }
    if (path_is_drive_letter(path[0]) && path[1] == ':' && path_separator_matches(path[2])) {
        return 1;
    }
    return 0;
#else
    return path[0] == '/';
#endif
}

enum ioflw_status ioflw_path_join(char *output, size_t capacity, size_t *length_out, const char *base,
                                  const char *name) {
    size_t base_length;
    size_t name_length;
    size_t total;
    int    needs_separator;

    if (length_out != NULL) {
        *length_out = 0;
    }
    if (output == NULL || length_out == NULL || capacity == 0 || base == NULL || name == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    base_length = ioflw_cstring_length(base);
    name_length = ioflw_cstring_length(name);
    if (name[0] == '\0' || ioflw_path_is_absolute(name) != 0 || base[0] == '\0') {
        return path_copy_result(output, capacity, length_out, name[0] == '\0' ? base : name,
                                name[0] == '\0' ? base_length : name_length);
    }
    needs_separator = !path_separator_matches(base[base_length - 1]);
#if IOFLW_OS_WINDOWS
    if (base_length == 2u && path_is_drive_letter(base[0]) && base[1] == ':') {
        needs_separator = 0;
    }
#endif
    if (base_length > (size_t) -1 - name_length - 1u) {
        return IOFLW_OVERFLOW;
    }
    total = base_length + (needs_separator ? 1u : 0u) + name_length;
    if (total >= capacity) {
        return IOFLW_OVERFLOW;
    }
    ioflw_memory_copy(output, base, base_length);
    if (needs_separator) {
        output[base_length] = path_separator_character();
    }
    ioflw_memory_copy(output + base_length + (needs_separator ? 1u : 0u), name, name_length);
    output[total] = '\0';
    *length_out = total;
    return IOFLW_OK;
}

enum ioflw_status ioflw_path_parent(char *output, size_t capacity, size_t *length_out, const char *path) {
    size_t length;
    size_t end;
    size_t last_separator = 0;
    int    found_separator = 0;
    size_t i;
#if IOFLW_OS_WINDOWS
    size_t root_length;
#endif

    if (length_out != NULL) {
        *length_out = 0;
    }
    if (output == NULL || length_out == NULL || capacity == 0 || path == NULL || path[0] == '\0') {
        return IOFLW_INVALID_ARGUMENT;
    }
    length = ioflw_cstring_length(path);
#if IOFLW_OS_WINDOWS
    root_length = path_root_length(path, length);
#endif
    end = length;
    while (end > 0 && path_separator_matches(path[end - 1])) {
#if IOFLW_OS_WINDOWS
        if (end == root_length) {
            break;
        }
#endif
        if (end == 1) {
            break;
        }
        end--;
    }
    for (i = end; i > 0; i--) {
        if (path_separator_matches(path[i - 1])) {
            last_separator = i - 1;
            found_separator = 1;
            break;
        }
    }
    if (!found_separator) {
        return path_copy_result(output, capacity, length_out, ".", 1);
    }
#if IOFLW_OS_WINDOWS
    if (root_length > 0u && last_separator < root_length && end >= root_length) {
        return path_copy_result(output, capacity, length_out, path, root_length);
    }
#endif
    if (last_separator == 0) {
        return path_copy_result(output, capacity, length_out, path, 1);
    }
    return path_copy_result(output, capacity, length_out, path, last_separator);
}

enum ioflw_status ioflw_path_basename(char *output, size_t capacity, size_t *length_out, const char *path) {
    size_t length;
    size_t end;
    size_t start;
#if IOFLW_OS_WINDOWS
    size_t root_length;
#endif

    if (length_out != NULL) {
        *length_out = 0;
    }
    if (output == NULL || length_out == NULL || capacity == 0 || path == NULL || path[0] == '\0') {
        return IOFLW_INVALID_ARGUMENT;
    }
    length = ioflw_cstring_length(path);
#if IOFLW_OS_WINDOWS
    root_length = path_root_length(path, length);
#endif
    end = length;
    while (end > 0 && path_separator_matches(path[end - 1])) {
#if IOFLW_OS_WINDOWS
        if (end == root_length) {
            break;
        }
#endif
        if (end == 1) {
            break;
        }
        end--;
    }
    start = end;
    while (start > 0 && !path_separator_matches(path[start - 1])) {
        start--;
    }
    if (start == end) {
        return path_copy_result(output, capacity, length_out, path, end);
    }
    return path_copy_result(output, capacity, length_out, path + start, end - start);
}

#if IOFLW_OS_WINDOWS
static enum ioflw_status path_to_wide(const char *path, unsigned short *wide, size_t capacity) {
    size_t            length = 0;
    enum ioflw_status status = ioflw_utf8_to_wide(path, wide, capacity, &length);

    (void) length;
    return status == IOFLW_OVERFLOW ? IOFLW_NAME_TOO_LONG : status;
}

static unsigned int win_kind_from_attributes(unsigned long attributes) {
    if ((attributes & IOFLW_FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return IOFLW_KIND_DIRECTORY;
    }
    if ((attributes & IOFLW_FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
        return IOFLW_KIND_SYMLINK;
    }
    return IOFLW_KIND_FILE;
}

static int wide_name_is_dot(const unsigned short *name, size_t length) {
    return (length == 1u && name[0] == '.') || (length == 2u && name[0] == '.' && name[1] == '.');
}
#endif

#if IOFLW_OS_POSIX
static int directory_name_is_dot(const char *name, size_t length) {
    return (length == 1u && name[0] == '.') || (length == 2u && name[0] == '.' && name[1] == '.');
}
#endif

enum ioflw_status ioflw_path_exists(const char *path, int *exists_out) {
    if (exists_out != NULL) {
        *exists_out = 0;
    }
    if (path == NULL || path[0] == '\0' || exists_out == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned short    wide[IOFLW_WIDE_PATH_CAPACITY];
        unsigned long     attributes;
        enum ioflw_status status = path_to_wide(path, wide, IOFLW_WIDE_PATH_CAPACITY);

        if (status != IOFLW_OK) {
            return status;
        }
        attributes = GetFileAttributesW(wide);
        if (attributes == 0xFFFFFFFFul) {
            enum ioflw_status system = ioflw_system_status();

            if (system == IOFLW_NOT_FOUND) {
                *exists_out = 0;
                return IOFLW_OK;
            }
            return system;
        }
        *exists_out = 1;
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    if (access(path, IOFLW_F_OK) != 0) {
        enum ioflw_status status = ioflw_system_status();

        if (status == IOFLW_NOT_FOUND) {
            *exists_out = 0;
            return IOFLW_OK;
        }
        return status;
    }
    *exists_out = 1;
    return IOFLW_OK;
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_path_info(const char *path, struct ioflw_path_info *info) {
    if (info == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    info->kind = IOFLW_KIND_UNKNOWN;
    info->permissions = 0;
    info->size = 0;
    info->reserved = 0;
    if (path == NULL || path[0] == '\0') {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned short                   wide[IOFLW_WIDE_PATH_CAPACITY];
        struct ioflw_win_attributes_data data;
        enum ioflw_status                status = path_to_wide(path, wide, IOFLW_WIDE_PATH_CAPACITY);

        if (status != IOFLW_OK) {
            return status;
        }
        if (GetFileAttributesExW(wide, 0, &data) == 0) {
            return ioflw_system_status();
        }
        info->kind = win_kind_from_attributes(data.attributes);
        info->permissions = IOFLW_PERMISSION_READ;
        if ((data.attributes & IOFLW_FILE_ATTRIBUTE_READONLY) == 0) {
            info->permissions |= IOFLW_PERMISSION_WRITE;
        }
        if (info->kind == IOFLW_KIND_DIRECTORY) {
            info->permissions |= IOFLW_PERMISSION_EXECUTE;
        }
        if (info->kind == IOFLW_KIND_FILE) {
            info->size = ((unsigned long long) data.size_high << 32) | (unsigned long long) data.size_low;
        }
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    {
        int descriptor;
        int directory_descriptor;

        if (access(path, IOFLW_F_OK) != 0) {
            return ioflw_system_status();
        }
        if (access(path, IOFLW_R_OK) == 0) {
            info->permissions |= IOFLW_PERMISSION_READ;
        }
        if (access(path, IOFLW_W_OK) == 0) {
            info->permissions |= IOFLW_PERMISSION_WRITE;
        }
        if (access(path, IOFLW_X_OK) == 0) {
            info->permissions |= IOFLW_PERMISSION_EXECUTE;
        }
        directory_descriptor = open(path, IOFLW_O_RDONLY | IOFLW_O_DIRECTORY | IOFLW_O_CLOEXEC);
        if (directory_descriptor >= 0) {
            (void) close(directory_descriptor);
            info->kind = IOFLW_KIND_DIRECTORY;
            info->size = 0;
            return IOFLW_OK;
        }
        descriptor = open(path, IOFLW_O_RDONLY | IOFLW_O_NONBLOCK | IOFLW_O_CLOEXEC);
        if (descriptor < 0) {
            return ioflw_system_status();
        }
        {
            long long size = IOFLW_LSEEK(descriptor, 0, 2);

            if (size < 0) {
                info->kind = IOFLW_KIND_OTHER;
                info->size = 0;
            } else {
                info->kind = IOFLW_KIND_FILE;
                info->size = (unsigned long long) size;
            }
        }
        (void) close(descriptor);
        return IOFLW_OK;
    }
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_mkdir(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned short    wide[IOFLW_WIDE_PATH_CAPACITY];
        enum ioflw_status status = path_to_wide(path, wide, IOFLW_WIDE_PATH_CAPACITY);

        if (status != IOFLW_OK) {
            return status;
        }
        if (CreateDirectoryW(wide, NULL) == 0) {
            return ioflw_system_status();
        }
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    if (mkdir(path, 0777) != 0) {
        return ioflw_system_status();
    }
    return IOFLW_OK;
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_rmdir(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned short    wide[IOFLW_WIDE_PATH_CAPACITY];
        enum ioflw_status status = path_to_wide(path, wide, IOFLW_WIDE_PATH_CAPACITY);

        if (status != IOFLW_OK) {
            return status;
        }
        if (RemoveDirectoryW(wide) == 0) {
            return ioflw_system_status();
        }
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    if (rmdir(path) != 0) {
        return ioflw_system_status();
    }
    return IOFLW_OK;
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_unlink(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned short    wide[IOFLW_WIDE_PATH_CAPACITY];
        enum ioflw_status status = path_to_wide(path, wide, IOFLW_WIDE_PATH_CAPACITY);

        if (status != IOFLW_OK) {
            return status;
        }
        if (DeleteFileW(wide) == 0) {
            return ioflw_system_status();
        }
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    if (unlink(path) != 0) {
        return ioflw_system_status();
    }
    return IOFLW_OK;
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_rename(const char *old_path, const char *new_path) {
    if (old_path == NULL || old_path[0] == '\0' || new_path == NULL || new_path[0] == '\0') {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned short    old_wide[IOFLW_WIDE_PATH_CAPACITY];
        unsigned short    new_wide[IOFLW_WIDE_PATH_CAPACITY];
        enum ioflw_status status = path_to_wide(old_path, old_wide, IOFLW_WIDE_PATH_CAPACITY);

        if (status != IOFLW_OK) {
            return status;
        }
        status = path_to_wide(new_path, new_wide, IOFLW_WIDE_PATH_CAPACITY);
        if (status != IOFLW_OK) {
            return status;
        }
        if (MoveFileExW(old_wide, new_wide, IOFLW_MOVEFILE_REPLACE_EXISTING) == 0) {
            return ioflw_system_status();
        }
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    if (rename(old_path, new_path) != 0) {
        return ioflw_system_status();
    }
    return IOFLW_OK;
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_curdir(char *output, size_t capacity, size_t *length_out) {
    if (length_out != NULL) {
        *length_out = 0;
    }
    if (output == NULL || capacity == 0 || length_out == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned short    wide[IOFLW_WIDE_PATH_CAPACITY];
        char              converted_text[2048];
        unsigned long     length = GetCurrentDirectoryW(IOFLW_WIDE_PATH_CAPACITY, wide);
        size_t            converted = 0;
        enum ioflw_status status;

        if (length == 0) {
            return ioflw_system_status();
        }
        if (length >= IOFLW_WIDE_PATH_CAPACITY) {
            return IOFLW_NAME_TOO_LONG;
        }
        status = ioflw_wide_to_utf8(wide, (size_t) length, converted_text, sizeof(converted_text), &converted);
        if (status != IOFLW_OK) {
            return status;
        }
        if (converted >= capacity) {
            return IOFLW_OVERFLOW;
        }
        if (converted > 0) {
            ioflw_memory_copy(output, converted_text, converted);
        }
        output[converted] = '\0';
        *length_out = converted;
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    if (getcwd(output, capacity) == NULL) {
        return ioflw_system_status();
    }
    *length_out = ioflw_cstring_length(output);
    return IOFLW_OK;
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_chdir(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned short    wide[IOFLW_WIDE_PATH_CAPACITY];
        enum ioflw_status status = path_to_wide(path, wide, IOFLW_WIDE_PATH_CAPACITY);

        if (status != IOFLW_OK) {
            return status;
        }
        if (SetCurrentDirectoryW(wide) == 0) {
            return ioflw_system_status();
        }
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    if (chdir(path) != 0) {
        return ioflw_system_status();
    }
    return IOFLW_OK;
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_opendir(struct ioflw_directory *directory, const char *path, void *buffer, size_t capacity) {
    if (directory == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    directory_mark_closed(directory);
    if (path == NULL || path[0] == '\0' || buffer == NULL || capacity == 0) {
        return IOFLW_INVALID_ARGUMENT;
    }
#if IOFLW_OS_WINDOWS
    {
        unsigned short             wide[IOFLW_WIDE_PATH_CAPACITY];
        struct ioflw_win_find_data data;
        size_t                     path_length = 0;
        size_t                     name_length = 0;
        void                      *handle;
        enum ioflw_status          status = ioflw_utf8_to_wide(path, wide, IOFLW_WIDE_PATH_CAPACITY, &path_length);
        size_t                     pattern_length = path_length;

        if (status != IOFLW_OK) {
            return status == IOFLW_OVERFLOW ? IOFLW_NAME_TOO_LONG : status;
        }
        {
            unsigned long attributes = GetFileAttributesW(wide);

            if (attributes == 0xFFFFFFFFul) {
                return ioflw_system_status();
            }
            if ((attributes & IOFLW_FILE_ATTRIBUTE_DIRECTORY) == 0) {
                return IOFLW_NOT_DIRECTORY;
            }
        }
        if (pattern_length == 0 ||
            (wide[pattern_length - 1] != '\\' && wide[pattern_length - 1] != '/' && wide[pattern_length - 1] != ':')) {
            if (pattern_length + 2u >= IOFLW_WIDE_PATH_CAPACITY) {
                return IOFLW_NAME_TOO_LONG;
            }
            wide[pattern_length++] = '\\';
        } else if (pattern_length + 1u >= IOFLW_WIDE_PATH_CAPACITY) {
            return IOFLW_NAME_TOO_LONG;
        }
        wide[pattern_length++] = '*';
        wide[pattern_length] = 0;
        ioflw_memory_zero(&data, sizeof(data));
        handle = FindFirstFileW(wide, &data);
        if (handle == IOFLW_INVALID_HANDLE) {
            unsigned long code = GetLastError();

            if (code == 2ul || code == 18ul) {
                directory->native = 0;
                directory->buffer = buffer;
                directory->capacity = capacity;
                directory->position = 0;
                directory->used = 0;
                directory->first_name_length = 0;
                directory->state = IOFLW_DIRECTORY_STATE_OPEN;
                directory->first_kind = IOFLW_KIND_UNKNOWN;
                directory->kind = IOFLW_KIND_UNKNOWN;
                return IOFLW_OK;
            }
            return ioflw_system_status();
        }
        for (;;) {
            size_t wide_length = 0;

            while (wide_length < 260u && data.name[wide_length] != 0) {
                wide_length++;
            }
            if (!wide_name_is_dot(data.name, wide_length)) {
                status = ioflw_wide_to_utf8(data.name, wide_length, (char *) buffer, capacity, &name_length);
                if (status != IOFLW_OK) {
                    (void) FindClose(handle);
                    return status;
                }
                break;
            }
            ioflw_memory_zero(&data, sizeof(data));
            if (FindNextFileW(handle, &data) == 0) {
                unsigned long     code = GetLastError();
                enum ioflw_status failure = code == 18ul ? IOFLW_OK : ioflw_system_status();

                (void) FindClose(handle);
                if (code == 18ul) {
                    directory->native = 0;
                    directory->buffer = buffer;
                    directory->capacity = capacity;
                    directory->position = 0;
                    directory->used = 0;
                    directory->first_name_length = 0;
                    directory->state = IOFLW_DIRECTORY_STATE_OPEN;
                    directory->first_kind = IOFLW_KIND_UNKNOWN;
                    directory->kind = IOFLW_KIND_UNKNOWN;
                    return IOFLW_OK;
                }
                return failure;
            }
        }
        directory->native = (long long) (intptr_t) handle;
        directory->buffer = buffer;
        directory->capacity = capacity;
        directory->position = 1;
        directory->used = 0;
        directory->first_name_length = name_length;
        directory->state = IOFLW_DIRECTORY_STATE_OPEN;
        directory->first_kind = win_kind_from_attributes(data.attributes);
        directory->kind = directory->first_kind;
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX
    {
        int               descriptor;
        enum ioflw_status status;

        descriptor = open(path, IOFLW_O_RDONLY | IOFLW_O_DIRECTORY | IOFLW_O_CLOEXEC);
        if (descriptor < 0) {
            return ioflw_system_status();
        }
        status = IOFLW_OK;
        directory->native = (long long) descriptor;
        directory->buffer = buffer;
        directory->capacity = capacity;
        directory->position = 0;
        directory->used = 0;
        directory->state = IOFLW_DIRECTORY_STATE_OPEN;
        return status;
    }
#else
    return IOFLW_UNSUPPORTED;
#endif
}

#if IOFLW_OS_POSIX
static unsigned int directory_kind_from_type(unsigned char type) {
    switch (type) {
        case 4:
            return IOFLW_KIND_DIRECTORY;
        case 8:
            return IOFLW_KIND_FILE;
        case 10:
            return IOFLW_KIND_SYMLINK;
        case 0:
            return IOFLW_KIND_UNKNOWN;
        default:
            return IOFLW_KIND_OTHER;
    }
}

static size_t directory_read_u16(const unsigned char *bytes) {
#    if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return ((size_t) bytes[0] << 8) | (size_t) bytes[1];
#    else
    return (size_t) bytes[0] | ((size_t) bytes[1] << 8);
#    endif
}
#endif

enum ioflw_status ioflw_nextdir(struct ioflw_directory *directory, char *name, size_t capacity, size_t *length_out,
                                unsigned int *kind_out) {
    if (length_out != NULL) {
        *length_out = 0;
    }
    if (kind_out != NULL) {
        *kind_out = IOFLW_KIND_UNKNOWN;
    }
    if (directory == NULL || name == NULL || capacity == 0 || length_out == NULL || kind_out == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (directory->state != IOFLW_DIRECTORY_STATE_OPEN) {
        return IOFLW_BAD_DESCRIPTOR;
    }
#if IOFLW_OS_WINDOWS
    {
        struct ioflw_win_find_data data;
        size_t                     wide_length = 0;
        size_t                     converted = 0;
        enum ioflw_status          status;

        if (directory->position == 0) {
            if (directory->native == 0) {
                return IOFLW_EOF;
            }
            for (;;) {
                wide_length = 0;
                ioflw_memory_zero(&data, sizeof(data));
                if (FindNextFileW((void *) (intptr_t) directory->native, &data) == 0) {
                    unsigned long code = GetLastError();

                    if (code == 18ul) {
                        return IOFLW_EOF;
                    }
                    return ioflw_system_status();
                }
                while (wide_length < 260u && data.name[wide_length] != 0) {
                    wide_length++;
                }
                if (!wide_name_is_dot(data.name, wide_length)) {
                    break;
                }
            }
            status = ioflw_wide_to_utf8(data.name, wide_length, (char *) directory->buffer, directory->capacity,
                                        &converted);
            if (status != IOFLW_OK) {
                return status;
            }
            directory->first_name_length = converted;
            directory->first_kind = win_kind_from_attributes(data.attributes);
            directory->position = 1;
        }
        if (directory->first_name_length >= capacity) {
            return IOFLW_OVERFLOW;
        }
        if (directory->first_name_length > 0) {
            ioflw_memory_copy(name, directory->buffer, directory->first_name_length);
        }
        name[directory->first_name_length] = '\0';
        *length_out = directory->first_name_length;
        *kind_out = directory->first_kind;
        directory->position = 0;
        return IOFLW_OK;
    }
#elif IOFLW_OS_POSIX && IOFLW_OS_MACOS
    {
        unsigned char *bytes = (unsigned char *) directory->buffer;

        for (;;) {
            if (directory->position < directory->used) {
                unsigned char *entry = bytes + directory->position;
                size_t         remaining = directory->used - directory->position;
                size_t         record_length;
                size_t         name_length;
                unsigned char  type;

                if (remaining < 21u) {
                    return IOFLW_IO_ERROR;
                }
                record_length = directory_read_u16(entry + 16);
                name_length = directory_read_u16(entry + 18);
                type = entry[20];
                if (record_length < 21u || record_length > remaining || name_length == 0u ||
                    name_length > record_length - 21u) {
                    return IOFLW_IO_ERROR;
                }
                if (directory_name_is_dot((const char *) (entry + 21), name_length)) {
                    directory->position += record_length;
                    if (directory->position >= directory->used) {
                        directory->position = 0;
                        directory->used = 0;
                    }
                    continue;
                }
                if (name_length >= capacity) {
                    return IOFLW_OVERFLOW;
                }
                if (name_length > 0) {
                    ioflw_memory_copy(name, entry + 21, name_length);
                }
                name[name_length] = '\0';
                directory->position += record_length;
                if (directory->position >= directory->used) {
                    directory->position = 0;
                    directory->used = 0;
                }
                *length_out = name_length;
                *kind_out = directory_kind_from_type(type);
                return IOFLW_OK;
            }
            {
                int  space = directory->capacity > (size_t) INT_MAX ? INT_MAX : (int) directory->capacity;
                long base = 0;
                int  got = getdirentries((int) directory->native, (char *) directory->buffer, space, &base);

                if (got < 0) {
                    return ioflw_system_status();
                }
                if (got == 0) {
                    return IOFLW_EOF;
                }
                directory->used = (size_t) got;
                directory->position = 0;
            }
        }
    }
#elif IOFLW_OS_POSIX
    {
        unsigned char *bytes = (unsigned char *) directory->buffer;

        if (IOFLW_SYS_GETDENTS64 == 0) {
            return IOFLW_UNSUPPORTED;
        }
        for (;;) {
            if (directory->position < directory->used) {
                unsigned char *entry = bytes + directory->position;
                size_t         remaining = directory->used - directory->position;
                size_t         record_length;
                size_t         name_length = 0;
                size_t         maximum_name;
                unsigned char  type;

                if (remaining < 19u) {
                    return IOFLW_IO_ERROR;
                }
                record_length = directory_read_u16(entry + 16);
                type = entry[18];
                if (record_length < 20u || record_length > remaining) {
                    return IOFLW_IO_ERROR;
                }
                maximum_name = record_length - 19u;
                while (name_length < maximum_name && entry[19u + name_length] != 0) {
                    name_length++;
                }
                if (name_length == 0u || name_length == maximum_name) {
                    return IOFLW_IO_ERROR;
                }
                if (directory_name_is_dot((const char *) (entry + 19), name_length)) {
                    directory->position += record_length;
                    if (directory->position >= directory->used) {
                        directory->position = 0;
                        directory->used = 0;
                    }
                    continue;
                }
                if (name_length >= capacity) {
                    return IOFLW_OVERFLOW;
                }
                if (name_length > 0) {
                    ioflw_memory_copy(name, entry + 19, name_length);
                }
                name[name_length] = '\0';
                directory->position += record_length;
                if (directory->position >= directory->used) {
                    directory->position = 0;
                    directory->used = 0;
                }
                *length_out = name_length;
                *kind_out = directory_kind_from_type(type);
                return IOFLW_OK;
            }
            {
                size_t space = directory->capacity > (size_t) INT_MAX ? (size_t) INT_MAX : directory->capacity;
                long   result = syscall(IOFLW_SYS_GETDENTS64, (long) directory->native, directory->buffer,
                                        (unsigned long) space);

                if (result < 0) {
                    return ioflw_system_status();
                }
                if (result == 0) {
                    return IOFLW_EOF;
                }
                directory->used = (size_t) result;
                directory->position = 0;
            }
        }
    }
#else
    return IOFLW_UNSUPPORTED;
#endif
}

enum ioflw_status ioflw_closedir(struct ioflw_directory *directory) {
    enum ioflw_status result = IOFLW_OK;

    if (directory == NULL) {
        return IOFLW_INVALID_ARGUMENT;
    }
    if (directory->state != IOFLW_DIRECTORY_STATE_OPEN) {
        return IOFLW_BAD_DESCRIPTOR;
    }
#if IOFLW_OS_WINDOWS
    if (directory->native != 0 && FindClose((void *) (intptr_t) directory->native) == 0) {
        result = ioflw_system_status();
    }
#elif IOFLW_OS_POSIX
    if (close((int) directory->native) != 0) {
        result = ioflw_system_status();
    }
#endif
    directory_mark_closed(directory);
    return result;
}
