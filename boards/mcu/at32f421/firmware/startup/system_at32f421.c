#include <stdint.h>

/*
 * Minimal SystemInit() for AT32F421.
 * - Provides weak SystemInit and SystemCoreClockUpdate so a vendor CMSIS/HAL
 *   can override them automatically if linked.
 * - Leaves reset defaults intact; relocates VTOR if necessary.
 *
 * Notes:
 * - The vector table symbol (_isr_vector) is provided by startup_at32f421.c.
 * - This file is wired in via CMake (BOARD_STARTUP_SOURCES).
 */

#if defined(__GNUC__)
#  define WEAK __attribute__((weak))
#else
#  define WEAK
#endif

/* Optional CMSIS: if available, include it; otherwise define the minimal VTOR/FPU access */
#if defined(__FPU_PRESENT) && defined(__FPU_USED)
#  define HAVE_FPU 1
#else
#  define HAVE_FPU 0
#endif

#if defined(__CORE_CM4_H_GENERIC) || defined(CORE_CM4_H) || defined(__CMSIS_GENERIC)
#  define HAVE_CMSIS 1
#  include "core_cm4.h"
#else
#  define HAVE_CMSIS 0
/* VTOR register address on Cortex-M4 */
#  define SCB_VTOR_ADDR  (0xE000ED08UL)
#  define SCB_CPACR_ADDR (0xE000ED88UL)
#endif

/* Default core clock (HSI ~ 8 MHz) */
WEAK uint32_t SystemCoreClock = 8000000UL;

WEAK void SystemInit(void)
{
    /* Relocate the vector table if a bootloader changed VTOR.
       On bare-metal Infinity ESC builds, VTOR is typically 0x08000000. */
    extern const void* _isr_vector;
#if HAVE_CMSIS
    SCB->VTOR = (uint32_t)_isr_vector;
#else
    (*(volatile uint32_t*)SCB_VTOR_ADDR) = (uint32_t)_isr_vector;
#endif

    /* Optionally enable FPU (if present and used) */
#if HAVE_FPU
# if HAVE_CMSIS
    SCB->CPACR |= (0xFUL << 20);
# else
    volatile uint32_t *CPACR = (uint32_t*)SCB_CPACR_ADDR;
    *CPACR |= (0xFUL << 20);
# endif
    __asm volatile ("dsb");
    __asm volatile ("isb");
#endif

    /* Keep reset defaults (HSI ~ 8 MHz, PLL off). */
    SystemCoreClock = 8000000UL;
}

WEAK void SystemCoreClockUpdate(void)
{
    /* No dynamic clock tree here; stays at default 8 MHz unless vendor HAL overrides. */
}
