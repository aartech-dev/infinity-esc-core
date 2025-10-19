/* Minimal Cortex-M4 startup (no FPU usage) for AT32F421 (Remora)
 * - Vector table
 * - Reset_Handler: init data/bss, call SystemInit(), then main()
 * - Weak default IRQ handlers
 */
#include <stdint.h>

extern int main(void);
extern void SystemInit(void);

extern uint32_t _estack;
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss;

/* Weak IRQ prototypes */
void Reset_Handler(void);
void Default_Handler(void);
void NMI_Handler(void)          __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void)    __attribute__((weak, alias("Default_Handler")));
void MemManage_Handler(void)    __attribute__((weak, alias("Default_Handler")));
void BusFault_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void UsageFault_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void SVC_Handler(void)          __attribute__((weak, alias("Default_Handler")));
void DebugMon_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void)       __attribute__((weak, alias("Default_Handler")));
void SysTick_Handler(void)      __attribute__((weak, alias("Default_Handler")));

/* Vector table (trimmed; fill with real IRQs as needed) */
__attribute__((section(".isr_vector")))
void (* const g_pfnVectors[])(void) = {
  (void (*)(void))(&_estack),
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
  /* External IRQs (placeholders) */
  [16 ... 63] = Default_Handler
};

void Reset_Handler(void) {
  /* Copy .data from flash to RAM */
  uint32_t *src = &_sidata;
  uint32_t *dst = &_sdata;
  while (dst < &_edata) { *dst++ = *src++; }

  /* Zero .bss */
  for (uint32_t *b = &_sbss; b < &_ebss; ++b) { *b = 0; }

  /* Clock/PLL etc. */
  SystemInit();

  /* Call main */
  (void)main();

  /* If main returns, loop forever */
  while (1) { __asm volatile ("wfi"); }
}

void Default_Handler(void) {
  while (1) { __asm volatile ("wfi"); }
}
