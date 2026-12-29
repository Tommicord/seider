/* SPDX-License-Identifier: Apache-2.0 */

#ifndef __SEIDER_SIGNLMAN_H__
#define __SEIDER_SIGNLMAN_H__

/* Installs the crash and termination signal handlers. Does nothing when
 * handlers are already installed or when the platform rejects the request. */
void signlman_install(void);

/* Removes handlers installed by signlman_install or signlman_install_handler
 * and restores the previous dispositions on Unix. Safe to call when nothing
 * is installed. Does not disable the alternate signal stack. */
void signlman_uninstall(void);

/* Captures the current thread's backtrace and writes it to stderr, resolving
 * symbols to readable function names when available. */
void signlman_backtrace(void);

#endif /* __SEIDER_SIGNLMAN_H__ */
