#pragma once
#if defined(ESC_MCU_MINIMAL)
extern "C" {
    static inline void atomic_store_u32(volatile uint32_t* ptr, uint32_t val) {
        __disable_irq();
        *ptr = val;
        __enable_irq();
    }
    static inline uint32_t atomic_load_u32(volatile uint32_t* ptr) {
        __disable_irq();
        uint32_t v = *ptr;
        __enable_irq();
        return v;
    }
}
#else
#include <atomic>
#endif
