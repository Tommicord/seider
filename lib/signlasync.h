/* SPDX-License-Identifier: Apache-2.0 */

#ifndef __SEIDER_SIGNLASYNC_H__
#define __SEIDER_SIGNLASYNC_H__

#ifndef __SEIDER_SIZE_T_DEFINED__
#    define __SEIDER_SIZE_T_DEFINED__
typedef __SIZE_TYPE__ size_t;
#endif

#define SIGNLASYNC_STREAM_STDOUT 1u
#define SIGNLASYNC_STREAM_STDERR 2u

/* Writes every byte to the requested standard stream, retrying partial writes
 * and interrupted system calls. Safe to call from a signal handler. Returns 0
 * when every byte was written and -1 otherwise. */
int signlasync_write(unsigned int stream, const unsigned char *data, size_t length);

/* Resolves ip to a symbol name without copying the name. On success returns 0
 * and stores a pointer and byte length that remain valid at least until the
 * next resolution call. Safe to call from a Unix signal handler. */
int signlasync_resolve_symbol(size_t ip, const char **symbol_out, size_t *symbol_length_out);

/* Resolves ip to its module path without copying the path. On success returns
 * 0 and stores a pointer and byte length that remain valid for the lifetime
 * of the process. Safe to call from a signal handler. */
int signlasync_resolve_module(size_t ip, const char **module_out, size_t *module_length_out);

/* Initializes the module cache and platform symbol-resolution state. Repeated
 * calls are no-ops. */
void signlasync_module_init(void);

/* Looks up the cached module base for ip. Returns 0 and stores the base when
 * found, or -1 when unavailable. Safe to call from a signal handler. */
int signlasync_module_base(size_t ip, size_t *module_base_out);

/* Looks up the cached NUL-terminated module name for ip. Returns null when no
 * module contains ip. The pointer remains valid for the process lifetime. */
const char *signlasync_module_name(size_t ip);

#endif /* __SEIDER_SIGNLASYNC_H__ */
