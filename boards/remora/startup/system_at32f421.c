/* Minimal SystemInit for AT32F421 (Remora)
* Keeps clocks/peripherals at reset-safe defaults; vendor HAL can override.
 */
#include <stdint.h>

__attribute__((weak)) void SystemInit(void) {
  /* If you later link AT32 CMSIS, replace this stub with clock tree setup. */
}
