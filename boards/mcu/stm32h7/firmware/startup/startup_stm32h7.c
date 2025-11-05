/* Minimal startup for stm32g4. */
#include <stdint.h>
#include <stddef.h>

extern int main(void);
extern void SystemInit(void);

void Default_Handler(void);
void Reset_Handler(void);

void NMI_Handler(void)          __attribute__ ((weak, alias("Default_Handler")));
void HardFault_Handler(void)    __attribute__ ((weak, alias("Default_Handler")));
void MemManage_Handler(void)    __attribute__ ((weak, alias("Default_Handler")));
void BusFault_Handler(void)     __attribute__ ((weak, alias("Default_Handler")));
void UsageFault_Handler(void)   __attribute__ ((weak, alias("Default_Handler")));
void SVC_Handler(void)          __attribute__ ((weak, alias("Default_Handler")));
void DebugMon_Handler(void)     __attribute__ ((weak, alias("Default_Handler")));
void PendSV_Handler(void)       __attribute__ ((weak, alias("Default_Handler")));
void SysTick_Handler(void)      __attribute__ ((weak, alias("Default_Handler")));

extern unsigned long _estack;

__attribute__ ((section(".isr_vector")))
void (* const g_pfnVectors[])(void) = {
  (void (*)(void))(&_estack), /* Initial stack pointer */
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
};

static inline void __libc_init_array(void) {
  extern void (*__preinit_array_start[])(void) __attribute__((weak));
  extern void (*__preinit_array_end[])(void)   __attribute__((weak));
  extern void (*__init_array_start[])(void)    __attribute__((weak));
  extern void (*__init_array_end[])(void)      __attribute__((weak));

  size_t count, i;
  count = __preinit_array_end - __preinit_array_start;
  for (i = 0; i < count; i++) __preinit_array_start[i]();

  extern void _init(void) __attribute__((weak));
  if (_init) _init();

  count = __init_array_end - __init_array_start;
  for (i = 0; i < count; i++) __init_array_start[i]();
}

void Reset_Handler(void) {
  extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss;
  /* Copy data */
  uint32_t *src = &_sidata;
  uint32_t *dst = &_sdata;
  while (dst < &_edata) { *dst++ = *src++; }
  /* Zero bss */
  for (dst = &_sbss; dst < &_ebss; ) { *dst++ = 0; }

  SystemInit();
  __libc_init_array();
  main();
  for(;;) {}
}

void Default_Handler(void) {
  for(;;) {}
}
