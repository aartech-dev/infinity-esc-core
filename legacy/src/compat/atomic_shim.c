// Minimal atomic shim for bare-metal Cortex-M builds.
// Provides link-time __atomic_* symbols without libatomic/newlib.
// Uses compiler barriers only; protect with IRQ masks externally if needed.
// All comments in English.

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

static inline void vmemcpy_from(void *dst, const volatile void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const volatile uint8_t *s = (const volatile uint8_t *)src;
    for (size_t i = 0; i < n; ++i) d[i] = s[i];
}

static inline void vmemcpy_to(volatile void *dst, const void *src, size_t n) {
    volatile uint8_t *d = (volatile uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; ++i) d[i] = s[i];
}

static inline void vmemcpy_plain(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; ++i) d[i] = s[i];
}

static inline void atomic_barrier(void) {
    __asm__ __volatile__("" ::: "memory");
}

static inline void atomic_enter(void) {
    __asm__ __volatile__("" ::: "memory");
}

static inline void atomic_exit(void) {
    __asm__ __volatile__("" ::: "memory");
}

/* Sized intrinsics used by GCC for integral atomics */
#define IMPL_LOAD(N, T) \
T __atomic_load_##N(const volatile T *ptr, int memorder) { \
    (void)memorder; T v; atomic_enter(); vmemcpy_from(&v, ptr, sizeof(T)); atomic_exit(); atomic_barrier(); return v; \
}

#define IMPL_STORE(N, T) \
void __atomic_store_##N(volatile T *ptr, T val, int memorder) { \
    (void)memorder; atomic_enter(); vmemcpy_to(ptr, &val, sizeof(T)); atomic_exit(); atomic_barrier(); \
}

#define IMPL_EXCH(N, T) \
T __atomic_exchange_##N(volatile T *ptr, T val, int memorder) { \
    (void)memorder; T old; atomic_enter(); vmemcpy_from(&old, ptr, sizeof(T)); vmemcpy_to(ptr, &val, sizeof(T)); atomic_exit(); atomic_barrier(); return old; \
}

#define IMPL_CAS(N, T) \
_Bool __atomic_compare_exchange_##N(volatile T *ptr, T *expected, T desired, _Bool weak, int success_memorder, int failure_memorder) { \
    (void)weak; (void)success_memorder; (void)failure_memorder; T cur; \
    atomic_enter(); vmemcpy_from(&cur, ptr, sizeof(T)); \
    if (cur == *expected) { vmemcpy_to(ptr, &desired, sizeof(T)); atomic_exit(); atomic_barrier(); return 1; } \
    vmemcpy_plain(expected, &cur, sizeof(T)); atomic_exit(); atomic_barrier(); return 0; \
}

IMPL_LOAD(1,  unsigned char)
IMPL_LOAD(2,  unsigned short)
IMPL_LOAD(4,  unsigned int)
IMPL_LOAD(8,  unsigned long long)

IMPL_STORE(1, unsigned char)
IMPL_STORE(2, unsigned short)
IMPL_STORE(4, unsigned int)
IMPL_STORE(8, unsigned long long)

IMPL_EXCH(1, unsigned char)
IMPL_EXCH(2, unsigned short)
IMPL_EXCH(4, unsigned int)
IMPL_EXCH(8, unsigned long long)

IMPL_CAS(1,  unsigned char)
IMPL_CAS(2,  unsigned short)
IMPL_CAS(4,  unsigned int)
IMPL_CAS(8,  unsigned long long)

/* Generic entry points used by std::atomic<T> for non-integral sizes */
void __atomic_store(size_t size, void *ptr, void *val, int memorder) {
    (void)memorder;
    atomic_enter();
    vmemcpy_to((volatile void *)ptr, (const void *)val, size);
    atomic_exit();
    atomic_barrier();
}

void __atomic_load(size_t size, void *ptr, void *ret, int memorder) {
    (void)memorder;
    atomic_enter();
    vmemcpy_from((void *)ret, (const volatile void *)ptr, size);
    atomic_exit();
    atomic_barrier();
}

/* Fences (no-ops with compiler barrier) */
void __atomic_thread_fence(int memorder) { (void)memorder; atomic_barrier(); }
void __atomic_signal_fence(int memorder) { (void)memorder; atomic_barrier(); }
