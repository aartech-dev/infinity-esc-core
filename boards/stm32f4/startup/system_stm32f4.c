/* Minimal system file for stm32f4. */
#include <stdint.h>

uint32_t SystemCoreClock = 16000000U;

void SystemInit(void) {
  /* Configure clocks as needed for F4; minimal stub keeps defaults. */
}
