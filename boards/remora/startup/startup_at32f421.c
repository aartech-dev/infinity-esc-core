#include <stdint.h>

/*
 * Minimal Cortex-M4 startup for AT32F421 (Remora).
 * - Vector table
 * - Reset_Handler: init .data/.bss, call SystemInit(), then main()
 * - Weak default IRQ handlers
 *
 * Notes for static analyzers:
 *   The linker script provides symbols named with leading underscores
 *   (_estack, _sidata, _sdata, _edata, _sbss, _ebss). These names are
 *   conventional for bare-metal GCC/CMSIS projects. We keep them and
 *   explicitly suppress "reserved identifier" warnings here.
 */

extern int  main(void);
extern void SystemInit(void);

/* Linker script symbols (addresses) */
// NOLINTBEGIN(bugprone-reserved-identifier)
extern uint32_t _estack;
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss;
// NOLINTEND(bugprone-reserved-identifier)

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

/* Vector table
 * Mark as used so the linker does not drop it, and place into .isr_vector.
 */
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
  /* External IRQs (fill in as needed) */
  [16 ... 63] = Default_Handler
};

void Reset_Handler(void) {
  /* Copy .data from flash (_sidata) to RAM (_sdata.._edata) */
  // NOLINTNEXTLINE(bugprone-reserved-identifier)
  uint32_t *src = &_sidata;
  // NOLINTNEXTLINE(bugprone-reserved-identifier)
  uint32_t *dst = &_sdata;
  // NOLINTNEXTLINE(bugprone-reserved-identifier)
  while (dst < &_edata) { *dst++ = *src++; }

  /* Zero .bss (_sbss.._ebss) */
  // NOLINTNEXTLINE(bugprone-reserved-identifier)
  for (uint32_t *b = &_sbss;
       // NOLINTNEXTLINE(bugprone-reserved-identifier)
       b < &_ebss;
       ++b) { *b = 0; }

  /* System clocks/peripherals (weak; can be overridden) */
  SystemInit();

  (void)main();

  /* If main returns, idle forever */
  while (1) { __asm volatile ("wfi"); }
}

void Default_Handler(void) {
  while (1) { __asm volatile ("wfi"); }
}
