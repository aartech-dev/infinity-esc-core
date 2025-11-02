/* Minimal system file for stm32g4. */
#include <stdint.h>

uint32_t SystemCoreClock = 16000000U; /* default 16 MHz HSI */

void SystemInit(void) {
  /* Minimal: rely on ROM defaults. Configure RCC/PLL here if needed. */
}
