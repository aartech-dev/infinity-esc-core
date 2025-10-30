#include <stdint.h>

/*
 * Minimal Cortex-M4 startup for AT32F421 (Remora).
 * - Vector table in .isr_vector
 * - Reset_Handler: init .data/.bss, call SystemInit(), then main()
 * - Weak default IRQ handlers
 *
 * Linker symbols (_estack, _sidata, _sdata, _edata, _sbss, _ebss) are
 * provided by at32f421_flash.ld.
 *
 * Change: avoid endless idle loops -> fall back to system reset.
 */

extern int  main(void);
extern void SystemInit(void);

/* Linker script symbols */
// NOLINTBEGIN(bugprone-reserved-identifier)
extern uint32_t _estack;
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss;
// NOLINTEND(bugprone-reserved-identifier)

/* Quick helper to trigger a system reset without CMSIS */
static inline void __system_reset(void) {
  volatile uint32_t *AIRCR = (uint32_t*)0xE000ED0CUL; /* SCB->AIRCR */
  const uint32_t VECTKEY = 0x5FAUL << 16;
  *AIRCR = VECTKEY | (1UL << 2); /* SYSRESETREQ */
  for(;;) { __asm volatile ("wfi"); } /* wait for reset */
}

/* Weak IRQ prototypes */
void Reset_Handler(void);
void Default_Handler(void);
void NMI_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void)  __attribute__((weak, alias("Default_Handler")));
void MemManage_Handler(void)  __attribute__((weak, alias("Default_Handler")));
void BusFault_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void UsageFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void SVC_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void DebugMon_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void SysTick_Handler(void)    __attribute__((weak, alias("Default_Handler")));

/* Vector table (place into .isr_vector and mark as used) */
__attribute__((used, section(".isr_vector")))
void (* const g_pfnVectors[])(void) = {
  (void (*)(void))(&_estack), /* Initial MSP value */
  Reset_Handler,
  NMI_Handler,
  HardFault_Handler,
  MemManage_Handler,
  BusFault_Handler,
  UsageFault_Handler,
  0, 0, 0, 0,
  SVC_Handler,
  DebugMon_Handler,
  0,
  PendSV_Handler,
  SysTick_Handler,
  /* External IRQs (fill as needed) */
  [16 ... 63] = Default_Handler
};

/* Stable symbol for VTOR programming (used by SystemInit) */
__attribute__((used))
const void* _isr_vector = (const void*)g_pfnVectors;

void Reset_Handler(void)
{
  /* Copy .data from flash to RAM */
  // NOLINTNEXTLINE(bugprone-reserved-identifier)
  uint32_t *src = &_sidata;
  // NOLINTNEXTLINE(bugprone-reserved-identifier)
  uint32_t *dst = &_sdata;
  while (dst < &_edata) { *dst++ = *src++; }

  /* Zero .bss */
  for (uint32_t *b = &_sbss; b < &_ebss; ++b) { *b = 0; }

  /* Basic system setup (weak; vendor HAL may override) */
  SystemInit();

  (void)main();

  /* If main returns, perform a clean system reset */
  __system_reset();
}

void Default_Handler(void)
{
  /* Fall back to a clean reset instead of an endless spin */
  __system_reset();
}
