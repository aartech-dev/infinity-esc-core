/* Minimal libatomic shim for bare-metal Cortex-M targets.
* Provides __atomic_store / __atomic_load used by GCC when libatomic is absent.
 * This is not a full memory model; on single-core MCUs with no preemptive
 * threads this memcpy-based approach is sufficient for our current usage.
 */

#include <stddef.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

    void __atomic_store(size_t size, void *ptr, const void *val, int memorder) {
        (void)memorder; /* ordering is a no-op in this shim */
        memcpy(ptr, val, size);
    }

    void __atomic_load(size_t size, const void *ptr, void *ret, int memorder) {
        (void)memorder;
        memcpy(ret, ptr, size);
    }

#ifdef __cplusplus
}
#endif
