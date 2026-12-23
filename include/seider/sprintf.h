/* SPDX-License-Identifier: Apache-2.0 */

#ifndef __SEIDER_SPRINTF_H__
#define __SEIDER_SPRINTF_H__

#ifndef __SEIDER_SIZE_T_DEFINED__
#    define __SEIDER_SIZE_T_DEFINED__
typedef __SIZE_TYPE__ size_t;
#endif

#ifndef __SEIDER_VA_LIST_DEFINED__
#    define __SEIDER_VA_LIST_DEFINED__
typedef __builtin_va_list va_list;
#endif

int sprintf(char *buf, const char *fmt, ...);
int vsprintf(char *buf, const char *fmt, va_list args);
int snprintf(char *buf, size_t size, const char *fmt, ...);
int vsnprintf(char *buf, size_t size, const char *fmt, va_list args);
int scnprintf(char *buf, size_t size, const char *fmt, ...);
int vscnprintf(char *buf, size_t size, const char *fmt, va_list args);
int sscanf(const char *str, const char *fmt, ...);
int vsscanf(const char *str, const char *fmt, va_list args);

#endif /* __SEIDER_SPRINTF_H__ */
