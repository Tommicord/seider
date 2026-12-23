/* SPDX-License-Identifier: Apache-2.0 */

#ifndef __SEIDER_IOFLW_INTERNAL_H__
#define __SEIDER_IOFLW_INTERNAL_H__

#include <seider/ioflw.h>

#ifndef __SEIDER_SIZE_T_DEFINED__
#    define __SEIDER_SIZE_T_DEFINED__
typedef __SIZE_TYPE__ size_t;
#endif

#if defined(_WIN32) || defined(__WIN32__)
#    define IOFLW_OS_WINDOWS 1
#else
#    define IOFLW_OS_WINDOWS 0
#endif

#if defined(__APPLE__) && defined(__MACH__)
#    define IOFLW_OS_MACOS 1
#else
#    define IOFLW_OS_MACOS 0
#endif

#if !IOFLW_OS_WINDOWS && (defined(__unix__) || defined(__unix) || defined(__linux__) || IOFLW_OS_MACOS)
#    define IOFLW_OS_POSIX 1
#else
#    define IOFLW_OS_POSIX 0
#endif

#define IOFLW_FILE_KIND_CLOSED 0u
#define IOFLW_FILE_KIND_DEVICE 1u
#define IOFLW_FILE_KIND_PIPE 2u

#define IOFLW_DIRECTORY_STATE_CLOSED 0u
#define IOFLW_DIRECTORY_STATE_OPEN 1u

struct ioflw_file;

void   ioflw_memory_copy(void *destination, const void *source, size_t length);
void   ioflw_memory_zero(void *destination, size_t length);
int    ioflw_memory_equal(const void *left, const void *right, size_t length);
size_t ioflw_cstring_length(const char *text);

enum ioflw_status ioflw_system_status(void);

#if IOFLW_OS_WINDOWS
enum ioflw_status ioflw_utf8_to_wide(const char *input, unsigned short *output, size_t capacity, size_t *length_out);
enum ioflw_status ioflw_wide_to_utf8(const unsigned short *input, size_t input_length, char *output, size_t capacity,
                                     size_t *length_out);
#endif

#endif /* __SEIDER_IOFLW_INTERNAL_H__ */
