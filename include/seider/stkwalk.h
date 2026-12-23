/* SPDX-License-Identifier: Apache-2.0 */

#ifndef __SEIDER_STKWALK_H__
#define __SEIDER_STKWALK_H__

#ifndef __SEIDER_SIZE_T_DEFINED__
#    define __SEIDER_SIZE_T_DEFINED__
typedef __SIZE_TYPE__ size_t;
#endif

#define STKWALK_MAX_FRAMES 256

/* One stack frame reported by stkwalk_trace and stkwalk_capture_frames.
 * module_base is meaningful only when has_module_base is nonzero. */
struct stkwalk_frame {
    size_t ip;
    size_t sp;
    size_t module_base;
    int    has_module_base;
};

/* Callback invoked for each frame, most recent first. Return nonzero to
 * continue walking and zero to stop immediately. */
typedef int (*stkwalk_callback)(const struct stkwalk_frame *frame, void *context);

/* Walks the current thread's call stack and invokes callback for each frame,
 * bounded by STKWALK_MAX_FRAMES. Returns 0 on success and -1 when callback is
 * null. Missing or corrupt unwind information stops the walk without error. */
int stkwalk_trace(stkwalk_callback callback, void *context);

/* Captures up to capacity frames into out, most recent first, bounded by
 * STKWALK_MAX_FRAMES. Returns the number of frames written; out may be null
 * only when capacity is zero. */
size_t stkwalk_capture_frames(struct stkwalk_frame *out, size_t capacity);

/* Resolves the load base of the module containing ip. Returns 0 and stores the
 * base in *module_base when found, or -1 when unavailable or inputs are null. */
int stkwalk_module_base(size_t ip, size_t *module_base);

#endif /* __SEIDER_STKWALK_H__ */
