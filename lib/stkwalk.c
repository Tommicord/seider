/* SPDX-License-Identifier: Apache-2.0 */

#include <stddef.h>
#include <stdint.h>

#include <seider/stkwalk.h>

typedef uint8_t   u8;
typedef uint16_t  u16;
typedef uint32_t  u32;
typedef uint64_t  u64;
typedef int64_t   i64;
typedef ptrdiff_t sword_t;

typedef union {
    size_t  u;
    sword_t s;
} word_cast;

#if defined(_WIN32) || defined(__WIN32__)
#    define STKWALK_WINDOWS 1
#else
#    define STKWALK_WINDOWS 0
#endif

#if defined(__APPLE__) && defined(__MACH__)
#    define STKWALK_APPLE 1
#else
#    define STKWALK_APPLE 0
#endif

#if defined(__unix__) || defined(__unix) || defined(__linux__) || STKWALK_APPLE
#    define STKWALK_UNIX 1
#else
#    define STKWALK_UNIX 0
#endif

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 8
#    define STKWALK_64BIT 1
#else
#    define STKWALK_64BIT 0
#endif

#if STKWALK_UNIX && !STKWALK_APPLE && STKWALK_64BIT
#    define STKWALK_ELF 1
#else
#    define STKWALK_ELF 0
#endif

#if STKWALK_APPLE && STKWALK_64BIT
#    define STKWALK_APPLE_UNWIND 1
#else
#    define STKWALK_APPLE_UNWIND 0
#endif

#if defined(__x86_64__) || defined(_M_X64)
#    define STKWALK_ARCH_X86_64 1
#else
#    define STKWALK_ARCH_X86_64 0
#endif

#if defined(__aarch64__) || defined(_M_ARM64)
#    define STKWALK_ARCH_AARCH64 1
#else
#    define STKWALK_ARCH_AARCH64 0
#endif

#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#    define STKWALK_BIG_ENDIAN 1
#else
#    define STKWALK_BIG_ENDIAN 0
#endif

#if STKWALK_ARCH_X86_64 || STKWALK_ARCH_AARCH64
#    define STKWALK_FP_WALK 1
#else
#    define STKWALK_FP_WALK 0
#endif

#if STKWALK_WINDOWS && (STKWALK_ARCH_X86_64 || STKWALK_ARCH_AARCH64)
#    define STKWALK_WINDOWS_UNWIND 1
#else
#    define STKWALK_WINDOWS_UNWIND 0
#endif

#if STKWALK_ELF || STKWALK_APPLE_UNWIND || (STKWALK_FP_WALK && !STKWALK_WINDOWS_UNWIND)
#    define STKWALK_SHARED_WALK 1
#else
#    define STKWALK_SHARED_WALK 0
#endif

#define STKWALK_STATE_STACK_LIMIT 32
#define STKWALK_EXPR_STACK_LIMIT 64
#define STKWALK_MAX_ENTRY_LEN ((size_t) 1 << 28)
#define STKWALK_MAX_FRAME_LEN ((size_t) 1 << 28)
#if STKWALK_APPLE && STKWALK_ARCH_AARCH64
#    define STKWALK_PAGE_SIZE ((size_t) 16384)
#else
#    define STKWALK_PAGE_SIZE ((size_t) 4096)
#endif
#define STKWALK_SIZE_MAX ((size_t) -1)

#if STKWALK_ELF || STKWALK_APPLE_UNWIND || STKWALK_WINDOWS_UNWIND || STKWALK_SHARED_WALK
#    define STKWALK_NEEDS_MEMORY 1
#else
#    define STKWALK_NEEDS_MEMORY 0
#endif

typedef struct {
    size_t gpr[64];
    size_t ip;
} regs_t;

typedef struct {
    regs_t regs;
    size_t sp;
    int    stop;
} unwind_state_t;

#if STKWALK_NEEDS_MEMORY
static void zero_bytes(void *ptr, size_t len) {
    u8    *bytes = (u8 *) ptr;
    size_t i;
    for (i = 0; i < len; i++) {
        bytes[i] = 0;
    }
}
#endif

#if STKWALK_ELF || STKWALK_APPLE_UNWIND
static int add_overflow(size_t a, size_t b, size_t *out) {
    if (a > STKWALK_SIZE_MAX - b) {
        return 1;
    }
    *out = a + b;
    return 0;
}

static int mul_overflow(size_t a, size_t b, size_t *out) {
    if (a != 0 && b > STKWALK_SIZE_MAX / a) {
        return 1;
    }
    *out = a * b;
    return 0;
}

static sword_t to_sword(size_t value) {
    word_cast c;
    c.u = value;
    return c.s;
}

static size_t from_sword(sword_t value) {
    word_cast c;
    c.s = value;
    return c.u;
}

static i64 i64_from_u64(u64 value) {
    union {
        u64 u;
        i64 s;
    } c;
    c.u = value;
    return c.s;
}

static size_t wrapping_add(size_t a, size_t b) { return a + b; }

static size_t wrapping_sub(size_t a, size_t b) { return a - b; }

static size_t wrapping_mul(size_t a, size_t b) { return a * b; }

static size_t read_u16(const u8 *p) {
#    if STKWALK_BIG_ENDIAN
    return ((size_t) p[0] << 8) | (size_t) p[1];
#    else
    return (size_t) p[0] | ((size_t) p[1] << 8);
#    endif
}

static size_t read_u32(const u8 *p) {
#    if STKWALK_BIG_ENDIAN
    return ((size_t) p[0] << 24) | ((size_t) p[1] << 16) | ((size_t) p[2] << 8) | (size_t) p[3];
#    else
    return (size_t) p[0] | ((size_t) p[1] << 8) | ((size_t) p[2] << 16) | ((size_t) p[3] << 24);
#    endif
}
#endif

#if STKWALK_ELF || STKWALK_APPLE_UNWIND
static u64 read_u64(const u8 *p) {
#    if STKWALK_BIG_ENDIAN
    return ((u64) p[0] << 56) | ((u64) p[1] << 48) | ((u64) p[2] << 40) | ((u64) p[3] << 32) | ((u64) p[4] << 24) |
           ((u64) p[5] << 16) | ((u64) p[6] << 8) | (u64) p[7];
#    else
    return (u64) p[0] | ((u64) p[1] << 8) | ((u64) p[2] << 16) | ((u64) p[3] << 24) | ((u64) p[4] << 32) |
           ((u64) p[5] << 40) | ((u64) p[6] << 48) | ((u64) p[7] << 56);
#    endif
}
#endif

#if STKWALK_WINDOWS_UNWIND
static u64 read_u64_le(const u8 *p) {
    return (u64) p[0] | ((u64) p[1] << 8) | ((u64) p[2] << 16) | ((u64) p[3] << 24) | ((u64) p[4] << 32) |
           ((u64) p[5] << 40) | ((u64) p[6] << 48) | ((u64) p[7] << 56);
}

static void write_u64_le(u8 *p, u64 value) {
    p[0] = (u8) (value & 0xffu);
    p[1] = (u8) ((value >> 8) & 0xffu);
    p[2] = (u8) ((value >> 16) & 0xffu);
    p[3] = (u8) ((value >> 24) & 0xffu);
    p[4] = (u8) ((value >> 32) & 0xffu);
    p[5] = (u8) ((value >> 40) & 0xffu);
    p[6] = (u8) ((value >> 48) & 0xffu);
    p[7] = (u8) ((value >> 56) & 0xffu);
}
#endif

#if STKWALK_WINDOWS
struct stkwalk_memory_basic_information {
    void  *base_address;
    void  *allocation_base;
    u32    allocation_protect;
    size_t region_size;
    u32    state;
    u32    protect;
    u32    kind;
};

#    if defined(__MINGW32__) || defined(__MINGW64__) || defined(_MSC_VER)
#        define STKWALK_WIN_IMPORT __declspec(dllimport)
#    else
#        define STKWALK_WIN_IMPORT
#    endif

STKWALK_WIN_IMPORT size_t VirtualQuery(const void *address, struct stkwalk_memory_basic_information *buffer,
                                       size_t length);
#endif

#if STKWALK_UNIX
extern int mincore(void *addr, size_t length, unsigned char *vec);
extern int getpagesize(void);
#endif

#if STKWALK_ELF || STKWALK_APPLE_UNWIND || (STKWALK_WINDOWS_UNWIND && !STKWALK_ARCH_AARCH64) ||                        \
        (!STKWALK_WINDOWS_UNWIND && STKWALK_FP_WALK)
static int is_readable(size_t addr) {
#    if STKWALK_UNIX
    int           pagesize = getpagesize();
    size_t        page_size;
    size_t        page;
    unsigned char resident = 0;
    if (pagesize <= 0) {
        return 0;
    }
    page_size = (size_t) pagesize;
    page = addr - (addr % page_size);
    if (mincore((void *) page, page_size, &resident) != 0) {
        return 0;
    }
    return (resident & 1) != 0;
#    elif STKWALK_WINDOWS
    const u32                               mem_commit = 0x1000u;
    const u32                               page_readonly = 0x02u;
    const u32                               page_readwrite = 0x04u;
    const u32                               page_writecopy = 0x08u;
    const u32                               page_execute_read = 0x20u;
    const u32                               page_execute_readwrite = 0x40u;
    const u32                               page_execute_writecopy = 0x80u;
    const u32                               page_guard = 0x100u;
    struct stkwalk_memory_basic_information info;
    size_t                                  written;
    u32                                     protection;
    zero_bytes(&info, sizeof(info));
    written = VirtualQuery((const void *) addr, &info, sizeof(info));
    if (written == 0 || info.state != mem_commit || (info.protect & page_guard) != 0) {
        return 0;
    }
    protection = info.protect & 0xffu;
    return protection == page_readonly || protection == page_readwrite || protection == page_writecopy ||
           protection == page_execute_read || protection == page_execute_readwrite ||
           protection == page_execute_writecopy;
#    else
    (void) addr;
    return 0;
#    endif
}

static int read_word(size_t addr, size_t *out) {
    const volatile size_t *ptr;
    if (addr < STKWALK_PAGE_SIZE || (addr % sizeof(size_t)) != 0 || !is_readable(addr)) {
        return 0;
    }
    ptr = (const volatile size_t *) (const void *) addr;
    *out = *ptr;
    return 1;
}
#endif

#if STKWALK_SHARED_WALK
static int capture_arch(regs_t *regs) {
#    if STKWALK_ARCH_X86_64
    size_t  ip = 0;
    size_t  sp = 0;
    size_t *gpr = regs->gpr;
    __asm__ volatile("leaq 0(%%rip), %%rax\n\t"
                     "movq %%rsp, %%rcx\n\t"
                     "movq %%rbp, 48(%%rdi)\n\t"
                     "movq %%rbx, 24(%%rdi)\n\t"
                     "movq %%r12, 96(%%rdi)\n\t"
                     "movq %%r13, 104(%%rdi)\n\t"
                     "movq %%r14, 112(%%rdi)\n\t"
                     "movq %%r15, 120(%%rdi)\n\t"
                     : "=&a"(ip), "=&c"(sp)
                     : "D"(gpr)
                     : "memory");
    regs->gpr[7] = sp;
    regs->gpr[16] = ip;
    regs->ip = ip;
    return 1;
#    elif STKWALK_ARCH_AARCH64
    size_t  ip = 0;
    size_t  sp = 0;
    size_t *gpr = regs->gpr;
    __asm__ volatile("mov x16, %2\n\t"
                     "str x29, [x16, #232]\n\t"
                     "str x30, [x16, #240]\n\t"
                     "str x19, [x16, #152]\n\t"
                     "str x20, [x16, #160]\n\t"
                     "str x21, [x16, #168]\n\t"
                     "str x22, [x16, #176]\n\t"
                     "str x23, [x16, #184]\n\t"
                     "str x24, [x16, #192]\n\t"
                     "str x25, [x16, #200]\n\t"
                     "str x26, [x16, #208]\n\t"
                     "str x27, [x16, #216]\n\t"
                     "str x28, [x16, #224]\n\t"
                     "mov %1, sp\n\t"
                     "adr %0, 1f\n\t"
                     "1:\n\t"
                     : "=&r"(ip), "=&r"(sp)
                     : "r"(gpr)
                     : "x16", "memory");
    regs->gpr[31] = sp;
    regs->ip = ip;
    return 1;
#    else
    (void) regs;
    return 0;
#    endif
}

static int capture_current(unwind_state_t *state) {
    size_t sp_index;
    zero_bytes(state, sizeof(*state));
    if (!capture_arch(&state->regs)) {
        return 0;
    }
#    if STKWALK_ARCH_AARCH64
    sp_index = 31;
#    elif STKWALK_ARCH_X86_64
    sp_index = 7;
#    else
    sp_index = 0;
#    endif
    state->sp = state->regs.gpr[sp_index];
    return 1;
}
#endif

#if STKWALK_SHARED_WALK
static int fp_step(unwind_state_t *state) {
#    if STKWALK_ARCH_X86_64 || STKWALK_ARCH_AARCH64
#        if STKWALK_ARCH_AARCH64
    const size_t fp_index = 29;
    const size_t sp_index = 31;
    const size_t ret_index = 30;
#        else
    const size_t fp_index = 6;
    const size_t sp_index = 7;
    const size_t ret_index = 16;
#        endif
    size_t fp = state->regs.gpr[fp_index];
    size_t sp = state->sp;
    size_t next_fp;
    size_t next_ip;
    size_t next_sp;
    if (fp == 0 || (fp % 16) != 0 || fp < sp) {
        return 0;
    }
    if (fp > STKWALK_SIZE_MAX - 16) {
        return 0;
    }
    if (!read_word(fp, &next_fp) || !read_word(fp + 8, &next_ip)) {
        return 0;
    }
    next_sp = fp + 16;
    if (next_ip == 0 || next_sp <= sp) {
        return 0;
    }
    if (next_fp != 0 && next_fp <= fp) {
        return 0;
    }
    state->regs.gpr[fp_index] = next_fp;
    state->regs.gpr[sp_index] = next_sp;
    state->regs.gpr[ret_index] = next_ip;
    state->regs.ip = next_ip;
    state->sp = next_sp;
    return 1;
#    else
    (void) state;
    return 0;
#    endif
}
#endif

#if STKWALK_ELF || STKWALK_APPLE_UNWIND
#    if STKWALK_SHARED_WALK
static void walk(stkwalk_callback cb, void *context, int (*step_fn)(unwind_state_t *));
#    endif

#    define RULE_SAME_VALUE 0u
#    define RULE_UNDEFINED 1u
#    define RULE_OFFSET 2u
#    define RULE_VAL_OFFSET 3u
#    define RULE_REGISTER 4u
#    define RULE_EXPR 5u
#    define RULE_VAL_EXPR 6u

#    define CFA_REG_OFFSET 0u
#    define CFA_EXPR 1u
#    define CFA_UNDEFINED 2u

typedef struct {
    i64 offset;
    u32 meta;
    u32 aux;
} reg_rule_t;

typedef struct {
    i64 offset;
    u32 meta;
    u32 aux;
} cfa_rule_t;

typedef struct {
    cfa_rule_t cfa;
    reg_rule_t rules[64];
} cf_state_t;

typedef struct {
    u64    code_factor;
    i64    data_factor;
    size_t ret_reg;
    size_t insts_off;
    size_t insts_end;
    u8     fde_enc;
    u8     lsda_enc;
    u8     address_size;
    u8     version;
    int    is_signal;
    int    has_z;
} cie_t;

typedef struct {
    const u8 *data;
    size_t    len;
    size_t    pos;
    size_t    base;
    size_t    datarel_base;
} slice_reader_t;

typedef struct {
    const u8 *data;
    size_t    len;
} byte_view_t;

typedef struct {
    cie_t          cie;
    size_t         initial_location;
    size_t         address_range;
    slice_reader_t insts;
} fde_t;

typedef struct {
    size_t eh_frame_addr;
    size_t eh_frame_len;
    size_t hdr_addr;
    size_t hdr_len;
    int    has_hdr;
    size_t datarel_base;
} unwind_tables_t;

static u32 make_meta(u32 kind, size_t value) { return (kind << 29) | ((u32) value & 0x1fffffffu); }

static u32 meta_kind(u32 meta) { return meta >> 29; }

static size_t meta_value(u32 meta) { return (size_t) (meta & 0x1fffffffu); }

static reg_rule_t reg_rule_make(u32 kind, size_t value, size_t extra, i64 offset) {
    reg_rule_t rule;
    rule.offset = offset;
    rule.meta = make_meta(kind, value);
    rule.aux = (u32) extra;
    return rule;
}

static cfa_rule_t cfa_rule_make(u32 kind, size_t value, size_t extra, i64 offset) {
    cfa_rule_t rule;
    rule.offset = offset;
    rule.meta = make_meta(kind, value);
    rule.aux = (u32) extra;
    return rule;
}

static void cf_state_init(cf_state_t *state) {
    size_t i;
    state->cfa = cfa_rule_make(CFA_UNDEFINED, 0, 0, 0);
    for (i = 0; i < 64; i++) {
        state->rules[i] = reg_rule_make(RULE_SAME_VALUE, 0, 0, 0);
    }
}

static void sr_init(slice_reader_t *r, const u8 *data, size_t len, size_t base, size_t datarel_base) {
    r->data = data;
    r->len = len;
    r->pos = 0;
    r->base = base;
    r->datarel_base = datarel_base;
}

static size_t sr_remaining(const slice_reader_t *r) {
    if (r->pos >= r->len) {
        return 0;
    }
    return r->len - r->pos;
}

static size_t sr_addr(const slice_reader_t *r) { return wrapping_add(r->base, r->pos); }

static int sr_u8(slice_reader_t *r, u8 *out) {
    if (r->pos >= r->len) {
        return 0;
    }
    *out = r->data[r->pos];
    r->pos++;
    return 1;
}

static int sr_u16(slice_reader_t *r, u16 *out) {
    const u8 *p;
    if (r->pos > r->len || r->len - r->pos < 2) {
        return 0;
    }
    p = r->data + r->pos;
    *out = (u16) read_u16(p);
    r->pos += 2;
    return 1;
}

static int sr_u32(slice_reader_t *r, u32 *out) {
    const u8 *p;
    if (r->pos > r->len || r->len - r->pos < 4) {
        return 0;
    }
    p = r->data + r->pos;
    *out = (u32) read_u32(p);
    r->pos += 4;
    return 1;
}

static int sr_u64(slice_reader_t *r, u64 *out) {
    const u8 *p;
    if (r->pos > r->len || r->len - r->pos < 8) {
        return 0;
    }
    p = r->data + r->pos;
    *out = read_u64(p);
    r->pos += 8;
    return 1;
}

static int sr_usize_native(slice_reader_t *r, u8 width, size_t *out) {
    u8  b;
    u16 v16;
    u32 v32;
    u64 v64;
    switch (width) {
        case 8:
            if (!sr_u64(r, &v64)) {
                return 0;
            }
            *out = (size_t) v64;
            return 1;
        case 4:
            if (!sr_u32(r, &v32)) {
                return 0;
            }
            *out = (size_t) v32;
            return 1;
        case 2:
            if (!sr_u16(r, &v16)) {
                return 0;
            }
            *out = (size_t) v16;
            return 1;
        case 1:
            if (!sr_u8(r, &b)) {
                return 0;
            }
            *out = (size_t) b;
            return 1;
        default:
            return 0;
    }
}

static int sr_uleb(slice_reader_t *r, u64 *out) {
    u64 result = 0;
    u32 shift = 0;
    u8  b;
    for (;;) {
        if (!sr_u8(r, &b)) {
            return 0;
        }
        result |= (u64) (b & 0x7fu) << shift;
        if ((b & 0x80u) == 0) {
            break;
        }
        shift += 7;
        if (shift >= 64) {
            return 0;
        }
    }
    *out = result;
    return 1;
}

static int sr_sleb(slice_reader_t *r, i64 *out) {
    u64 result = 0;
    u32 shift = 0;
    u8  b = 0;
    for (;;) {
        if (!sr_u8(r, &b)) {
            return 0;
        }
        result |= (u64) (b & 0x7fu) << shift;
        shift += 7;
        if ((b & 0x80u) == 0) {
            break;
        }
        if (shift >= 64) {
            return 0;
        }
    }
    if (shift < 64 && (b & 0x40u) != 0) {
        result |= (~(u64) 0) << shift;
    }
    *out = i64_from_u64(result);
    return 1;
}

static int sr_cstr(slice_reader_t *r, const u8 **out_ptr, size_t *out_len) {
    size_t start = r->pos;
    u8     b;
    for (;;) {
        if (!sr_u8(r, &b)) {
            return 0;
        }
        if (b == 0) {
            *out_ptr = r->data + start;
            *out_len = r->pos - start - 1;
            return 1;
        }
    }
}

static int sr_read_encoded_raw(slice_reader_t *r, u8 enc, size_t *out) {
    u8     low = enc & 0x0fu;
    u64    v64;
    u16    v16;
    u32    v32;
    i64    s64;
    size_t v;
    switch (low) {
        case 0x00:
            return sr_usize_native(r, (u8) sizeof(size_t), out);
        case 0x01:
            if (!sr_uleb(r, &v64)) {
                return 0;
            }
            *out = (size_t) v64;
            return 1;
        case 0x02:
            if (!sr_u16(r, &v16)) {
                return 0;
            }
            *out = (size_t) v16;
            return 1;
        case 0x03:
            if (!sr_u32(r, &v32)) {
                return 0;
            }
            *out = (size_t) v32;
            return 1;
        case 0x04:
            if (!sr_u64(r, &v64)) {
                return 0;
            }
            *out = (size_t) v64;
            return 1;
        case 0x09:
            if (!sr_sleb(r, &s64)) {
                return 0;
            }
            *out = (size_t) (u64) s64;
            return 1;
        case 0x0a:
            if (!sr_u16(r, &v16)) {
                return 0;
            }
            v = (size_t) v16;
            if ((v16 & 0x8000u) != 0) {
                v |= (size_t) (~((u64) 0xffffu));
            }
            *out = v;
            return 1;
        case 0x0b:
            if (!sr_u32(r, &v32)) {
                return 0;
            }
            v = (size_t) v32;
            if ((v32 & 0x80000000u) != 0) {
                v |= (size_t) (~((u64) 0xffffffffu));
            }
            *out = v;
            return 1;
        case 0x0c:
            if (!sr_u64(r, &v64)) {
                return 0;
            }
            *out = (size_t) v64;
            return 1;
        default:
            return 0;
    }
}

static int sr_read_encoded(slice_reader_t *r, u8 enc, size_t field_addr, size_t *out) {
    size_t raw;
    size_t value;
    if (enc == 0xffu) {
        return 0;
    }
    if ((enc & 0x7fu) == 0x50u) {
        size_t align = sizeof(size_t);
        size_t rem;
        if (r->pos > r->len) {
            return 0;
        }
        rem = sr_addr(r) % align;
        if (rem != 0) {
            size_t skip = align - rem;
            if (skip > r->len - r->pos) {
                return 0;
            }
            r->pos += skip;
        }
        field_addr = sr_addr(r);
    }
    if (!sr_read_encoded_raw(r, enc, &raw)) {
        return 0;
    }
    switch (enc & 0x70u) {
        case 0x00:
            value = raw;
            break;
        case 0x10:
            value = wrapping_add(raw, field_addr);
            break;
        case 0x30:
            if (r->datarel_base == 0) {
                return 0;
            }
            value = wrapping_add(raw, r->datarel_base);
            break;
        case 0x50:
            value = raw;
            break;
        default:
            return 0;
    }
    if ((enc & 0x80u) != 0) {
        if (!read_word(value, &value)) {
            return 0;
        }
    }
    *out = value;
    return 1;
}

static int parse_cie(slice_reader_t *r, size_t entry_end, cie_t *out) {
    u8        version;
    const u8 *aug;
    size_t    aug_len;
    u8        address_size = (u8) sizeof(size_t);
    u64       code_factor;
    i64       data_factor;
    u64       ret_reg_u64;
    u8        fde_enc = 0x00;
    u8        lsda_enc = 0xff;
    int       is_signal = 0;
    int       has_z;
    size_t    i;
    size_t    insts_off;
    size_t    insts_end;

    if (!sr_u8(r, &version)) {
        return 0;
    }
    if (version != 1 && version != 3 && version != 4) {
        return 0;
    }
    if (!sr_cstr(r, &aug, &aug_len)) {
        return 0;
    }
    if (version >= 4) {
        u8 segment_size;
        if (!sr_u8(r, &address_size) || !sr_u8(r, &segment_size)) {
            return 0;
        }
        if (segment_size != 0) {
            return 0;
        }
    }
    if (!sr_uleb(r, &code_factor) || !sr_sleb(r, &data_factor) || !sr_uleb(r, &ret_reg_u64)) {
        return 0;
    }

    has_z = aug_len > 0 && aug[0] == 'z';
    if (has_z) {
        u64    aug_data_len64;
        size_t aug_data_len;
        size_t aug_start;
        size_t aug_end;
        if (!sr_uleb(r, &aug_data_len64)) {
            return 0;
        }
        aug_data_len = (size_t) aug_data_len64;
        aug_start = r->pos;
        if (add_overflow(aug_start, aug_data_len, &aug_end)) {
            return 0;
        }
        if (aug_end > entry_end || aug_end > r->len) {
            return 0;
        }
        for (i = 1; i < aug_len; i++) {
            u8 c = aug[i];
            if (c == 'S') {
                is_signal = 1;
            } else if (c == 'R') {
                if (!sr_u8(r, &fde_enc)) {
                    return 0;
                }
            } else if (c == 'L') {
                if (!sr_u8(r, &lsda_enc)) {
                    return 0;
                }
            } else if (c == 'P') {
                u8     enc;
                size_t field;
                size_t dummy;
                if (!sr_u8(r, &enc)) {
                    return 0;
                }
                field = sr_addr(r);
                if (!sr_read_encoded(r, enc, field, &dummy)) {
                    return 0;
                }
            }
            if (r->pos > aug_end) {
                return 0;
            }
        }
        r->pos = aug_end;
    } else {
        for (i = 0; i < aug_len; i++) {
            u8 c = aug[i];
            if (c == 'S') {
                is_signal = 1;
            } else if (c == 'R') {
                if (!sr_u8(r, &fde_enc)) {
                    return 0;
                }
            } else if (c == 'L') {
                if (!sr_u8(r, &lsda_enc)) {
                    return 0;
                }
            } else if (c == 'P') {
                u8     enc;
                size_t field;
                size_t dummy;
                if (!sr_u8(r, &enc)) {
                    return 0;
                }
                field = sr_addr(r);
                if (!sr_read_encoded(r, enc, field, &dummy)) {
                    return 0;
                }
            }
        }
    }

    insts_off = r->pos;
    insts_end = entry_end < r->len ? entry_end : r->len;
    if (insts_off > insts_end) {
        return 0;
    }
    out->code_factor = code_factor;
    out->data_factor = data_factor;
    out->ret_reg = (size_t) ret_reg_u64;
    out->fde_enc = fde_enc;
    out->lsda_enc = lsda_enc;
    out->address_size = address_size;
    out->version = version;
    out->is_signal = is_signal;
    out->has_z = has_z;
    out->insts_off = insts_off;
    out->insts_end = insts_end;
    return 1;
}

static int parse_fde(slice_reader_t *r, size_t entry_end, const cie_t *cie, fde_t *out) {
    size_t loc_field;
    size_t initial_location;
    size_t address_range;
    size_t insts_off;
    size_t insts_end;

    loc_field = sr_addr(r);
    if (!sr_read_encoded(r, cie->fde_enc, loc_field, &initial_location)) {
        return 0;
    }
    if (!sr_read_encoded_raw(r, cie->fde_enc, &address_range)) {
        return 0;
    }

    if (cie->has_z) {
        u64    aug_len64;
        size_t aug_len;
        size_t aug_start;
        size_t aug_end;
        if (!sr_uleb(r, &aug_len64)) {
            return 0;
        }
        aug_len = (size_t) aug_len64;
        aug_start = r->pos;
        if (add_overflow(aug_start, aug_len, &aug_end)) {
            return 0;
        }
        if (aug_end > entry_end || aug_end > r->len) {
            return 0;
        }
        if (cie->lsda_enc != 0xffu) {
            size_t field = sr_addr(r);
            size_t dummy;
            if (!sr_read_encoded(r, cie->lsda_enc, field, &dummy)) {
                return 0;
            }
        }
        if (r->pos > aug_end) {
            return 0;
        }
        r->pos = aug_end;
    } else if (cie->lsda_enc != 0xffu) {
        size_t field = sr_addr(r);
        size_t dummy;
        if (!sr_read_encoded(r, cie->lsda_enc, field, &dummy)) {
            return 0;
        }
    }

    insts_off = r->pos;
    insts_end = entry_end < r->len ? entry_end : r->len;
    if (insts_off > insts_end || insts_off > r->len) {
        return 0;
    }
    out->cie = *cie;
    out->initial_location = initial_location;
    out->address_range = address_range;
    sr_init(&out->insts, r->data, insts_end, r->base, r->datarel_base);
    out->insts.pos = insts_off;
    return 1;
}

static int fde_contains(const fde_t *fde, size_t ip) {
    size_t start;
    size_t end;
    if (fde->address_range == 0) {
        return 0;
    }
    start = fde->initial_location;
    if (fde->address_range > STKWALK_SIZE_MAX - start) {
        return 0;
    }
    end = start + fde->address_range;
    return ip >= start && ip < end;
}

static int entry_offsets(size_t entry_start, const u8 *data, size_t data_len, size_t *body_out, size_t *end_out,
                         int *is_cie_out) {
    u32    first;
    size_t body;
    size_t end;
    if (entry_start > data_len || data_len - entry_start < 4) {
        return 0;
    }
    first = (u32) read_u32(data + entry_start);
    if (first == 0xffffffffu) {
        size_t after_length;
        u64    len64;
        u64    id;
        if (entry_start > data_len - 4) {
            return 0;
        }
        after_length = entry_start + 4;
        if (data_len - after_length < 8) {
            return 0;
        }
        len64 = read_u64(data + after_length);
        if (len64 == 0 || len64 > (u64) STKWALK_MAX_ENTRY_LEN) {
            return 0;
        }
        body = after_length + 8;
        if (add_overflow(body, (size_t) len64, &end) || end > data_len) {
            return 0;
        }
        if (end - body < 8) {
            return 0;
        }
        id = read_u64(data + body);
        *body_out = body;
        *end_out = end;
        *is_cie_out = id == 0;
        return 1;
    }
    if (first == 0 || (size_t) first > STKWALK_MAX_ENTRY_LEN) {
        return 0;
    }
    body = entry_start + 4;
    if (add_overflow(body, (size_t) first, &end) || end > data_len) {
        return 0;
    }
    if (end - body < 4) {
        return 0;
    }
    *body_out = body;
    *end_out = end;
    *is_cie_out = read_u32(data + body) == 0;
    return 1;
}

static int scan_eh_frame(const u8 *data, size_t data_len, size_t base, size_t datarel_base, size_t ip, fde_t *out) {
    size_t off = 0;
    while (off <= data_len && data_len - off >= 4) {
        size_t body;
        size_t end;
        int    is_cie;
        if (read_u32(data + off) == 0) {
            break;
        }
        if (!entry_offsets(off, data, data_len, &body, &end, &is_cie)) {
            break;
        }
        if (end <= off) {
            break;
        }
        if (!is_cie) {
            slice_reader_t idr;
            slice_reader_t cr;
            slice_reader_t fr;
            size_t         cie_ptr;
            size_t         cie_ptr_field = body;
            size_t         cie_start;
            size_t         cie_body;
            size_t         cie_end;
            int            cie_is_cie;
            size_t         id_size;
            size_t         ptr_size;
            cie_t          cie;
            fde_t          fde;
            sr_init(&idr, data, data_len, base, datarel_base);
            idr.pos = body;
            ptr_size = read_u32(data + off) == 0xffffffffu ? 8u : 4u;
            if (!sr_usize_native(&idr, (u8) ptr_size, &cie_ptr)) {
                break;
            }
            if (cie_ptr > cie_ptr_field) {
                off = end;
                continue;
            }
            cie_start = cie_ptr_field - cie_ptr;
            if (!entry_offsets(cie_start, data, data_len, &cie_body, &cie_end, &cie_is_cie) || !cie_is_cie) {
                off = end;
                continue;
            }
            (void) cie_body;
            if (cie_start > data_len || data_len - cie_start < 4) {
                off = end;
                continue;
            }
            id_size = read_u32(data + cie_start) == 0xffffffffu ? 20u : 8u;
            if (id_size > data_len - cie_start) {
                off = end;
                continue;
            }
            sr_init(&cr, data, data_len, base, datarel_base);
            cr.pos = cie_start + id_size;
            if (!parse_cie(&cr, cie_end, &cie)) {
                off = end;
                continue;
            }
            if (data_len < ptr_size || body > data_len - ptr_size) {
                return 0;
            }
            sr_init(&fr, data, data_len, base, datarel_base);
            fr.pos = body + ptr_size;
            if (!parse_fde(&fr, end, &cie, &fde)) {
                off = end;
                continue;
            }
            if (fde_contains(&fde, ip)) {
                *out = fde;
                return 1;
            }
        }
        off = end;
    }
    return 0;
}

static int fixed_encoded_size(u8 enc, size_t *out) {
    switch (enc & 0x0fu) {
        case 0x02:
        case 0x0a:
            *out = 2;
            return 1;
        case 0x03:
        case 0x0b:
            *out = 4;
            return 1;
        case 0x04:
        case 0x0c:
            *out = 8;
            return 1;
        case 0x00:
            *out = sizeof(size_t);
            return 1;
        default:
            return 0;
    }
}

static int hdr_find_fde(const unwind_tables_t *tables, size_t ip, byte_view_t frame, fde_t *out) {
    const u8      *hdr;
    slice_reader_t r;
    u8             eh_frame_ptr_enc;
    u8             fde_count_enc;
    u8             table_enc;
    size_t         field;
    size_t         dummy;
    size_t         count;
    size_t         entry_size;
    size_t         doubled;
    size_t         table_bytes;
    const u8      *table;
    size_t         table_base;
    size_t         lo;
    size_t         hi;
    size_t         best = 0;
    int            have_best = 0;
    size_t         idx;
    size_t         fde_addr;
    size_t         frame_addr;
    size_t         off;
    size_t         body;
    size_t         end;
    int            is_cie;
    size_t         ptr_size;
    slice_reader_t idr;
    size_t         cie_ptr;
    size_t         cie_ptr_field;
    size_t         cie_start;
    size_t         cie_body;
    size_t         cie_end;
    int            cie_is_cie;
    size_t         id_size;
    slice_reader_t cr;
    slice_reader_t fr;
    cie_t          cie;
    fde_t          fde;

    if (!tables->has_hdr || tables->hdr_len < 4 || tables->hdr_addr < STKWALK_PAGE_SIZE) {
        return 0;
    }
    if (!is_readable(tables->hdr_addr)) {
        return 0;
    }
    hdr = (const u8 *) (const void *) tables->hdr_addr;
    if (hdr[0] != 1) {
        return 0;
    }
    eh_frame_ptr_enc = hdr[1];
    fde_count_enc = hdr[2];
    table_enc = hdr[3];

    sr_init(&r, hdr + 4, tables->hdr_len - 4, tables->hdr_addr + 4, tables->hdr_addr);
    field = sr_addr(&r);
    if (!sr_read_encoded(&r, eh_frame_ptr_enc, field, &dummy)) {
        return 0;
    }
    field = sr_addr(&r);
    if (!sr_read_encoded(&r, fde_count_enc, field, &count)) {
        return 0;
    }
    if (count > ((size_t) 1 << 24)) {
        count = (size_t) 1 << 24;
    }
    if (!fixed_encoded_size(table_enc, &entry_size)) {
        return 0;
    }
    if (mul_overflow(entry_size, 2, &doubled) || mul_overflow(count, doubled, &table_bytes)) {
        return 0;
    }
    if (sr_remaining(&r) < table_bytes) {
        return 0;
    }
    table = hdr + 4 + r.pos;
    table_base = tables->hdr_addr + 4 + r.pos;

    lo = 0;
    hi = count;
    while (lo < hi) {
        size_t         mid = lo + (hi - lo) / 2;
        slice_reader_t er;
        size_t         loc_field;
        size_t         loc;
        sr_init(&er, table, table_bytes, table_base, tables->hdr_addr);
        er.pos = mid * doubled;
        loc_field = sr_addr(&er);
        if (!sr_read_encoded(&er, table_enc, loc_field, &loc)) {
            return 0;
        }
        if (loc <= ip) {
            best = mid;
            have_best = 1;
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (!have_best) {
        return 0;
    }
    idx = best;
    {
        slice_reader_t er;
        size_t         loc_field;
        size_t         fde_field;
        sr_init(&er, table, table_bytes, table_base, tables->hdr_addr);
        er.pos = idx * doubled;
        loc_field = sr_addr(&er);
        if (!sr_read_encoded(&er, table_enc, loc_field, &dummy)) {
            return 0;
        }
        fde_field = sr_addr(&er);
        if (!sr_read_encoded(&er, table_enc, fde_field, &fde_addr)) {
            return 0;
        }
    }

    frame_addr = tables->eh_frame_addr;
    if (fde_addr < frame_addr) {
        return 0;
    }
    off = fde_addr - frame_addr;
    if (off >= frame.len) {
        return 0;
    }
    if (!entry_offsets(off, frame.data, frame.len, &body, &end, &is_cie) || is_cie) {
        return 0;
    }
    sr_init(&idr, frame.data, frame.len, frame_addr, tables->datarel_base);
    idr.pos = body;
    ptr_size = read_u32(frame.data + off) == 0xffffffffu ? 8u : 4u;
    if (!sr_usize_native(&idr, (u8) ptr_size, &cie_ptr)) {
        return 0;
    }
    cie_ptr_field = body;
    if (cie_ptr > cie_ptr_field) {
        return 0;
    }
    cie_start = cie_ptr_field - cie_ptr;
    if (!entry_offsets(cie_start, frame.data, frame.len, &cie_body, &cie_end, &cie_is_cie) || !cie_is_cie) {
        return 0;
    }
    (void) cie_body;
    if (cie_start > frame.len || frame.len - cie_start < 4) {
        return 0;
    }
    id_size = read_u32(frame.data + cie_start) == 0xffffffffu ? 20u : 8u;
    if (id_size > frame.len - cie_start) {
        return 0;
    }
    sr_init(&cr, frame.data, frame.len, frame_addr, tables->datarel_base);
    cr.pos = cie_start + id_size;
    if (!parse_cie(&cr, cie_end, &cie)) {
        return 0;
    }
    if (frame.len < ptr_size || body > frame.len - ptr_size) {
        return 0;
    }
    sr_init(&fr, frame.data, frame.len, frame_addr, tables->datarel_base);
    fr.pos = body + ptr_size;
    if (!parse_fde(&fr, end, &cie, &fde)) {
        return 0;
    }
    if (!fde_contains(&fde, ip)) {
        return 0;
    }
    *out = fde;
    return 1;
}

static int find_fde(const unwind_tables_t *tables, byte_view_t frame, size_t ip, fde_t *out) {
    if (hdr_find_fde(tables, ip, frame, out)) {
        return 1;
    }
    return scan_eh_frame(frame.data, frame.len, tables->eh_frame_addr, tables->datarel_base, ip, out);
}
static size_t sign_extend_bits(u64 value, unsigned bits) {
    u64 sign = (u64) 1 << (bits - 1);
    u64 mask = ((u64) 1 << bits) - 1;
    if ((value & sign) != 0) {
        value |= ~mask;
    }
    return (size_t) value;
}

static i64 wrap_i64_mul(i64 a, i64 b) { return i64_from_u64((u64) a * (u64) b); }

static int expr_push(size_t stack[STKWALK_EXPR_STACK_LIMIT], size_t *sp, size_t value) {
    if (*sp >= STKWALK_EXPR_STACK_LIMIT) {
        return 0;
    }
    stack[*sp] = value;
    (*sp)++;
    return 1;
}

static int expr_cmp_pop(size_t stack[STKWALK_EXPR_STACK_LIMIT], size_t *sp, u8 op) {
    size_t a;
    size_t b;
    int    result;
    if (*sp < 2) {
        return 0;
    }
    a = stack[*sp - 2];
    b = stack[*sp - 1];
    if (op == 0x29) {
        result = a == b;
    } else if (op == 0x2e) {
        result = a != b;
    } else if (op == 0x2a) {
        result = to_sword(a) >= to_sword(b);
    } else if (op == 0x2b) {
        result = to_sword(a) > to_sword(b);
    } else if (op == 0x2c) {
        result = to_sword(a) <= to_sword(b);
    } else {
        result = to_sword(a) < to_sword(b);
    }
    stack[*sp - 2] = result ? 1u : 0u;
    (*sp)--;
    return 1;
}

static size_t arithmetic_shift_right(size_t value, size_t amount) {
    unsigned bits = (unsigned) (sizeof(size_t) * 8);
    unsigned shift = (unsigned) (amount & (size_t) (bits - 1));
    if (shift == 0) {
        return value;
    }
    if ((value >> (bits - 1)) == 0) {
        return value >> shift;
    }
    return (value >> shift) | ((~(size_t) 0) << (bits - shift));
}

static int eval_expr(const u8 *data, size_t len, size_t base, const size_t regs[64], size_t cfa, u8 address_size,
                     size_t *out) {
    slice_reader_t r;
    size_t         stack[STKWALK_EXPR_STACK_LIMIT];
    size_t         sp = 0;

    sr_init(&r, data, len, base, 0);
    while (sr_remaining(&r) > 0) {
        u8 op;
        if (!sr_u8(&r, &op)) {
            return 0;
        }
        switch (op) {
            case 0x03: {
                size_t v;
                if (!sr_usize_native(&r, address_size, &v) || !expr_push(stack, &sp, v)) {
                    return 0;
                }
                break;
            }
            case 0x06: {
                size_t a;
                size_t v;
                if (sp == 0) {
                    return 0;
                }
                a = stack[sp - 1];
                if (!read_word(a, &v)) {
                    return 0;
                }
                stack[sp - 1] = v;
                break;
            }
            case 0x08: {
                u8 v;
                if (!sr_u8(&r, &v) || !expr_push(stack, &sp, (size_t) v)) {
                    return 0;
                }
                break;
            }
            case 0x09: {
                u8 v;
                if (!sr_u8(&r, &v) || !expr_push(stack, &sp, sign_extend_bits((u64) v, 8))) {
                    return 0;
                }
                break;
            }
            case 0x0a: {
                u16 v;
                if (!sr_u16(&r, &v) || !expr_push(stack, &sp, (size_t) v)) {
                    return 0;
                }
                break;
            }
            case 0x0b: {
                u16 v;
                if (!sr_u16(&r, &v) || !expr_push(stack, &sp, sign_extend_bits((u64) v, 16))) {
                    return 0;
                }
                break;
            }
            case 0x0c: {
                u32 v;
                if (!sr_u32(&r, &v) || !expr_push(stack, &sp, (size_t) v)) {
                    return 0;
                }
                break;
            }
            case 0x0d: {
                u32 v;
                if (!sr_u32(&r, &v) || !expr_push(stack, &sp, sign_extend_bits((u64) v, 32))) {
                    return 0;
                }
                break;
            }
            case 0x0e: {
                u64 v;
                if (!sr_u64(&r, &v) || !expr_push(stack, &sp, (size_t) v)) {
                    return 0;
                }
                break;
            }
            case 0x0f: {
                u64 v;
                if (!sr_u64(&r, &v) || !expr_push(stack, &sp, (size_t) v)) {
                    return 0;
                }
                break;
            }
            case 0x10: {
                u64 v;
                if (!sr_uleb(&r, &v) || !expr_push(stack, &sp, (size_t) v)) {
                    return 0;
                }
                break;
            }
            case 0x11: {
                i64 v;
                if (!sr_sleb(&r, &v) || !expr_push(stack, &sp, (size_t) (u64) v)) {
                    return 0;
                }
                break;
            }
            case 0x12: {
                size_t v;
                if (sp == 0) {
                    return 0;
                }
                v = stack[sp - 1];
                if (!expr_push(stack, &sp, v)) {
                    return 0;
                }
                break;
            }
            case 0x13:
                if (sp == 0) {
                    return 0;
                }
                sp--;
                break;
            case 0x14: {
                size_t v;
                if (sp < 2) {
                    return 0;
                }
                v = stack[sp - 2];
                if (!expr_push(stack, &sp, v)) {
                    return 0;
                }
                break;
            }
            case 0x15: {
                u8     index;
                size_t v;
                if (!sr_u8(&r, &index) || (size_t) index >= sp) {
                    return 0;
                }
                v = stack[sp - 1 - (size_t) index];
                if (!expr_push(stack, &sp, v)) {
                    return 0;
                }
                break;
            }
            case 0x16: {
                size_t tmp;
                if (sp < 2) {
                    return 0;
                }
                tmp = stack[sp - 1];
                stack[sp - 1] = stack[sp - 2];
                stack[sp - 2] = tmp;
                break;
            }
            case 0x17: {
                size_t tmp;
                if (sp < 3) {
                    return 0;
                }
                tmp = stack[sp - 1];
                stack[sp - 1] = stack[sp - 2];
                stack[sp - 2] = stack[sp - 3];
                stack[sp - 3] = tmp;
                break;
            }
            case 0x19: {
                size_t v;
                if (sp == 0) {
                    return 0;
                }
                v = stack[sp - 1];
                if (to_sword(v) < 0) {
                    v = wrapping_sub(0, v);
                }
                stack[sp - 1] = v;
                break;
            }
            case 0x1a:
                if (sp < 2) {
                    return 0;
                }
                stack[sp - 2] &= stack[sp - 1];
                sp--;
                break;
            case 0x1b: {
                sword_t a;
                sword_t b;
                sword_t result;
                if (sp < 2) {
                    return 0;
                }
                a = to_sword(stack[sp - 2]);
                b = to_sword(stack[sp - 1]);
                if (b == 0) {
                    return 0;
                }
                if (a == to_sword((size_t) 1 << (sizeof(size_t) * 8 - 1)) && b == (sword_t) -1) {
                    result = a;
                } else {
                    result = a / b;
                }
                stack[sp - 2] = from_sword(result);
                sp--;
                break;
            }
            case 0x1c:
                if (sp < 2) {
                    return 0;
                }
                stack[sp - 2] = wrapping_sub(stack[sp - 2], stack[sp - 1]);
                sp--;
                break;
            case 0x1d: {
                sword_t a;
                sword_t b;
                sword_t result;
                if (sp < 2) {
                    return 0;
                }
                a = to_sword(stack[sp - 2]);
                b = to_sword(stack[sp - 1]);
                if (b == 0) {
                    return 0;
                }
                if (a == to_sword((size_t) 1 << (sizeof(size_t) * 8 - 1)) && b == (sword_t) -1) {
                    result = 0;
                } else {
                    result = a % b;
                }
                stack[sp - 2] = from_sword(result);
                sp--;
                break;
            }
            case 0x1e:
                if (sp < 2) {
                    return 0;
                }
                stack[sp - 2] = wrapping_mul(stack[sp - 2], stack[sp - 1]);
                sp--;
                break;
            case 0x1f:
                if (sp == 0) {
                    return 0;
                }
                stack[sp - 1] = wrapping_sub(0, stack[sp - 1]);
                break;
            case 0x20:
                if (sp == 0) {
                    return 0;
                }
                stack[sp - 1] = ~stack[sp - 1];
                break;
            case 0x21:
                if (sp < 2) {
                    return 0;
                }
                stack[sp - 2] |= stack[sp - 1];
                sp--;
                break;
            case 0x22:
                if (sp < 2) {
                    return 0;
                }
                stack[sp - 2] = wrapping_add(stack[sp - 2], stack[sp - 1]);
                sp--;
                break;
            case 0x23: {
                u64 c;
                if (!sr_uleb(&r, &c) || sp == 0) {
                    return 0;
                }
                stack[sp - 1] = wrapping_add(stack[sp - 1], (size_t) c);
                break;
            }
            case 0x24: {
                size_t amount;
                if (sp < 2) {
                    return 0;
                }
                amount = stack[sp - 1] & (sizeof(size_t) * 8 - 1);
                stack[sp - 2] = stack[sp - 2] << amount;
                sp--;
                break;
            }
            case 0x25: {
                size_t amount;
                if (sp < 2) {
                    return 0;
                }
                amount = stack[sp - 1] & (sizeof(size_t) * 8 - 1);
                stack[sp - 2] = stack[sp - 2] >> amount;
                sp--;
                break;
            }
            case 0x26: {
                size_t amount;
                if (sp < 2) {
                    return 0;
                }
                amount = stack[sp - 1];
                stack[sp - 2] = arithmetic_shift_right(stack[sp - 2], amount);
                sp--;
                break;
            }
            case 0x27:
                if (sp < 2) {
                    return 0;
                }
                stack[sp - 2] ^= stack[sp - 1];
                sp--;
                break;
            case 0x28:
            case 0x2f: {
                u16     raw_off;
                sword_t off;
                i64     target;
                if (!sr_u16(&r, &raw_off)) {
                    return 0;
                }
                if (op == 0x28) {
                    int cond;
                    if (sp == 0) {
                        return 0;
                    }
                    cond = stack[sp - 1] != 0;
                    sp--;
                    if (!cond) {
                        break;
                    }
                }
                if ((raw_off & 0x8000u) != 0) {
                    off = (sword_t) ((i64) raw_off - 65536);
                } else {
                    off = (sword_t) raw_off;
                }
                target = (i64) r.pos + (i64) off;
                if (target < 0 || (u64) target > (u64) len) {
                    return 0;
                }
                r.pos = (size_t) target;
                break;
            }
            case 0x29:
            case 0x2a:
            case 0x2b:
            case 0x2c:
            case 0x2d:
            case 0x2e:
                if (!expr_cmp_pop(stack, &sp, op)) {
                    return 0;
                }
                break;
            case 0x30:
            case 0x31:
            case 0x32:
            case 0x33:
            case 0x34:
            case 0x35:
            case 0x36:
            case 0x37:
            case 0x38:
            case 0x39:
            case 0x3a:
            case 0x3b:
            case 0x3c:
            case 0x3d:
            case 0x3e:
            case 0x3f:
            case 0x40:
            case 0x41:
            case 0x42:
            case 0x43:
            case 0x44:
            case 0x45:
            case 0x46:
            case 0x47:
            case 0x48:
            case 0x49:
            case 0x4a:
            case 0x4b:
            case 0x4c:
            case 0x4d:
            case 0x4e:
            case 0x4f:
                if (!expr_push(stack, &sp, (size_t) (op - 0x30u))) {
                    return 0;
                }
                break;
            default:
                if (op >= 0x50u && op <= 0x6fu) {
                    size_t reg = (size_t) (op - 0x50u);
                    if (!expr_push(stack, &sp, regs[reg])) {
                        return 0;
                    }
                } else if (op >= 0x70u && op <= 0x8fu) {
                    size_t reg = (size_t) (op - 0x70u);
                    i64    off;
                    size_t v;
                    if (!sr_sleb(&r, &off)) {
                        return 0;
                    }
                    v = (size_t) ((u64) regs[reg] + (u64) off);
                    if (!expr_push(stack, &sp, v)) {
                        return 0;
                    }
                } else if (op == 0x90u) {
                    u64 reg;
                    if (!sr_uleb(&r, &reg) || reg >= 64 || !expr_push(stack, &sp, regs[reg])) {
                        return 0;
                    }
                } else if (op == 0x91u) {
                    i64    off;
                    size_t v;
                    if (!sr_sleb(&r, &off)) {
                        return 0;
                    }
                    v = (size_t) ((u64) cfa + (u64) off);
                    if (!expr_push(stack, &sp, v)) {
                        return 0;
                    }
                } else if (op == 0x92u) {
                    u64    reg;
                    i64    off;
                    size_t v;
                    if (!sr_uleb(&r, &reg) || !sr_sleb(&r, &off) || reg >= 64) {
                        return 0;
                    }
                    v = (size_t) ((u64) regs[reg] + (u64) off);
                    if (!expr_push(stack, &sp, v)) {
                        return 0;
                    }
                } else if (op == 0x94u) {
                    u8     size;
                    size_t addr;
                    size_t n;
                    u64    v = 0;
                    size_t i;
                    if (!sr_u8(&r, &size) || sp == 0) {
                        return 0;
                    }
                    if (size == 0) {
                        stack[sp - 1] = 0;
                        break;
                    }
                    addr = stack[sp - 1];
                    if (addr < STKWALK_PAGE_SIZE) {
                        return 0;
                    }
                    n = (size_t) size;
                    if (n > 8) {
                        n = 8;
                    }
                    if (addr > STKWALK_SIZE_MAX - (n - 1)) {
                        return 0;
                    }
                    for (i = 0; i < n; i++) {
                        const volatile u8 *byte;
                        if (!is_readable(addr + i)) {
                            return 0;
                        }
                        byte = (const volatile u8 *) (const void *) (addr + i);
#    if STKWALK_BIG_ENDIAN
                        v = (v << 8) | (u64) (*byte);
#    else
                        v |= (u64) (*byte) << (8 * i);
#    endif
                    }
                    stack[sp - 1] = (size_t) v;
                } else if (op == 0x96u) {
                    /* DW_OP_nop */
                } else if (op == 0x9cu) {
                    if (!expr_push(stack, &sp, cfa)) {
                        return 0;
                    }
                } else {
                    return 0;
                }
                break;
        }
    }
    if (sp == 0) {
        return 0;
    }
    *out = stack[sp - 1];
    return 1;
}

static int expr_range_ok(size_t frame_len, size_t start, size_t end, size_t *end_out) {
    if (end > frame_len) {
        end = frame_len;
    }
    if (start > end || start > frame_len) {
        return 0;
    }
    *end_out = end;
    return 1;
}

static int exec_cfa(slice_reader_t *reader, cf_state_t *state, const cf_state_t *base_state, cf_state_t *state_stack,
                    size_t *stack_len, u64 code_factor, i64 data_factor, u8 fde_enc, size_t loc_in, size_t target,
                    int tracking, size_t *loc_out) {
    size_t loc = loc_in;

    while (sr_remaining(reader) > 0) {
        u8     op;
        u8     short_hi;
        size_t short_reg;
        if (tracking && loc > target) {
            break;
        }
        if (!sr_u8(reader, &op)) {
            return 0;
        }
        short_hi = op & 0xc0u;
        short_reg = (size_t) (op & 0x3fu);
        if (short_hi == 0x40u) {
            loc = wrapping_add(loc, wrapping_mul(short_reg, (size_t) code_factor));
            continue;
        }
        if (short_hi == 0x80u) {
            u64 off;
            if (!sr_uleb(reader, &off)) {
                return 0;
            }
            state->rules[short_reg] = reg_rule_make(RULE_OFFSET, 0, 0, wrap_i64_mul(i64_from_u64(off), data_factor));
            continue;
        }
        if (short_hi == 0xc0u) {
            state->rules[short_reg] = base_state->rules[short_reg];
            continue;
        }
        switch (op) {
            case 0x00:
                break;
            case 0x01: {
                size_t field = sr_addr(reader);
                if (!sr_read_encoded(reader, fde_enc, field, &loc)) {
                    return 0;
                }
                break;
            }
            case 0x02: {
                u8 factor;
                if (!sr_u8(reader, &factor)) {
                    return 0;
                }
                loc = wrapping_add(loc, wrapping_mul((size_t) factor, (size_t) code_factor));
                break;
            }
            case 0x03: {
                u16 factor;
                if (!sr_u16(reader, &factor)) {
                    return 0;
                }
                loc = wrapping_add(loc, wrapping_mul((size_t) factor, (size_t) code_factor));
                break;
            }
            case 0x04: {
                u32 factor;
                if (!sr_u32(reader, &factor)) {
                    return 0;
                }
                loc = wrapping_add(loc, wrapping_mul((size_t) factor, (size_t) code_factor));
                break;
            }
            case 0x05: {
                u64 reg;
                u64 off;
                if (!sr_uleb(reader, &reg) || !sr_uleb(reader, &off)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                state->rules[reg] = reg_rule_make(RULE_OFFSET, 0, 0, wrap_i64_mul(i64_from_u64(off), data_factor));
                break;
            }
            case 0x06: {
                u64 reg;
                if (!sr_uleb(reader, &reg)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                state->rules[reg] = base_state->rules[reg];
                break;
            }
            case 0x07: {
                u64 reg;
                if (!sr_uleb(reader, &reg)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                state->rules[reg] = reg_rule_make(RULE_UNDEFINED, 0, 0, 0);
                break;
            }
            case 0x08: {
                u64 reg;
                if (!sr_uleb(reader, &reg)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                state->rules[reg] = reg_rule_make(RULE_SAME_VALUE, 0, 0, 0);
                break;
            }
            case 0x09: {
                u64 reg;
                u64 src;
                if (!sr_uleb(reader, &reg) || !sr_uleb(reader, &src)) {
                    return 0;
                }
                if (reg >= 64 || src >= 64) {
                    return 0;
                }
                state->rules[reg] = reg_rule_make(RULE_REGISTER, (size_t) src, 0, 0);
                break;
            }
            case 0x0a:
                if (*stack_len >= STKWALK_STATE_STACK_LIMIT) {
                    return 0;
                }
                state_stack[*stack_len] = *state;
                (*stack_len)++;
                break;
            case 0x0b:
                if (*stack_len == 0) {
                    return 0;
                }
                (*stack_len)--;
                *state = state_stack[*stack_len];
                break;
            case 0x0c: {
                u64 reg;
                u64 off;
                if (!sr_uleb(reader, &reg) || !sr_uleb(reader, &off)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                state->cfa = cfa_rule_make(CFA_REG_OFFSET, (size_t) reg, 0, i64_from_u64(off));
                break;
            }
            case 0x0d: {
                u64 reg;
                i64 off = 0;
                if (!sr_uleb(reader, &reg)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                if (meta_kind(state->cfa.meta) == CFA_REG_OFFSET) {
                    off = state->cfa.offset;
                }
                state->cfa = cfa_rule_make(CFA_REG_OFFSET, (size_t) reg, 0, off);
                break;
            }
            case 0x0e: {
                u64    off;
                size_t reg;
                if (!sr_uleb(reader, &off)) {
                    return 0;
                }
                if (meta_kind(state->cfa.meta) != CFA_REG_OFFSET) {
                    return 0;
                }
                reg = meta_value(state->cfa.meta);
                state->cfa = cfa_rule_make(CFA_REG_OFFSET, reg, 0, i64_from_u64(off));
                break;
            }
            case 0x0f: {
                u64    len64;
                size_t start;
                size_t end;
                if (!sr_uleb(reader, &len64)) {
                    return 0;
                }
                start = reader->pos;
                if (add_overflow(start, (size_t) len64, &end) || end > reader->len) {
                    return 0;
                }
                if (start > 0x1fffffffu || end > 0xffffffffu) {
                    return 0;
                }
                state->cfa = cfa_rule_make(CFA_EXPR, start, end, 0);
                reader->pos = end;
                break;
            }
            case 0x10: {
                u64    reg;
                u64    len64;
                size_t start;
                size_t end;
                if (!sr_uleb(reader, &reg) || !sr_uleb(reader, &len64)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                start = reader->pos;
                if (add_overflow(start, (size_t) len64, &end) || end > reader->len) {
                    return 0;
                }
                if (start > 0x1fffffffu || end > 0xffffffffu) {
                    return 0;
                }
                state->rules[reg] = reg_rule_make(RULE_EXPR, start, end, 0);
                reader->pos = end;
                break;
            }
            case 0x11: {
                u64 reg;
                i64 off;
                if (!sr_uleb(reader, &reg) || !sr_sleb(reader, &off)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                state->rules[reg] = reg_rule_make(RULE_OFFSET, 0, 0, wrap_i64_mul(off, data_factor));
                break;
            }
            case 0x12: {
                u64 reg;
                i64 off;
                if (!sr_uleb(reader, &reg) || !sr_sleb(reader, &off)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                state->cfa = cfa_rule_make(CFA_REG_OFFSET, (size_t) reg, 0, wrap_i64_mul(off, data_factor));
                break;
            }
            case 0x13: {
                i64    off;
                size_t reg;
                if (!sr_sleb(reader, &off)) {
                    return 0;
                }
                if (meta_kind(state->cfa.meta) != CFA_REG_OFFSET) {
                    return 0;
                }
                reg = meta_value(state->cfa.meta);
                state->cfa = cfa_rule_make(CFA_REG_OFFSET, reg, 0, wrap_i64_mul(off, data_factor));
                break;
            }
            case 0x14: {
                u64 reg;
                u64 off;
                if (!sr_uleb(reader, &reg) || !sr_uleb(reader, &off)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                state->rules[reg] = reg_rule_make(RULE_VAL_OFFSET, 0, 0, wrap_i64_mul(i64_from_u64(off), data_factor));
                break;
            }
            case 0x15: {
                u64 reg;
                i64 off;
                if (!sr_uleb(reader, &reg) || !sr_sleb(reader, &off)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                state->rules[reg] = reg_rule_make(RULE_VAL_OFFSET, 0, 0, wrap_i64_mul(off, data_factor));
                break;
            }
            case 0x16: {
                u64    reg;
                u64    len64;
                size_t start;
                size_t end;
                if (!sr_uleb(reader, &reg) || !sr_uleb(reader, &len64)) {
                    return 0;
                }
                if (reg >= 64) {
                    return 0;
                }
                start = reader->pos;
                if (add_overflow(start, (size_t) len64, &end) || end > reader->len) {
                    return 0;
                }
                if (start > 0x1fffffffu || end > 0xffffffffu) {
                    return 0;
                }
                state->rules[reg] = reg_rule_make(RULE_VAL_EXPR, start, end, 0);
                reader->pos = end;
                break;
            }
            case 0x2d:
                break;
            case 0x2e: {
                u64 args_size;
                if (!sr_uleb(reader, &args_size)) {
                    return 0;
                }
                break;
            }
            default:
                return 0;
        }
    }
    *loc_out = loc;
    return 1;
}
#    define CFI_RESULT_FALLBACK 0
#    define CFI_RESULT_STEPPED 1
#    define CFI_RESULT_STOP 2

static size_t cfi_ret_sp_index(void) {
#    if STKWALK_ARCH_AARCH64
    return 31;
#    elif STKWALK_ARCH_X86_64
    return 7;
#    else
    return 0;
#    endif
}

static int apply_rules(const cf_state_t *state, const regs_t *regs, const cie_t *cie, const u8 *frame_data,
                       size_t frame_len, size_t frame_base, unwind_state_t *out) {
    regs_t old_regs = *regs;
    regs_t new_regs;
    size_t cfa;
    size_t next_ip;
    size_t i;

    if (meta_kind(state->cfa.meta) == CFA_REG_OFFSET) {
        size_t reg = meta_value(state->cfa.meta);
        if (reg >= 64) {
            return 0;
        }
        cfa = (size_t) ((u64) old_regs.gpr[reg] + (u64) state->cfa.offset);
    } else if (meta_kind(state->cfa.meta) == CFA_EXPR) {
        size_t start = meta_value(state->cfa.meta);
        size_t end = state->cfa.aux;
        if (!expr_range_ok(frame_len, start, end, &end)) {
            return 0;
        }
        if (!eval_expr(frame_data + start, end - start, wrapping_add(frame_base, start), old_regs.gpr, 0,
                       cie->address_size, &cfa)) {
            return 0;
        }
    } else {
        return 0;
    }
    if (cfa < STKWALK_PAGE_SIZE) {
        return 0;
    }

    new_regs = old_regs;
    for (i = 0; i < 64; i++) {
        const reg_rule_t *rule = &state->rules[i];
        u32               kind = meta_kind(rule->meta);
        size_t            value;
        switch (kind) {
            case RULE_SAME_VALUE:
                value = old_regs.gpr[i];
                break;
            case RULE_UNDEFINED:
                value = 0;
                break;
            case RULE_OFFSET: {
                size_t addr = (size_t) ((u64) cfa + (u64) rule->offset);
                if (!read_word(addr, &value)) {
                    return 0;
                }
                break;
            }
            case RULE_VAL_OFFSET:
                value = (size_t) ((u64) cfa + (u64) rule->offset);
                break;
            case RULE_REGISTER: {
                size_t src = meta_value(rule->meta);
                if (src >= 64) {
                    return 0;
                }
                value = old_regs.gpr[src];
                break;
            }
            case RULE_EXPR: {
                size_t start = meta_value(rule->meta);
                size_t end = rule->aux;
                size_t addr;
                if (!expr_range_ok(frame_len, start, end, &end)) {
                    return 0;
                }
                if (!eval_expr(frame_data + start, end - start, wrapping_add(frame_base, start), old_regs.gpr, cfa,
                               cie->address_size, &addr)) {
                    return 0;
                }
                if (!read_word(addr, &value)) {
                    return 0;
                }
                break;
            }
            case RULE_VAL_EXPR: {
                size_t start = meta_value(rule->meta);
                size_t end = rule->aux;
                if (!expr_range_ok(frame_len, start, end, &end)) {
                    return 0;
                }
                if (!eval_expr(frame_data + start, end - start, wrapping_add(frame_base, start), old_regs.gpr, cfa,
                               cie->address_size, &value)) {
                    return 0;
                }
                break;
            }
            default:
                return 0;
        }
        new_regs.gpr[i] = value;
    }

    new_regs.gpr[cfi_ret_sp_index()] = cfa;
    if (cie->ret_reg >= 64) {
        return 0;
    }
    next_ip = new_regs.gpr[cie->ret_reg];
    if (next_ip == 0) {
        return 0;
    }
    zero_bytes(out, sizeof(*out));
    out->regs = new_regs;
    out->regs.ip = next_ip;
    out->sp = cfa;
    return 1;
}

static int cfi_step(unwind_state_t *state, const unwind_tables_t *tables, byte_view_t frame, unwind_state_t *next_out) {
    size_t         ip = state->regs.ip;
    fde_t          fde;
    cf_state_t     cf;
    cf_state_t     base;
    cf_state_t     state_stack[STKWALK_STATE_STACK_LIMIT];
    size_t         stack_len = 0;
    slice_reader_t cie_reader;
    slice_reader_t fde_reader;
    size_t         loc;
    unwind_state_t next;

    if (!find_fde(tables, frame, ip, &fde)) {
        return CFI_RESULT_FALLBACK;
    }
    cf_state_init(&cf);
    cf_state_init(&base);

    if (fde.cie.insts_off > fde.cie.insts_end || fde.cie.insts_end > frame.len) {
        return CFI_RESULT_FALLBACK;
    }
    sr_init(&cie_reader, frame.data, fde.cie.insts_end, tables->eh_frame_addr, tables->datarel_base);
    cie_reader.pos = fde.cie.insts_off;
    if (!exec_cfa(&cie_reader, &cf, &base, state_stack, &stack_len, fde.cie.code_factor, fde.cie.data_factor,
                  fde.cie.fde_enc, 0, 0, 0, &loc)) {
        return CFI_RESULT_FALLBACK;
    }
    base = cf;
    stack_len = 0;

    fde_reader = fde.insts;
    if (!exec_cfa(&fde_reader, &cf, &base, state_stack, &stack_len, fde.cie.code_factor, fde.cie.data_factor,
                  fde.cie.fde_enc, fde.initial_location, ip, 1, &loc)) {
        return CFI_RESULT_FALLBACK;
    }
    (void) loc;

    if (!apply_rules(&cf, &state->regs, &fde.cie, frame.data, frame.len, tables->eh_frame_addr, &next)) {
        return CFI_RESULT_STOP;
    }
    if (fde.cie.is_signal) {
        next.stop = 1;
    }
    *next_out = next;
    return CFI_RESULT_STEPPED;
}
#endif
#if STKWALK_ELF
typedef struct {
    u32 p_type;
    u32 p_flags;
    u64 p_offset;
    u64 p_vaddr;
    u64 p_paddr;
    u64 p_filesz;
    u64 p_memsz;
    u64 p_align;
} elf_phdr_t;

typedef struct {
    size_t            dlpi_addr;
    const char       *dlpi_name;
    const elf_phdr_t *dlpi_phdr;
    u16               dlpi_phnum;
} elf_phdr_info_t;

typedef int (*elf_dl_iterate_callback)(elf_phdr_info_t *info, size_t size, void *data);
extern int dl_iterate_phdr(elf_dl_iterate_callback callback, void *data);

typedef struct {
    size_t base;
    int    has_base;
    size_t eh_frame_addr;
    size_t eh_frame_len;
    int    has_eh_frame;
    size_t hdr_addr;
    size_t hdr_len;
    int    has_hdr;
    size_t datarel_base;
} elf_found_t;

typedef struct {
    size_t      ip;
    elf_found_t found;
} elf_search_t;

typedef struct {
    int    found;
    int    has_hdr;
    size_t hdr_addr;
    size_t hdr_len;
} elf_sections_t;

static void elf_load_range(const elf_phdr_info_t *info, const elf_phdr_t *ph, size_t *start, size_t *end) {
    size_t s = wrapping_add(info->dlpi_addr, (size_t) ph->p_vaddr);
    *start = s;
    *end = wrapping_add(s, (size_t) ph->p_memsz);
}

static int elf_range_in_readable_load(size_t bias, const elf_phdr_t *phdrs, size_t phnum, size_t addr, size_t len) {
    size_t i;
    if (len == 0) {
        return 0;
    }
    for (i = 0; i < phnum; i++) {
        const elf_phdr_t *ph = &phdrs[i];
        if (ph->p_type == 1u && (ph->p_flags & 4u) != 0) {
            size_t start = wrapping_add(bias, (size_t) ph->p_vaddr);
            size_t limit = wrapping_add(start, (size_t) ph->p_memsz);
            if (limit > start && addr >= start && addr < limit && len <= limit - addr) {
                return 1;
            }
        }
    }
    return 0;
}

static int elf_decode_at(const u8 *data, size_t len, u8 enc, size_t field, size_t datarel, size_t *out) {
    slice_reader_t r;
    sr_init(&r, data, len, field, datarel);
    return sr_read_encoded(&r, enc, field, out);
}

static int elf_parse_hdr_for_eh_frame(size_t hdr, size_t hdr_len, const elf_phdr_t *phdrs, size_t phnum,
                                      const elf_phdr_info_t *info, size_t *out_addr, size_t *out_len) {
    const u8 *bytes;
    u8        enc;
    size_t    field;
    size_t    value;
    size_t    i;
    if (hdr < STKWALK_PAGE_SIZE || hdr_len < 4) {
        return 0;
    }
    if (!is_readable(hdr)) {
        return 0;
    }
    bytes = (const u8 *) (const void *) hdr;
    if (bytes[0] != 1) {
        return 0;
    }
    enc = bytes[1];
    field = hdr + 4;
    if (!elf_decode_at(bytes + 4, hdr_len - 4, enc, field, hdr, &value)) {
        return 0;
    }
    for (i = 0; i < phnum; i++) {
        const elf_phdr_t *ph = &phdrs[i];
        if (ph->p_type == 1u && (ph->p_flags & 4u) != 0) {
            size_t start;
            size_t end;
            elf_load_range(info, ph, &start, &end);
            if (value >= start && value < end) {
                *out_addr = value;
                *out_len = end - value;
                return 1;
            }
        }
    }
    return 0;
}

static int cstr_equals(const u8 *data, size_t len, size_t off, const char *literal, size_t literal_len) {
    size_t i;
    if (off > len || len - off <= literal_len) {
        return 0;
    }
    for (i = 0; i < literal_len; i++) {
        if (data[off + i] != (u8) literal[i]) {
            return 0;
        }
    }
    return data[off + literal_len] == 0;
}

static void elf_sections_eh_frame(size_t bias, const elf_phdr_t *phdrs, size_t phnum, size_t *eh_addr_out,
                                  size_t *eh_len_out, int *has_eh_out, elf_sections_t *sections) {
    size_t    ehdr_addr = 0;
    int       found_ehdr = 0;
    const u8 *ehdr;
    u64       shoff64;
    size_t    shoff;
    size_t    shentsize;
    size_t    shnum;
    size_t    shstrndx;
    size_t    shdrs_addr;
    size_t    sh_size;
    const u8 *shdrs;
    size_t    i;
    size_t    str_hdr_off;
    const u8 *strtab_hdr;
    size_t    str_addr;
    size_t    str_size;
    const u8 *strtab;
    size_t    eh_addr = 0;
    size_t    eh_len = 0;
    int       has_eh = 0;
    int       has_hdr = 0;
    size_t    hdr_addr = 0;
    size_t    hdr_len = 0;

    zero_bytes(sections, sizeof(*sections));
    for (i = 0; i < phnum; i++) {
        const elf_phdr_t *ph = &phdrs[i];
        if (ph->p_type == 1u && ph->p_offset == 0) {
            ehdr_addr = wrapping_add(bias, (size_t) ph->p_vaddr);
            found_ehdr = 1;
            break;
        }
    }
    if (!found_ehdr || ehdr_addr < STKWALK_PAGE_SIZE || !is_readable(ehdr_addr) ||
        !elf_range_in_readable_load(bias, phdrs, phnum, ehdr_addr, 64u)) {
        return;
    }
    ehdr = (const u8 *) (const void *) ehdr_addr;
    if (ehdr[0] != 0x7fu || ehdr[1] != 'E' || ehdr[2] != 'L' || ehdr[3] != 'F') {
        return;
    }
    shoff64 = read_u64(ehdr + 40);
    shoff = (size_t) shoff64;
    shentsize = read_u16(ehdr + 58);
    shnum = read_u16(ehdr + 60);
    shstrndx = read_u16(ehdr + 62);
    if (shentsize < 64 || shnum == 0 || shnum > 4096 || shstrndx >= shnum) {
        return;
    }
    if (add_overflow(ehdr_addr, shoff, &shdrs_addr)) {
        return;
    }
    if (mul_overflow(shentsize, shnum, &sh_size)) {
        return;
    }
    if (shdrs_addr < STKWALK_PAGE_SIZE || !is_readable(shdrs_addr) ||
        !elf_range_in_readable_load(bias, phdrs, phnum, shdrs_addr, sh_size)) {
        return;
    }
    shdrs = (const u8 *) (const void *) shdrs_addr;
    if (mul_overflow(shstrndx, shentsize, &str_hdr_off) || str_hdr_off > sh_size || sh_size - str_hdr_off < 64) {
        return;
    }
    strtab_hdr = shdrs + str_hdr_off;
    str_addr = wrapping_add(bias, (size_t) read_u64(strtab_hdr + 16));
    str_size = (size_t) read_u64(strtab_hdr + 32);
    if (str_addr < STKWALK_PAGE_SIZE || str_size == 0 || str_size > ((size_t) 1 << 24) || !is_readable(str_addr) ||
        !elf_range_in_readable_load(bias, phdrs, phnum, str_addr, str_size)) {
        return;
    }
    strtab = (const u8 *) (const void *) str_addr;

    for (i = 0; i < shnum; i++) {
        size_t    off;
        const u8 *sh;
        size_t    name_off;
        size_t    section_addr;
        size_t    section_size;
        if (mul_overflow(i, shentsize, &off) || off > sh_size || sh_size - off < 64) {
            return;
        }
        sh = shdrs + off;
        name_off = read_u32(sh);
        section_addr = wrapping_add(bias, (size_t) read_u64(sh + 16));
        section_size = (size_t) read_u64(sh + 32);
        if (cstr_equals(strtab, str_size, name_off, ".eh_frame", 9)) {
            if (section_size > 0 && section_size < STKWALK_MAX_FRAME_LEN &&
                elf_range_in_readable_load(bias, phdrs, phnum, section_addr, section_size)) {
                eh_addr = section_addr;
                eh_len = section_size;
                has_eh = 1;
            }
        } else if (cstr_equals(strtab, str_size, name_off, ".eh_frame_hdr", 13)) {
            if (section_size > 0 && elf_range_in_readable_load(bias, phdrs, phnum, section_addr, section_size)) {
                hdr_addr = section_addr;
                hdr_len = section_size;
                has_hdr = 1;
            }
        }
    }
    if (!has_eh) {
        return;
    }
    sections->found = 1;
    sections->has_hdr = has_hdr;
    sections->hdr_addr = hdr_addr;
    sections->hdr_len = hdr_len;
    *eh_addr_out = eh_addr;
    *eh_len_out = eh_len;
    *has_eh_out = 1;
}

static int elf_callback(elf_phdr_info_t *info, size_t size, void *data) {
    elf_search_t     *search;
    const elf_phdr_t *phdrs;
    size_t            phnum;
    size_t            min_start = STKWALK_SIZE_MAX;
    int               in_text = 0;
    size_t            eh_hdr_addr = 0;
    size_t            eh_hdr_len = 0;
    int               has_eh_hdr = 0;
    size_t            base;
    size_t            eh_addr = 0;
    size_t            eh_len = 0;
    int               has_eh = 0;
    size_t            datarel_base = 0;
    size_t            i;

    (void) size;
    if (info == (elf_phdr_info_t *) 0 || data == (void *) 0) {
        return 0;
    }
    search = (elf_search_t *) data;
    if (search->found.has_base) {
        return 1;
    }
    if (info->dlpi_phdr == (const elf_phdr_t *) 0 || info->dlpi_phnum == 0) {
        return 0;
    }
    phdrs = info->dlpi_phdr;
    phnum = (size_t) info->dlpi_phnum;

    for (i = 0; i < phnum; i++) {
        const elf_phdr_t *ph = &phdrs[i];
        if (ph->p_type == 1u) {
            size_t start;
            size_t end;
            elf_load_range(info, ph, &start, &end);
            if (start < min_start) {
                min_start = start;
            }
            if ((ph->p_flags & 1u) != 0 && search->ip >= start && search->ip < end) {
                in_text = 1;
            }
        } else if (ph->p_type == 0x6474e550u) {
            size_t start = wrapping_add(info->dlpi_addr, (size_t) ph->p_vaddr);
            size_t len = (size_t) ph->p_memsz;
            if (len > 0 && len < ((size_t) 1 << 24) &&
                elf_range_in_readable_load(info->dlpi_addr, phdrs, phnum, start, len)) {
                eh_hdr_addr = start;
                eh_hdr_len = len;
                has_eh_hdr = 1;
            }
        }
    }
    if (!in_text) {
        return 0;
    }
    base = min_start == STKWALK_SIZE_MAX ? info->dlpi_addr : min_start;

    if (has_eh_hdr) {
        datarel_base = eh_hdr_addr;
        if (elf_parse_hdr_for_eh_frame(eh_hdr_addr, eh_hdr_len, phdrs, phnum, info, &eh_addr, &eh_len)) {
            has_eh = 1;
        }
    }
    if (!has_eh) {
        elf_sections_t sections;
        elf_sections_eh_frame(info->dlpi_addr, phdrs, phnum, &eh_addr, &eh_len, &has_eh, &sections);
        if (sections.found && has_eh) {
            if (datarel_base == 0 && sections.has_hdr) {
                datarel_base = sections.hdr_addr;
            }
            if (!has_eh_hdr && sections.has_hdr) {
                eh_hdr_addr = sections.hdr_addr;
                eh_hdr_len = sections.hdr_len;
                has_eh_hdr = 1;
            }
        }
    }

    zero_bytes(&search->found, sizeof(search->found));
    search->found.has_base = 1;
    search->found.base = base;
    search->found.has_eh_frame = has_eh;
    search->found.eh_frame_addr = eh_addr;
    search->found.eh_frame_len = eh_len;
    search->found.has_hdr = has_eh_hdr;
    search->found.hdr_addr = eh_hdr_addr;
    search->found.hdr_len = eh_hdr_len;
    search->found.datarel_base = datarel_base;
    return 1;
}

static elf_found_t elf_find(size_t ip) {
    elf_search_t search;
    zero_bytes(&search, sizeof(search));
    search.ip = ip;
    dl_iterate_phdr(elf_callback, &search);
    return search.found;
}

static int elf_module_base(size_t ip, size_t *base_out) {
    elf_found_t found = elf_find(ip);
    if (!found.has_base) {
        return 0;
    }
    *base_out = found.base;
    return 1;
}

static int elf_cfi_or_fp(unwind_state_t *state) {
    size_t      ip = state->regs.ip;
    elf_found_t found = elf_find(ip);
    if (found.has_eh_frame && found.eh_frame_addr >= STKWALK_PAGE_SIZE && found.eh_frame_len > 0 &&
        found.eh_frame_len < STKWALK_MAX_FRAME_LEN) {
        byte_view_t     frame;
        unwind_tables_t tables;
        unwind_state_t  next;
        int             result;
        frame.data = (const u8 *) (const void *) found.eh_frame_addr;
        frame.len = found.eh_frame_len;
        tables.eh_frame_addr = found.eh_frame_addr;
        tables.eh_frame_len = found.eh_frame_len;
        tables.hdr_addr = found.hdr_addr;
        tables.hdr_len = found.hdr_len;
        tables.has_hdr = found.has_hdr;
        tables.datarel_base = found.datarel_base;
        result = cfi_step(state, &tables, frame, &next);
        if (result == CFI_RESULT_STEPPED) {
            *state = next;
            return 1;
        }
        if (result == CFI_RESULT_STOP) {
            return 0;
        }
    }
    return fp_step(state);
}

static void elf_trace_inner(stkwalk_callback cb, void *context) {
#    if STKWALK_SHARED_WALK
    walk(cb, context, elf_cfi_or_fp);
#    else
    (void) cb;
    (void) context;
#    endif
}
#endif
#if STKWALK_APPLE_UNWIND
extern u32         _dyld_image_count(void);
extern const void *_dyld_get_image_header(u32 index);
extern sword_t     _dyld_get_image_vmaddr_slide(u32 index);

typedef struct {
    size_t base;
    int    has_base;
    size_t eh_frame_addr;
    size_t eh_frame_len;
    int    has_eh_frame;
    size_t hdr_addr;
    size_t hdr_len;
    int    has_hdr;
    size_t datarel_base;
    int    ip_in_text;
} apple_found_t;

static int mach_name_equals(const u8 *name, const char *literal, size_t literal_len) {
    size_t i;
    for (i = 0; i < literal_len; i++) {
        if (name[i] != (u8) literal[i]) {
            return 0;
        }
    }
    return name[literal_len] == 0;
}

static void apple_scan_image(const void *header, sword_t slide, size_t ip, apple_found_t *found) {
    const u8 *base_bytes;
    u32       magic;
    u32       ncmds;
    size_t    cmd_addr;
    u32       i;

    zero_bytes(found, sizeof(*found));
    if (header == (const void *) 0) {
        return;
    }
    base_bytes = (const u8 *) header;
    if ((size_t) (const void *) base_bytes < STKWALK_PAGE_SIZE ||
        (size_t) (const void *) base_bytes > STKWALK_SIZE_MAX - 31u ||
        !is_readable((size_t) (const void *) base_bytes) ||
        !is_readable(wrapping_add((size_t) (const void *) base_bytes, 31u))) {
        return;
    }
    magic = (u32) read_u32(base_bytes);
    ncmds = (u32) read_u32(base_bytes + 16);
    if (magic != 0xfeedfacfu || ncmds > 4096) {
        return;
    }
    found->base = (size_t) (const void *) base_bytes;
    found->has_base = 1;
    cmd_addr = wrapping_add((size_t) (const void *) base_bytes, 32);

    for (i = 0; i < ncmds; i++) {
        const u8 *cur;
        u32       cmd;
        u32       cmdsize;
        if (cmd_addr < STKWALK_PAGE_SIZE || cmd_addr > STKWALK_SIZE_MAX - 72u || !is_readable(cmd_addr) ||
            !is_readable(cmd_addr + 7u)) {
            break;
        }
        cur = (const u8 *) (const void *) cmd_addr;
        cmd = (u32) read_u32(cur);
        cmdsize = (u32) read_u32(cur + 4);
        if (cmdsize < 8 || cmdsize > ((u32) 1 << 24)) {
            break;
        }
        if (cmd == 0x19u && cmdsize >= 72u && is_readable(cmd_addr + 71u)) {
            u64    vmaddr = read_u64(cur + 24);
            u64    vmsize = read_u64(cur + 32);
            u32    initprot = (u32) read_u32(cur + 60);
            size_t vm = wrapping_add((size_t) vmaddr, (size_t) slide);
            size_t vm_end = wrapping_add(vm, (size_t) vmsize);
            u32    nsects = (u32) read_u32(cur + 64);
            int    readable_segment = (initprot & 1u) != 0 && vm_end > vm;
            if ((initprot & 4u) != 0 && ip >= vm && ip < vm_end) {
                found->ip_in_text = 1;
            }
            if (nsects > 0 && nsects < 1024) {
                size_t sect_bytes = (size_t) nsects * 80u;
                if (sect_bytes <= (size_t) cmdsize - 72u) {
                    size_t sects_addr = wrapping_add(cmd_addr, 72);
                    u32    s;
                    for (s = 0; s < nsects; s++) {
                        size_t    sect_addr = wrapping_add(sects_addr, (size_t) s * 80u);
                        const u8 *sect;
                        u64       sect_addr64;
                        u64       sect_size64;
                        size_t    sect_size;
                        if (sect_addr < STKWALK_PAGE_SIZE || sect_addr > STKWALK_SIZE_MAX - 79u ||
                            !is_readable(sect_addr) || !is_readable(sect_addr + 79u)) {
                            break;
                        }
                        sect = (const u8 *) (const void *) sect_addr;
                        sect_addr64 = read_u64(sect + 32);
                        sect_size64 = read_u64(sect + 40);
                        sect_addr = wrapping_add((size_t) sect_addr64, (size_t) slide);
                        sect_size = (size_t) sect_size64;
                        if (sect_size == 0 || sect_size > STKWALK_MAX_FRAME_LEN || !readable_segment ||
                            sect_addr < vm || sect_addr >= vm_end || sect_size > vm_end - sect_addr) {
                            continue;
                        }
                        if (mach_name_equals(sect, "__eh_frame", 10)) {
                            found->eh_frame_addr = sect_addr;
                            found->eh_frame_len = sect_size;
                            found->has_eh_frame = 1;
                        } else if (mach_name_equals(sect, "__eh_frame_hdr", 14)) {
                            found->hdr_addr = sect_addr;
                            found->hdr_len = sect_size;
                            found->has_hdr = 1;
                            found->datarel_base = sect_addr;
                        }
                    }
                }
            }
        }
        if ((size_t) cmdsize > STKWALK_SIZE_MAX - cmd_addr) {
            break;
        }
        cmd_addr = wrapping_add(cmd_addr, (size_t) cmdsize);
    }
}

static apple_found_t apple_find(size_t ip) {
    u32           count;
    u32           limit;
    u32           i;
    int           have_ip_image = 0;
    int           have_fallback = 0;
    apple_found_t ip_image;
    apple_found_t fallback;
    apple_found_t none;
    zero_bytes(&ip_image, sizeof(ip_image));
    zero_bytes(&fallback, sizeof(fallback));
    count = _dyld_image_count();
    limit = count < 4096u ? count : 4096u;
    for (i = 0; i < limit; i++) {
        const void   *header = _dyld_get_image_header(i);
        sword_t       slide = _dyld_get_image_vmaddr_slide(i);
        apple_found_t found;
        apple_scan_image(header, slide, ip, &found);
        if (found.ip_in_text) {
            if (found.has_eh_frame) {
                return found;
            }
            if (!have_ip_image) {
                ip_image = found;
                have_ip_image = 1;
            }
        }
        if (found.has_eh_frame && !have_fallback) {
            fallback = found;
            have_fallback = 1;
        }
    }
    if (have_ip_image) {
        return ip_image;
    }
    if (have_fallback) {
        return fallback;
    }
    zero_bytes(&none, sizeof(none));
    return none;
}

static int apple_module_base(size_t ip, size_t *base_out) {
    apple_found_t found = apple_find(ip);
    if (!found.has_base || !found.ip_in_text) {
        return 0;
    }
    *base_out = found.base;
    return 1;
}

static int apple_cfi_or_fp(unwind_state_t *state) {
    apple_found_t found = apple_find(state->regs.ip);
    if (found.ip_in_text && found.has_eh_frame) {
        byte_view_t     frame;
        unwind_tables_t tables;
        unwind_state_t  next;
        int             result;
        frame.data = (const u8 *) (const void *) found.eh_frame_addr;
        frame.len = found.eh_frame_len;
        tables.eh_frame_addr = found.eh_frame_addr;
        tables.eh_frame_len = found.eh_frame_len;
        tables.hdr_addr = found.hdr_addr;
        tables.hdr_len = found.hdr_len;
        tables.has_hdr = found.has_hdr;
        tables.datarel_base = found.datarel_base;
        result = cfi_step(state, &tables, frame, &next);
        if (result == CFI_RESULT_STEPPED) {
            *state = next;
            return 1;
        }
        if (result == CFI_RESULT_STOP) {
            return 0;
        }
    }
    return fp_step(state);
}

static void apple_trace_inner(stkwalk_callback cb, void *context) {
#    if STKWALK_SHARED_WALK
    walk(cb, context, apple_cfi_or_fp);
#    else
    (void) cb;
    (void) context;
#    endif
}
#endif
#if STKWALK_WINDOWS_UNWIND
STKWALK_WIN_IMPORT void  RtlCaptureContext(void *context_record);
STKWALK_WIN_IMPORT void *RtlLookupFunctionEntry(size_t control_pc, size_t *image_base, void *history_table);
STKWALK_WIN_IMPORT void *RtlVirtualUnwind(u32 handler_type, size_t image_base, size_t control_pc, void *function_entry,
                                          void *context_record, void **handler_data, size_t *establisher_frame,
                                          void *context_pointers);

typedef struct {
    _Alignas(16) u8 bytes[2048];
} context_buf_t;

#    if STKWALK_ARCH_AARCH64
#        define WIN_CTX_IP_OFFSET ((size_t) 0x108)
#        define WIN_CTX_SP_OFFSET ((size_t) 0x100)
#        define WIN_CTX_LR_OFFSET ((size_t) 0xf8)
#    else
#        define WIN_CTX_IP_OFFSET ((size_t) 0xf8)
#        define WIN_CTX_SP_OFFSET ((size_t) 0x98)
#    endif

static size_t context_ip(const context_buf_t *ctx) { return (size_t) read_u64_le(ctx->bytes + WIN_CTX_IP_OFFSET); }

static size_t context_sp(const context_buf_t *ctx) { return (size_t) read_u64_le(ctx->bytes + WIN_CTX_SP_OFFSET); }

static void context_set_ip(context_buf_t *ctx, size_t value) {
    write_u64_le(ctx->bytes + WIN_CTX_IP_OFFSET, (u64) value);
}

static int windows_module_base(size_t ip, size_t *base_out) {
    size_t base = 0;
    void  *entry;
    if (ip == 0) {
        return 0;
    }
    entry = RtlLookupFunctionEntry(ip, &base, (void *) 0);
    (void) entry;
    if (base == 0) {
        return 0;
    }
    *base_out = base;
    return 1;
}

static void windows_trace_inner(stkwalk_callback cb, void *context) {
    context_buf_t ctx;
    size_t        prev_ip;
    size_t        prev_sp;
    size_t        i;

    zero_bytes(&ctx, sizeof(ctx));
    RtlCaptureContext((void *) &ctx);
    prev_ip = context_ip(&ctx);
    prev_sp = context_sp(&ctx);

    for (i = 0; i < (size_t) STKWALK_MAX_FRAMES; i++) {
        size_t               ip = context_ip(&ctx);
        size_t               sp = context_sp(&ctx);
        size_t               base = 0;
        void                *entry;
        struct stkwalk_frame frame;
        size_t               next_ip;
        size_t               next_sp;
        if (ip == 0) {
            break;
        }
        entry = RtlLookupFunctionEntry(ip, &base, (void *) 0);
        frame.ip = ip;
        frame.sp = sp;
        frame.module_base = base;
        frame.has_module_base = base != 0;
        if (!cb(&frame, context)) {
            return;
        }
        if (entry == (void *) 0) {
#    if STKWALK_ARCH_AARCH64
            size_t next_ip = (size_t) read_u64_le(ctx.bytes + WIN_CTX_LR_OFFSET);
            if (next_ip == 0) {
                break;
            }
            context_set_ip(&ctx, next_ip);
#    else
            size_t next_ip;
            if (sp > STKWALK_SIZE_MAX - 8 || !read_word(sp, &next_ip) || next_ip == 0) {
                break;
            }
            context_set_ip(&ctx, next_ip);
            write_u64_le(ctx.bytes + WIN_CTX_SP_OFFSET, (u64) (sp + 8));
#    endif
        } else {
            void  *handler_data = (void *) 0;
            size_t establisher_frame = 0;
            RtlVirtualUnwind(0, base, ip, entry, (void *) &ctx, &handler_data, &establisher_frame, (void *) 0);
        }
        next_ip = context_ip(&ctx);
        next_sp = context_sp(&ctx);
        if (next_ip == 0 || (next_ip == prev_ip && next_sp == prev_sp)) {
            break;
        }
        prev_ip = next_ip;
        prev_sp = next_sp;
    }
}
#endif

#if STKWALK_SHARED_WALK
static void walk(stkwalk_callback cb, void *context, int (*step_fn)(unwind_state_t *)) {
    unwind_state_t state;
    size_t         i;
    if (!capture_current(&state)) {
        return;
    }
    for (i = 0; i < (size_t) STKWALK_MAX_FRAMES; i++) {
        struct stkwalk_frame frame;
        int                  stepped;
        if (state.regs.ip == 0) {
            break;
        }
        frame.ip = state.regs.ip;
        frame.sp = state.sp;
        frame.module_base = 0;
        frame.has_module_base = 0;
#    if STKWALK_ELF
        {
            elf_found_t found = elf_find(state.regs.ip);
            if (found.has_base) {
                frame.module_base = found.base;
                frame.has_module_base = 1;
            }
        }
#    elif STKWALK_APPLE_UNWIND
        {
            apple_found_t found = apple_find(state.regs.ip);
            if (found.has_base && found.ip_in_text) {
                frame.module_base = found.base;
                frame.has_module_base = 1;
            }
        }
#    endif
        if (!cb(&frame, context)) {
            return;
        }
        if (state.stop) {
            break;
        }
        stepped = step_fn != (int (*)(unwind_state_t *)) 0 ? step_fn(&state) : fp_step(&state);
        if (!stepped) {
            break;
        }
    }
}
#endif

int stkwalk_trace(stkwalk_callback callback, void *context) {
    if (callback == (stkwalk_callback) 0) {
        return -1;
    }
#if STKWALK_WINDOWS_UNWIND
    windows_trace_inner(callback, context);
    return 0;
#elif STKWALK_ELF
    elf_trace_inner(callback, context);
    return 0;
#elif STKWALK_APPLE_UNWIND
    apple_trace_inner(callback, context);
    return 0;
#elif STKWALK_SHARED_WALK
    walk(callback, context, (int (*)(unwind_state_t *)) 0);
    return 0;
#else
    (void) context;
    return 0;
#endif
}

struct stkwalk_capture_collector {
    struct stkwalk_frame *out;
    size_t                limit;
    size_t                count;
};

static int capture_callback(const struct stkwalk_frame *frame, void *context) {
    struct stkwalk_capture_collector *collector = (struct stkwalk_capture_collector *) context;
    if (collector->count >= collector->limit) {
        return 0;
    }
    collector->out[collector->count] = *frame;
    collector->count++;
    return collector->count < collector->limit;
}

size_t stkwalk_capture_frames(struct stkwalk_frame *out, size_t capacity) {
    struct stkwalk_capture_collector collector;
    size_t                           limit;
    if (out == (struct stkwalk_frame *) 0 || capacity == 0) {
        return 0;
    }
    limit = capacity < (size_t) STKWALK_MAX_FRAMES ? capacity : (size_t) STKWALK_MAX_FRAMES;
    collector.out = out;
    collector.limit = limit;
    collector.count = 0;
    if (stkwalk_trace(capture_callback, &collector) != 0) {
        return 0;
    }
    return collector.count;
}

int stkwalk_module_base(size_t ip, size_t *module_base) {
    if (module_base == (size_t *) 0) {
        return -1;
    }
#if STKWALK_WINDOWS_UNWIND
    return windows_module_base(ip, module_base) ? 0 : -1;
#elif STKWALK_ELF
    return elf_module_base(ip, module_base) ? 0 : -1;
#elif STKWALK_APPLE_UNWIND
    return apple_module_base(ip, module_base) ? 0 : -1;
#else
    (void) ip;
    return -1;
#endif
}
