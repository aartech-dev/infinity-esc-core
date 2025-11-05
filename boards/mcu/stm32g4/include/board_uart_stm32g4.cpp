#include <cstdint>
#include <cstddef>
#include <cstring>

// Build-time guard: compile this only when building for STM32G4 target,
// but allow clean host build even if no CubeMX headers exist.
#ifdef ESC_TARGET_STM32G4

// --- HAL types are only needed in embedded build. ---
// If you do NOT build together with CubeMX sources, comment this out or
// provide the include directory for STM32 HAL in CMake (-I path_to_hal).
#if __has_include("stm32g4xx_hal.h")
  extern "C" {
  #include "stm32g4xx_hal.h"
  }
#else
  // Minimal forward declarations to satisfy compiler
  extern "C" struct UART_HandleTypeDef { void* hdmarx; };
  extern "C" UART_HandleTypeDef huart2;
  extern "C" void MX_USART2_UART_Init(void);
  #define HAL_OK 0
  inline int HAL_UART_Transmit(UART_HandleTypeDef*, uint8_t*, uint16_t, uint32_t) { return HAL_OK; }
  inline int HAL_UART_Receive_DMA(UART_HandleTypeDef*, uint8_t*, uint16_t) { return HAL_OK; }
  inline uint32_t __HAL_DMA_GET_COUNTER(void*) { return 0; }
#endif

extern "C" bool   board_uart_init();
extern "C" size_t board_uart_write(const char* data, size_t n);
extern "C" size_t board_uart_read_nonblocking(char* buf, size_t max_n);

static constexpr size_t RX_BUF_SIZE = 256;
static uint8_t rx_dma_buf[RX_BUF_SIZE];
static volatile size_t rx_head = 0;
static volatile size_t rx_tail = 0;

static inline size_t dma_head_index() {
#if __has_include("stm32g4xx_hal.h")
  const uint32_t remaining = __HAL_DMA_GET_COUNTER(huart2.hdmarx);
  return (RX_BUF_SIZE - (remaining % RX_BUF_SIZE)) % RX_BUF_SIZE;
#else
  return rx_head; // stub for host build
#endif
}

extern "C" bool board_uart_init() {
#if __has_include("stm32g4xx_hal.h")
  MX_USART2_UART_Init();
  HAL_UART_Receive_DMA(&huart2, rx_dma_buf, RX_BUF_SIZE);
  rx_head = dma_head_index();
  rx_tail = rx_head;
  return true;
#else
  // host stub
  return false;
#endif
}

extern "C" size_t board_uart_write(const char* data, size_t n) {
#if __has_include("stm32g4xx_hal.h")
  if (!data || n == 0) return 0;
  if (HAL_OK == HAL_UART_Transmit(&huart2, (uint8_t*)data, (uint16_t)n, 10))
    return n;
  return 0;
#else
  (void)data; (void)n;
  return 0;
#endif
}

extern "C" size_t board_uart_read_nonblocking(char* buf, size_t max_n) {
#if __has_include("stm32g4xx_hal.h")
  if (!buf || max_n == 0) return 0;
  const size_t head_now = dma_head_index();
  size_t read = 0;
  while (rx_tail != head_now && read < max_n) {
    buf[read++] = rx_dma_buf[rx_tail];
    rx_tail = (rx_tail + 1) % RX_BUF_SIZE;
  }
  return read;
#else
  (void)buf; (void)max_n;
  return 0;
#endif
}

#else  // not ESC_TARGET_STM32G4
// Empty TU to keep build clean on host/other boards
static int _dummy_uart_g4 = 0;
#endif
