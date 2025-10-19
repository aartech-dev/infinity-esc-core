#include <stdint.h>

/* Minimal SystemInit for AT32F421. Vendor CMSIS/HAL may override. */
__attribute__((weak)) void SystemInit(void) {
  /* Keep reset defaults; clock tree can be configured here if needed. */
}
