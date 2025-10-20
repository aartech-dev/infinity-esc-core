/* Minimal system file for stm32h7. */
#include <stdint.h>

uint32_t SystemCoreClock = 64000000U; /* example default */

void SystemInit(void) {
  /* Minimal: replace with real H7 clock tree if needed. */
}
