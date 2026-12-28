/* SPDX-License-Identifier: Apache-2.0 */

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "signlasync.h"

#if defined(_WIN32) || defined(__WIN32__)
#    define SIGNL_WINDOWS 1
#else
#    define SIGNL_WINDOWS 0
#endif

#if defined(__APPLE__) && defined(__MACH__)
#    define SIGNL_APPLE 1
#else
#    define SIGNL_APPLE 0
#endif

#if defined(__unix__) || defined(__unix) || defined(__linux__) || SIGNL_APPLE
#    define SIGNL_UNIX 1
#else
#    define SIGNL_UNIX 0
#endif

#if SIGNL_UNIX && !SIGNL_APPLE
#    define SIGNL_ELF_MODULES 1
#else
#    define SIGNL_ELF_MODULES 0
#endif

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 8
#    define SIGNL_ELF64 1
#else
#    define SIGNL_ELF64 0
#endif

#define SIGNL_ATOMIC_LOAD(ptr) __atomic_load_n((ptr), __ATOMIC_ACQUIRE)
#define SIGNL_ATOMIC_STORE(ptr, value) __atomic_store_n((ptr), (value), __ATOMIC_RELEASE)
#define SIGNL_ATOMIC_EXCHANGE(ptr, value) __atomic_exchange_n((ptr), (value), __ATOMIC_ACQ_REL)

#define SIGNL_MAX_MODULES 256u
#define SIGNL_MODULE_NAME_CAPACITY 1024u

struct signl_module_entry {
    size_t base;
    size_t end;
    char   name[SIGNL_MODULE_NAME_CAPACITY];
};

static struct signl_module_entry signl_modules[SIGNL_MAX_MODULES];
static size_t                    signl_module_count;

#if SIGNL_UNIX || SIGNL_WINDOWS
static unsigned int signl_module_initialized;
#endif

static const struct signl_module_entry *signl_find_module(size_t ip) {
    size_t count = SIGNL_ATOMIC_LOAD(&signl_module_count);
    size_t low = 0;
    size_t high = count;
    while (low < high) {
        size_t                           middle = (low + high) >> 1;
        const struct signl_module_entry *entry = &signl_modules[middle];
        if (ip < entry->base) {
            high = middle;
        } else if (ip >= entry->end) {
            low = middle + 1;
        } else {
            return entry;
        }
    }
    return NULL;
}

int signlasync_module_base(size_t ip, size_t *module_base_out) {
    const struct signl_module_entry *entry;

    if (module_base_out == NULL) {
        return -1;
    }
    entry = signl_find_module(ip);
    if (entry == NULL) {
        return -1;
    }
    *module_base_out = entry->base;
    return 0;
}

const char *signlasync_module_name(size_t ip) {
    const struct signl_module_entry *entry = signl_find_module(ip);
    if (entry == NULL) {
        return NULL;
    }
    return entry->name;
}

#if SIGNL_UNIX
#    if defined(__linux__) || defined(__ANDROID__) || defined(__EMSCRIPTEN__) || defined(__DragonFly__)
extern int *__errno_location(void);
#        if defined(__ANDROID__)
extern int *__errno(void);
#        endif
#    elif defined(__APPLE__) || defined(__FreeBSD__)
extern int *__error(void);
#    elif defined(__NetBSD__) || defined(__OpenBSD__)
extern int *__errno(void);
#    elif defined(__sun) || defined(__solaris__) || defined(__illumos__)
extern int *___errno(void);
#    elif defined(_AIX)
extern int *_Errno(void);
#    endif

static int signl_unix_errno(void) {
#    if defined(__ANDROID__)
    return *__errno();
#    elif defined(__linux__) || defined(__EMSCRIPTEN__) || defined(__DragonFly__)
    return *__errno_location();
#    elif defined(__APPLE__) || defined(__FreeBSD__)
    return *__error();
#    elif defined(__NetBSD__) || defined(__OpenBSD__)
    return *__errno();
#    elif defined(__sun) || defined(__solaris__) || defined(__illumos__)
    return *___errno();
#    elif defined(_AIX)
    return *_Errno();
#    else
    return 0;
#    endif
}

#    define SIGNL_EINTR 4

extern long write(int descriptor, const void *buffer, size_t length);

int signlasync_write(unsigned int stream, const unsigned char *data, size_t length) {
    int    descriptor;
    size_t offset;
    size_t chunk;

    if (stream == SIGNLASYNC_STREAM_STDOUT) {
        descriptor = 1;
    } else if (stream == SIGNLASYNC_STREAM_STDERR) {
        descriptor = 2;
    } else {
        return -1;
    }
    if (data == NULL) {
        return length == 0 ? 0 : -1;
    }

    offset = 0;
    while (offset < length) {
        long result;
        chunk = length - offset;
        if (chunk > (size_t) 0x7fffffff) {
            chunk = (size_t) 0x7fffffff;
        }
        result = write(descriptor, data + offset, chunk);
        if (result < 0) {
            if (signl_unix_errno() == SIGNL_EINTR) {
                continue;
            }
            return -1;
        }
        if (result == 0) {
            return -1;
        }
        offset += (size_t) result;
    }
    return 0;
}
#endif

#if SIGNL_WINDOWS
#    if defined(__MINGW32__) || defined(__MINGW64__) || defined(_MSC_VER)
#        define SIGNL_WIN_IMPORT __declspec(dllimport)
#    else
#        define SIGNL_WIN_IMPORT
#    endif
#    if defined(_WIN64) || defined(_M_X64) || defined(__x86_64__)
#        define SIGNL_WINAPI
#    else
#        define SIGNL_WINAPI __stdcall
#    endif

#    define SIGNL_STD_OUTPUT_HANDLE ((unsigned long) -11)
#    define SIGNL_STD_ERROR_HANDLE ((unsigned long) -12)
#    define SIGNL_CP_UTF8 65001u
#    define SIGNL_MB_ERR_INVALID_CHARS 0x0008u
#    define SIGNL_WC_ERR_INVALID_CHARS 0x0080u
#    define SIGNL_MAX_CONSOLE_BYTES 8192u
#    define SIGNL_CONSOLE_UTF8_CHUNK (SIGNL_MAX_CONSOLE_BYTES / 2u)
#    define SIGNL_INVALID_HANDLE_VALUE ((void *) (intptr_t) -1)

SIGNL_WIN_IMPORT void *SIGNL_WINAPI         GetStdHandle(unsigned long which);
SIGNL_WIN_IMPORT unsigned long SIGNL_WINAPI GetLastError(void);
SIGNL_WIN_IMPORT int SIGNL_WINAPI           WriteFile(void *handle, const void *buffer, unsigned long length,
                                                      unsigned long *written_out, void *overlapped);
SIGNL_WIN_IMPORT int SIGNL_WINAPI           GetConsoleMode(void *handle, unsigned long *mode_out);
SIGNL_WIN_IMPORT unsigned int SIGNL_WINAPI  GetConsoleOutputCP(void);
SIGNL_WIN_IMPORT int SIGNL_WINAPI           WriteConsoleW(void *handle, const void *buffer, unsigned long length,
                                                          unsigned long *written_out, void *reserved);
SIGNL_WIN_IMPORT int SIGNL_WINAPI MultiByteToWideChar(unsigned int code_page, unsigned long flags, const char *input,
                                                      int input_length, unsigned short *output, int output_capacity);
SIGNL_WIN_IMPORT int SIGNL_WINAPI WideCharToMultiByte(unsigned int code_page, unsigned long flags,
                                                      const unsigned short *input, int input_length, char *output,
                                                      int output_capacity, const char *default_char,
                                                      int *used_default_char);

struct signl_console_state {
    int           mode;
    void         *handle;
    unsigned char incomplete[4];
    unsigned int  incomplete_length;
};

static struct signl_console_state signl_console_states[2];

static unsigned int signl_utf8_width(unsigned char first_byte) {
    if (first_byte <= 0x7f) {
        return 1;
    }
    if (first_byte <= 0xdf) {
        return 2;
    }
    if (first_byte <= 0xef) {
        return 3;
    }
    return 4;
}

/* Returns 1 for a complete valid sequence, 0 for an incomplete but valid
 * prefix, and -1 for an invalid sequence. */
static int signl_utf8_sequence_length(unsigned char lead, const unsigned char *bytes, size_t available,
                                      size_t *length_out) {
    unsigned int width;
    size_t       i;

    if (lead <= 0x7f) {
        *length_out = 1;
        return 1;
    }
    if (lead >= 0xc2 && lead <= 0xdf) {
        width = 2;
    } else if (lead == 0xe0) {
        if (available < 2) {
            return 0;
        }
        if (bytes[1] < 0xa0 || bytes[1] > 0xbf) {
            return -1;
        }
        width = 3;
    } else if ((lead >= 0xe1 && lead <= 0xec) || (lead >= 0xee && lead <= 0xef)) {
        width = 3;
    } else if (lead == 0xed) {
        if (available < 2) {
            return 0;
        }
        if (bytes[1] > 0x9f) {
            return -1;
        }
        width = 3;
    } else if (lead == 0xf0) {
        if (available < 2) {
            return 0;
        }
        if (bytes[1] < 0x90 || bytes[1] > 0xbf) {
            return -1;
        }
        width = 4;
    } else if (lead >= 0xf1 && lead <= 0xf3) {
        width = 4;
    } else if (lead == 0xf4) {
        if (available < 2) {
            return 0;
        }
        if (bytes[1] > 0x8f) {
            return -1;
        }
        width = 4;
    } else {
        return -1;
    }

    if (available < width) {
        for (i = 1; i < available; i++) {
            if (bytes[i] < 0x80 || bytes[i] > 0xbf) {
                return -1;
            }
        }
        return 0;
    }
    for (i = 1; i < width; i++) {
        if (bytes[i] < 0x80 || bytes[i] > 0xbf) {
            return -1;
        }
    }
    *length_out = width;
    return 1;
}

static int signl_utf8_valid_prefix(const unsigned char *data, size_t length, size_t *valid_out, int *incomplete_out) {
    size_t position = 0;

    while (position < length) {
        size_t sequence_length = 0;
        int status = signl_utf8_sequence_length(data[position], data + position, length - position, &sequence_length);
        if (status == 1) {
            position += sequence_length;
            continue;
        }
        *valid_out = position;
        *incomplete_out = status == 0 ? 1 : 0;
        return 0;
    }
    *valid_out = length;
    *incomplete_out = 0;
    return 1;
}

static int signl_write_file_all(void *handle, const unsigned char *data, size_t length) {
    size_t offset = 0;

    while (offset < length) {
        unsigned long written = 0;
        size_t        remaining = length - offset;
        unsigned long chunk = remaining > (size_t) 0x7fffffffu ? 0x7fffffffu : (unsigned long) remaining;
        if (!WriteFile(handle, data + offset, chunk, &written, NULL)) {
            return -1;
        }
        if (written == 0) {
            return -1;
        }
        offset += (size_t) written;
    }
    return 0;
}

static int signl_write_console_utf8(void *handle, const unsigned char *data, size_t length) {
    unsigned short utf16[SIGNL_MAX_CONSOLE_BYTES / 2];
    int            units;
    size_t         offset;

    if (length == 0) {
        return 0;
    }
    if (length > (size_t) INT_MAX) {
        length = (size_t) INT_MAX;
    }
    units = MultiByteToWideChar(SIGNL_CP_UTF8, SIGNL_MB_ERR_INVALID_CHARS, (const char *) data, (int) length, utf16,
                                (int) (SIGNL_MAX_CONSOLE_BYTES / 2));
    if (units <= 0) {
        return -1;
    }
    offset = 0;
    while (offset < (size_t) units) {
        unsigned long written = 0;
        if (!WriteConsoleW(handle, utf16 + offset, (unsigned long) ((size_t) units - offset), &written, NULL)) {
            return -1;
        }
        if (written == 0) {
            return -1;
        }
        offset += (size_t) written;
    }
    return 0;
}

static int signl_console_utf16_write(struct signl_console_state *state, const unsigned char *data, size_t length) {
    size_t offset = 0;

    while (offset < length) {
        if (state->incomplete_length > 0) {
            unsigned int  width;
            unsigned char bytes[4];
            size_t        stored;
            size_t        sequence_length = 0;

            if ((data[offset] >> 6) != 2u) {
                state->incomplete_length = 0;
                return -1;
            }
            state->incomplete[state->incomplete_length] = data[offset];
            state->incomplete_length++;
            offset++;
            width = signl_utf8_width(state->incomplete[0]);
            if (state->incomplete_length < width) {
                continue;
            }
            stored = (size_t) state->incomplete_length;
            if (stored > sizeof(bytes)) {
                state->incomplete_length = 0;
                return -1;
            }
            memcpy(bytes, state->incomplete, stored);
            state->incomplete_length = 0;
            if (signl_utf8_sequence_length(bytes[0], bytes, stored, &sequence_length) != 1 ||
                sequence_length != stored) {
                return -1;
            }
            if (signl_write_console_utf8(state->handle, bytes, stored) != 0) {
                return -1;
            }
            continue;
        }

        {
            size_t remaining = length - offset;
            size_t chunk = remaining < (size_t) SIGNL_CONSOLE_UTF8_CHUNK ? remaining
                                                                         : (size_t) SIGNL_CONSOLE_UTF8_CHUNK;
            size_t valid_length = 0;
            int    incomplete = 0;
            int    valid = signl_utf8_valid_prefix(data + offset, chunk, &valid_length, &incomplete);

            if (valid_length > 0) {
                if (signl_write_console_utf8(state->handle, data + offset, valid_length) != 0) {
                    return -1;
                }
                offset += valid_length;
                continue;
            }
            if (incomplete && signl_utf8_width(data[offset]) > 1) {
                if (remaining > sizeof(state->incomplete)) {
                    return -1;
                }
                memcpy(state->incomplete, data + offset, remaining);
                state->incomplete_length = (unsigned int) remaining;
                offset = length;
                break;
            }
            if (valid) {
                continue;
            }
            return -1;
        }
    }
    return 0;
}

int signlasync_write(unsigned int stream, const unsigned char *data, size_t length) {
    struct signl_console_state *state;
    void                       *handle;
    unsigned long               mode = 0;

    if (stream == SIGNLASYNC_STREAM_STDOUT) {
        state = &signl_console_states[0];
    } else if (stream == SIGNLASYNC_STREAM_STDERR) {
        state = &signl_console_states[1];
    } else {
        return -1;
    }
    if (data == NULL) {
        return length == 0 ? 0 : -1;
    }
    if (length == 0) {
        return 0;
    }

    if (state->mode == 0) {
        handle = GetStdHandle(stream == SIGNLASYNC_STREAM_STDOUT ? SIGNL_STD_OUTPUT_HANDLE : SIGNL_STD_ERROR_HANDLE);
        if (handle == NULL || handle == SIGNL_INVALID_HANDLE_VALUE) {
            state->mode = 3;
            return -1;
        }
        state->handle = handle;
        if (!GetConsoleMode(handle, &mode) || GetConsoleOutputCP() == SIGNL_CP_UTF8) {
            state->mode = 1;
        } else {
            state->mode = 2;
        }
    }
    if (state->mode == 3) {
        return -1;
    }
    if (state->mode == 1) {
        return signl_write_file_all(state->handle, data, length);
    }
    return signl_console_utf16_write(state, data, length);
}

#    define SIGNL_TH32CS_SNAPMODULE 0x00000008ul
#    define SIGNL_TH32CS_SNAPMODULE32 0x00000010ul

struct signl_module_entry32w {
    unsigned long  size;
    unsigned long  module_id;
    unsigned long  process_id;
    unsigned long  global_usage;
    unsigned long  process_usage;
    unsigned char *base_address;
    unsigned long  base_size;
    void          *module_handle;
    unsigned short module_name[256];
    unsigned short exe_path[260];
};

SIGNL_WIN_IMPORT void *SIGNL_WINAPI         GetCurrentProcess(void);
SIGNL_WIN_IMPORT unsigned long SIGNL_WINAPI GetCurrentProcessId(void);
SIGNL_WIN_IMPORT void *SIGNL_WINAPI         CreateToolhelp32Snapshot(unsigned long flags, unsigned long process_id);
SIGNL_WIN_IMPORT int SIGNL_WINAPI           Module32FirstW(void *snapshot, struct signl_module_entry32w *entry);
SIGNL_WIN_IMPORT int SIGNL_WINAPI           Module32NextW(void *snapshot, struct signl_module_entry32w *entry);
SIGNL_WIN_IMPORT int SIGNL_WINAPI           CloseHandle(void *handle);
SIGNL_WIN_IMPORT void *SIGNL_WINAPI         LoadLibraryW(const unsigned short *name);
SIGNL_WIN_IMPORT int SIGNL_WINAPI           FreeLibrary(void *module);

SIGNL_WIN_IMPORT intptr_t(SIGNL_WINAPI *SIGNL_WINAPI GetProcAddress(void *module, const char *name))(void);

struct signl_symbol_info_wide {
    unsigned long      size_of_struct;
    unsigned long      type_index;
    unsigned long long reserved[2];
    unsigned long      index;
    unsigned long      size;
    unsigned long long mod_base;
    unsigned long      flags;
    unsigned long long value;
    unsigned long long address;
    unsigned long      reg;
    unsigned long      scope;
    unsigned long      tag;
    unsigned long      name_len;
    unsigned long      max_name_len;
    unsigned short     name[1024];
};

union signl_win_proc {
    intptr_t(SIGNL_WINAPI *raw)(void);
    int(SIGNL_WINAPI *initialize)(void *process, const unsigned short *search_path, int invade);
    int(SIGNL_WINAPI *from_addr)(void *process, unsigned long long address, unsigned long long *displacement_out,
                                 struct signl_symbol_info_wide *symbol);
};

static void *signl_dbghelp_module;
static int(SIGNL_WINAPI *signl_sym_from_addr)(void *process, unsigned long long address,
                                              unsigned long long            *displacement_out,
                                              struct signl_symbol_info_wide *symbol);
static char signl_symbol_buffer[8192];

static int signl_wide_to_utf8(const unsigned short *input, size_t input_length, char *output, size_t capacity,
                              size_t *written_out) {
    int result;

    if (input_length > (size_t) INT_MAX || capacity > (size_t) INT_MAX) {
        return -1;
    }
    result = WideCharToMultiByte(SIGNL_CP_UTF8, SIGNL_WC_ERR_INVALID_CHARS, input, (int) input_length, output,
                                 (int) capacity, NULL, NULL);
    if (result <= 0) {
        return -1;
    }
    *written_out = (size_t) result;
    return 0;
}

static void signl_init_windows_modules(void) {
    void                        *snapshot;
    struct signl_module_entry32w entry;
    size_t                       count = 0;
    size_t                       i;

    snapshot = CreateToolhelp32Snapshot(SIGNL_TH32CS_SNAPMODULE | SIGNL_TH32CS_SNAPMODULE32, GetCurrentProcessId());
    if (snapshot == NULL || snapshot == SIGNL_INVALID_HANDLE_VALUE) {
        return;
    }
    entry.size = (unsigned long) sizeof(entry);
    if (Module32FirstW(snapshot, &entry)) {
        do {
            size_t                     base;
            size_t                     size;
            size_t                     end;
            size_t                     path_length = 0;
            size_t                     utf8_length = 0;
            struct signl_module_entry *slot;

            if (count >= (size_t) SIGNL_MAX_MODULES) {
                break;
            }
            base = (size_t) (uintptr_t) entry.base_address;
            size = (size_t) entry.base_size;
            if (size == 0 || base > (size_t) -1 - size) {
                end = base + (base != (size_t) -1 ? 1u : 0u);
            } else {
                end = base + size;
            }
            slot = &signl_modules[count];
            slot->base = base;
            slot->end = end;
            while (path_length < (size_t) 260 && entry.exe_path[path_length] != 0) {
                path_length++;
            }
            if (path_length > 0) {
                if (signl_wide_to_utf8(entry.exe_path, path_length, slot->name, SIGNL_MODULE_NAME_CAPACITY - 1,
                                       &utf8_length) != 0) {
                    utf8_length = 0;
                }
                slot->name[utf8_length] = '\0';
            } else {
                size_t name_length = 0;
                while (name_length < (size_t) 256 && entry.module_name[name_length] != 0) {
                    name_length++;
                }
                if (name_length > 0) {
                    if (signl_wide_to_utf8(entry.module_name, name_length, slot->name, SIGNL_MODULE_NAME_CAPACITY - 1,
                                           &utf8_length) != 0) {
                        utf8_length = 0;
                    }
                    slot->name[utf8_length] = '\0';
                } else {
                    slot->name[0] = '\0';
                }
            }
            count++;
        } while (Module32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);

    for (i = 1; i < count; i++) {
        struct signl_module_entry key = signl_modules[i];
        size_t                    j = i;
        while (j > 0 && signl_modules[j - 1].base > key.base) {
            signl_modules[j] = signl_modules[j - 1];
            j--;
        }
        signl_modules[j] = key;
    }
    SIGNL_ATOMIC_STORE(&signl_module_count, count);
}

static void signl_init_dbghelp(void) {
    static const unsigned short dbghelp_name[] = {'d', 'b', 'g', 'h', 'e', 'l', 'p', '.', 'd', 'l', 'l', 0};
    union signl_win_proc        proc;

    signl_dbghelp_module = LoadLibraryW(dbghelp_name);
    if (signl_dbghelp_module == NULL) {
        return;
    }
    proc.raw = GetProcAddress(signl_dbghelp_module, "SymInitializeW");
    if (proc.initialize == NULL) {
        FreeLibrary(signl_dbghelp_module);
        signl_dbghelp_module = NULL;
        return;
    }
    if (!proc.initialize(GetCurrentProcess(), NULL, 1)) {
        FreeLibrary(signl_dbghelp_module);
        signl_dbghelp_module = NULL;
        return;
    }
    proc.raw = GetProcAddress(signl_dbghelp_module, "SymFromAddrW");
    if (proc.from_addr == NULL) {
        FreeLibrary(signl_dbghelp_module);
        signl_dbghelp_module = NULL;
        return;
    }
    signl_sym_from_addr = proc.from_addr;
}

void signlasync_module_init(void) {
    if (SIGNL_ATOMIC_EXCHANGE(&signl_module_initialized, 1u) != 0) {
        return;
    }
    signl_init_windows_modules();
    signl_init_dbghelp();
}

int signlasync_resolve_module(size_t ip, const char **module_out, size_t *module_length_out) {
    const struct signl_module_entry *entry;

    if (module_out == NULL || module_length_out == NULL) {
        return -1;
    }
    entry = signl_find_module(ip);
    if (entry == NULL) {
        return -1;
    }
    *module_out = entry->name;
    *module_length_out = strlen(entry->name);
    return 0;
}

int signlasync_resolve_symbol(size_t ip, const char **symbol_out, size_t *symbol_length_out) {
    struct signl_symbol_info_wide info;
    unsigned long long            displacement = 0;
    size_t                        wide_length = 0;
    size_t                        utf8_length = 0;

    if (symbol_out == NULL || symbol_length_out == NULL) {
        return -1;
    }
    if (signl_sym_from_addr == NULL) {
        return -1;
    }
    memset(&info, 0, sizeof(info));
    info.size_of_struct = 88;
    info.max_name_len = 1024;
    if (!signl_sym_from_addr(GetCurrentProcess(), (unsigned long long) ip, &displacement, &info)) {
        return -1;
    }
    while (wide_length < (size_t) 1024 && info.name[wide_length] != 0) {
        wide_length++;
    }
    if (wide_length == 0) {
        return -1;
    }
    if (signl_wide_to_utf8(info.name, wide_length, signl_symbol_buffer, sizeof(signl_symbol_buffer) - 1,
                           &utf8_length) != 0) {
        return -1;
    }
    signl_symbol_buffer[utf8_length] = '\0';
    *symbol_out = signl_symbol_buffer;
    *symbol_length_out = utf8_length;
    return 0;
}
#elif SIGNL_UNIX
#    if SIGNL_ELF_MODULES
#        if SIGNL_ELF64
struct signl_elf_phdr {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
};
#        else
struct signl_elf_phdr {
    uint32_t p_type;
    uint32_t p_offset;
    uint32_t p_vaddr;
    uint32_t p_paddr;
    uint32_t p_filesz;
    uint32_t p_memsz;
    uint32_t p_flags;
    uint32_t p_align;
};
#        endif

struct signl_elf_phdr_info {
    size_t                       dlpi_addr;
    const char                  *dlpi_name;
    const struct signl_elf_phdr *dlpi_phdr;
    uint16_t                     dlpi_phnum;
};

extern int dl_iterate_phdr(int (*callback)(struct signl_elf_phdr_info *info, size_t size, void *data), void *data);

struct signl_elf_cache_state {
    size_t count;
};

static void signl_sort_modules(size_t count) {
    size_t i;

    for (i = 1; i < count; i++) {
        struct signl_module_entry key = signl_modules[i];
        size_t                    j = i;
        while (j > 0 && signl_modules[j - 1].base > key.base) {
            signl_modules[j] = signl_modules[j - 1];
            j--;
        }
        signl_modules[j] = key;
    }
}

static int signl_elf_cache_callback(struct signl_elf_phdr_info *info, size_t size, void *data) {
    struct signl_elf_cache_state *state = (struct signl_elf_cache_state *) data;
    size_t                        min_start = (size_t) -1;
    size_t                        max_end = 0;
    size_t                        base_address;
    size_t                        i;

    (void) size;
    if (info == NULL || state == NULL) {
        return 0;
    }
    if (state->count >= (size_t) SIGNL_MAX_MODULES) {
        return 1;
    }
    if (info->dlpi_phdr == NULL || info->dlpi_phnum == 0) {
        return 0;
    }
    base_address = info->dlpi_addr;
    for (i = 0; i < (size_t) info->dlpi_phnum; i++) {
        const struct signl_elf_phdr *ph = &info->dlpi_phdr[i];
        if (ph->p_type == 1u && ph->p_memsz != 0) {
            size_t vaddr = (size_t) ph->p_vaddr;
            size_t memsz = (size_t) ph->p_memsz;
            size_t start;
            size_t end;
            if (vaddr > (size_t) -1 - base_address) {
                continue;
            }
            start = base_address + vaddr;
            if (memsz > (size_t) -1 - start) {
                continue;
            }
            end = start + memsz;
            if (start < min_start) {
                min_start = start;
            }
            if (end > max_end) {
                max_end = end;
            }
        }
    }
    if (min_start == (size_t) -1) {
        return 0;
    }
    signl_modules[state->count].base = min_start;
    signl_modules[state->count].end = max_end;
    {
        const char *name = info->dlpi_name;
        size_t      length = 0;
        if (name != NULL) {
            length = strlen(name);
            if (length >= (size_t) SIGNL_MODULE_NAME_CAPACITY) {
                length = (size_t) SIGNL_MODULE_NAME_CAPACITY - 1u;
            }
            memcpy(signl_modules[state->count].name, name, length);
        }
        signl_modules[state->count].name[length] = '\0';
    }
    state->count++;
    return 0;
}

void signlasync_module_init(void) {
    struct signl_elf_cache_state state;

    if (SIGNL_ATOMIC_EXCHANGE(&signl_module_initialized, 1u) != 0) {
        return;
    }
    state.count = 0;
    dl_iterate_phdr(signl_elf_cache_callback, &state);
    signl_sort_modules(state.count);
    SIGNL_ATOMIC_STORE(&signl_module_count, state.count);
}
#    elif SIGNL_APPLE

extern unsigned int _dyld_image_count(void);
extern const void  *_dyld_get_image_header(unsigned int index);
extern ptrdiff_t    _dyld_get_image_vmaddr_slide(unsigned int index);
extern const char  *_dyld_get_image_name(unsigned int index);

static uint32_t signl_read_u32(const unsigned char *bytes, int big_endian) {
    if (big_endian) {
        return ((uint32_t) bytes[0] << 24) | ((uint32_t) bytes[1] << 16) | ((uint32_t) bytes[2] << 8) |
               (uint32_t) bytes[3];
    }
    return (uint32_t) bytes[0] | ((uint32_t) bytes[1] << 8) | ((uint32_t) bytes[2] << 16) | ((uint32_t) bytes[3] << 24);
}

static uint64_t signl_read_u64(const unsigned char *bytes, int big_endian) {
    if (big_endian) {
        return ((uint64_t) signl_read_u32(bytes, 1) << 32) | (uint64_t) signl_read_u32(bytes + 4, 1);
    }
    return (uint64_t) signl_read_u32(bytes, 0) | ((uint64_t) signl_read_u32(bytes + 4, 0) << 32);
}

static void signl_apple_image_range(const void *header, ptrdiff_t slide, size_t *base_out, size_t *end_out,
                                    int *found_out) {
    const unsigned char *bytes = (const unsigned char *) header;
    uint32_t             magic;
    uint32_t             ncmds;
    uint32_t             sizeofcmds;
    size_t               header_size;
    size_t               command_offset;
    size_t               commands_end;
    size_t               min_start = (size_t) -1;
    size_t               max_end = 0;
    int                  is_64bit;
    int                  big_endian;
    uint32_t             i;

    *found_out = 0;
    if (bytes == NULL) {
        return;
    }
    magic = signl_read_u32(bytes, 0);
    if (magic == 0xfeedfacfu) {
        is_64bit = 1;
        big_endian = 0;
        header_size = 32;
    } else if (magic == 0xfeedfaceu) {
        is_64bit = 0;
        big_endian = 0;
        header_size = 28;
    } else if (magic == 0xcffaedfeu) {
        is_64bit = 1;
        big_endian = 1;
        header_size = 32;
    } else if (magic == 0xcefaedfeu) {
        is_64bit = 0;
        big_endian = 1;
        header_size = 28;
    } else {
        return;
    }
    ncmds = signl_read_u32(bytes + 16, big_endian);
    sizeofcmds = signl_read_u32(bytes + 20, big_endian);
    if (ncmds > 4096u || sizeofcmds > (uint32_t) (1u << 24)) {
        return;
    }
    command_offset = header_size;
    commands_end = header_size + (size_t) sizeofcmds;
    for (i = 0; i < ncmds; i++) {
        uint32_t command;
        uint32_t command_size;
        uint64_t vmaddr;
        uint64_t vmsize;
        uint32_t initial_protection;
        size_t   start;
        size_t   end;

        if (command_offset > commands_end || commands_end - command_offset < 8) {
            break;
        }
        command = signl_read_u32(bytes + command_offset, big_endian);
        command_size = signl_read_u32(bytes + command_offset + 4, big_endian);
        if (command_size < 8 || (size_t) command_size > commands_end - command_offset) {
            break;
        }
        if (is_64bit && command == 0x19u && command_size >= 72u) {
            vmaddr = signl_read_u64(bytes + command_offset + 24, big_endian);
            vmsize = signl_read_u64(bytes + command_offset + 32, big_endian);
            initial_protection = signl_read_u32(bytes + command_offset + 60, big_endian);
        } else if (!is_64bit && command == 0x1u && command_size >= 56u) {
            vmaddr = signl_read_u32(bytes + command_offset + 24, big_endian);
            vmsize = signl_read_u32(bytes + command_offset + 28, big_endian);
            initial_protection = signl_read_u32(bytes + command_offset + 44, big_endian);
        } else {
            command_offset += (size_t) command_size;
            continue;
        }
        if ((initial_protection & 1u) == 0 || vmsize == 0) {
            command_offset += (size_t) command_size;
            continue;
        }
        start = (size_t) vmaddr + (size_t) slide;
        if (vmsize > (uint64_t) ((size_t) -1 - start)) {
            command_offset += (size_t) command_size;
            continue;
        }
        end = start + (size_t) vmsize;
        if (start < min_start) {
            min_start = start;
        }
        if (end > max_end) {
            max_end = end;
        }
        command_offset += (size_t) command_size;
    }
    if (min_start != (size_t) -1) {
        *base_out = min_start;
        *end_out = max_end;
        *found_out = 1;
    }
}

static void signl_sort_modules(size_t count) {
    size_t i;

    for (i = 1; i < count; i++) {
        struct signl_module_entry key = signl_modules[i];
        size_t                    j = i;
        while (j > 0 && signl_modules[j - 1].base > key.base) {
            signl_modules[j] = signl_modules[j - 1];
            j--;
        }
        signl_modules[j] = key;
    }
}

void signlasync_module_init(void) {
    unsigned int image_count;
    unsigned int limit;
    unsigned int i;
    size_t       count = 0;

    if (SIGNL_ATOMIC_EXCHANGE(&signl_module_initialized, 1u) != 0) {
        return;
    }
    image_count = _dyld_image_count();
    limit = image_count < (unsigned int) SIGNL_MAX_MODULES ? image_count : (unsigned int) SIGNL_MAX_MODULES;
    for (i = 0; i < limit && count < (size_t) SIGNL_MAX_MODULES; i++) {
        const void *header = _dyld_get_image_header(i);
        ptrdiff_t   slide = _dyld_get_image_vmaddr_slide(i);
        size_t      base = 0;
        size_t      end = 0;
        int         found = 0;
        const char *name;
        size_t      length = 0;

        signl_apple_image_range(header, slide, &base, &end, &found);
        if (!found) {
            continue;
        }
        signl_modules[count].base = base;
        signl_modules[count].end = end;
        name = _dyld_get_image_name(i);
        if (name != NULL) {
            length = strlen(name);
            if (length >= (size_t) SIGNL_MODULE_NAME_CAPACITY) {
                length = (size_t) SIGNL_MODULE_NAME_CAPACITY - 1u;
            }
            memcpy(signl_modules[count].name, name, length);
        }
        signl_modules[count].name[length] = '\0';
        count++;
    }
    signl_sort_modules(count);
    SIGNL_ATOMIC_STORE(&signl_module_count, count);
}
#    endif

struct signl_dl_info {
    const char *dli_fname;
    void       *dli_fbase;
    const char *dli_sname;
    void       *dli_saddr;
};

extern int dladdr(const void *address, struct signl_dl_info *info);

int signlasync_resolve_module(size_t ip, const char **module_out, size_t *module_length_out) {
    struct signl_dl_info info;
    if (module_out == NULL || module_length_out == NULL) {
        return -1;
    }
    memset(&info, 0, sizeof(info));
    if (dladdr((const void *) ip, &info) == 0 || info.dli_fname == NULL) {
        return -1;
    }
    *module_out = info.dli_fname;
    *module_length_out = strlen(info.dli_fname);
    return 0;
}

int signlasync_resolve_symbol(size_t ip, const char **symbol_out, size_t *symbol_length_out) {
    static const char    empty[] = "";
    struct signl_dl_info info;
    const char          *name;

    if (symbol_out == NULL || symbol_length_out == NULL) {
        return -1;
    }
    memset(&info, 0, sizeof(info));
    if (dladdr((const void *) ip, &info) == 0) {
        return -1;
    }
    if (info.dli_sname != NULL && info.dli_sname[0] != '\0') {
        name = info.dli_sname;
    } else if (info.dli_fname != NULL) {
        name = info.dli_fname;
    } else {
        name = empty;
    }
    *symbol_out = name;
    *symbol_length_out = strlen(name);
    return 0;
}
#endif
