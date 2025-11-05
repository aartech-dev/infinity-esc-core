/* startup_at32f421.c
 *
 * Minimal Cortex-M4 startup for AT32F421 (Remora-class target).
 * - Vector table in .isr_vector
 * - Reset_Handler initializes .data/.bss, calls SystemInit(), then main()
 * - Weak default IRQ handlers fall back to a clean system reset
 *
 * Linker symbols (_estack, _sidata, _sdata, _edata, _sbss, _ebss)
 * are provided by at32f421_flash.ld.
 *
 * NOTE: Pure C. Comments in English by project policy.
 */

#include <stdint.h>

/* --- Attr helpers -------------------------------------------------------- */
#if defined(__GNUC__)
  #define ATTR_USED     __attribute__((used))
  #define ATTR_SECTION(x) __attribute__((section(x)))
  #define ATTR_NORETURN __attribute__((noreturn))
#else
  #define ATTR_USED
  #define ATTR_SECTION(x)
  #define ATTR_NORETURN
#endif

/* --- Externals ----------------------------------------------------------- */

int  main(void);
void SystemInit(void);

/* Linker script symbols */
/* NOLINTBEGIN(bugprone-reserved-identifier) */
extern uint32_t _estack;
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss;
/* NOLINTEND(bugprone-reserved-identifier) */

/* --- Local utilities ----------------------------------------------------- */

/* Trigger a system reset without CMSIS (AIRCR write with VECTKEY) */
static inline ATTR_NORETURN void __system_reset(void) {
  volatile uint32_t * const AIRCR = (uint32_t*)0xE000ED0CUL; /* SCB->AIRCR */
  const uint32_t VECTKEY = 0x5FAu << 16;
  *AIRCR = VECTKEY | (1u << 2); /* SYSRESETREQ */
  /* Ensure write completes before waiting */
  __asm volatile ("dsb");
  __asm volatile ("isb");
  /* Wait for the reset to take effect. Marked noreturn to silence analyzers. */
  for (;;) { __asm volatile ("wfi"); }
}

/* --- Core handler prototypes -------------------------------------------- */

void Reset_Handler(void);
void Default_Handler(void);

/* Map weak IRQs to Default_Handler (less parser noise than alias attribute) */
#pragma weak NMI_Handler        = Default_Handler
#pragma weak HardFault_Handler  = Default_Handler
#pragma weak MemManage_Handler  = Default_Handler
#pragma weak BusFault_Handler   = Default_Handler
#pragma weak UsageFault_Handler = Default_Handler
#pragma weak SVC_Handler        = Default_Handler
#pragma weak DebugMon_Handler   = Default_Handler
#pragma weak PendSV_Handler     = Default_Handler
#pragma weak SysTick_Handler    = Default_Handler

void NMI_Handler(void);
void HardFault_Handler(void);
void MemManage_Handler(void);
void BusFault_Handler(void);
void UsageFault_Handler(void);
void SVC_Handler(void);
void DebugMon_Handler(void);
void PendSV_Handler(void);
void SysTick_Handler(void);

/* --- Vector table -------------------------------------------------------- */

typedef void (*isr_handler_t)(void);

#ifndef VTABLE_EXT_IRQ_COUNT
  /* AT32F421 has up to 32 external IRQs; keep the table conservative. */
  #define VTABLE_EXT_IRQ_COUNT 32
#endif

/* Place table into .isr_vector and keep it.  !!! NOTE THE COMMA !!! */
isr_handler_t const g_pfnVectors[]
    ATTR_SECTION(".isr_vector") ATTR_USED = {
  /* Initial stack pointer */
  (isr_handler_t)&_estack,

  /* Cortex-M core handlers */
  Reset_Handler,
  NMI_Handler,
  HardFault_Handler,
  MemManage_Handler,
  BusFault_Handler,
  UsageFault_Handler,
  0, 0, 0, 0,            /* Reserved (4) */
  SVC_Handler,
  DebugMon_Handler,
  0,                     /* Reserved */
  PendSV_Handler,
  SysTick_Handler,

  /* External IRQs (device specific). Default to Default_Handler. */
#define DH Default_Handler
  DH, DH, DH, DH, DH, DH, DH, DH,      /*  0.. 7 */
  DH, DH, DH, DH, DH, DH, DH, DH,      /*  8..15 */
  DH, DH, DH, DH, DH, DH, DH, DH,      /* 16..23 */
  DH, DH, DH, DH, DH, DH, DH, DH       /* 24..31 */
#undef DH
};

/* Stable symbol for VTOR consumers (e.g., in SystemInit) */
const void * const _isr_vector ATTR_USED = (const void*)g_pfnVectors;

/* --- Reset and default handlers ----------------------------------------- */

void Reset_Handler(void)
{
  /* Copy .data from flash to RAM */
  /* NOLINTNEXTLINE(bugprone-reserved-identifier) */
  uint32_t *src = &_sidata;
  /* NOLINTNEXTLINE(bugprone-reserved-identifier) */
  uint32_t *dst = &_sdata;
  while (dst < &_edata) { *dst++ = *src++; }

  /* Zero .bss */
  for (uint32_t *b = &_sbss; b < &_ebss; ++b) { *b = 0; }

  /* Basic system setup (vendor may override SystemInit) */
  SystemInit();

  (void)main();

  /* If main returns, perform a clean system reset */
  __system_reset();
}

/* Mark Default_Handler as noreturn to avoid “endless loop” warnings
 * in tools that inline it into weak IRQs. */
ATTR_NORETURN void Default_Handler(void)
{
  __system_reset();
}
