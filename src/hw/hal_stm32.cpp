#include "infinity_esc_core/hal_stm32.hpp"
#include <cstring>
#include <atomic>

#if defined(ESC_TARGET_STM32G4)
#include "stm32g4xx_hal.h"

namespace infinity::esc::hal {

// -----------------------------------------------------------------------------
// Local peripherals and DMA frame
// -----------------------------------------------------------------------------
static ADC_HandleTypeDef hadc1;
static DMA_HandleTypeDef hdma_adc1;
static TIM_HandleTypeDef htim1;

static constexpr size_t kAdcFrameCount = 4;
alignas(4) static volatile uint16_t s_adc_dma[kAdcFrameCount];
static uint16_t s_adc_last[kAdcFrameCount];
static std::atomic<uint32_t> s_frame_counter{0};

// -----------------------------------------------------------------------------
// Board-specific placeholder constants (to be moved into board config)
// -----------------------------------------------------------------------------
static constexpr float kVref      = 3.3f;
static constexpr float kAdcMax    = 4095.0f;
static constexpr float kShuntOhms = 0.0005f;  // 0.5 mΩ
static constexpr float kGain      = 20.0f;    // amplifier gain
static constexpr float kRtop      = 100000.0f;
static constexpr float kRbot      = 3300.0f;
static constexpr float kVbusScale = (kRtop + kRbot) / kRbot;

// -----------------------------------------------------------------------------
// Helpers for simple scaling
// -----------------------------------------------------------------------------
static float current_from_raw(uint16_t raw) {
  const float v = (raw * kVref) / kAdcMax;
  const float v_diff = v - (kVref * 0.5f);
  return v_diff / (kShuntOhms * kGain);
}

static float ntc_to_celsius(uint16_t raw) {
  const float v = (raw * kVref) / kAdcMax;
  // crude placeholder conversion
  return (v - 0.5f) * 100.0f;
}

// -----------------------------------------------------------------------------
// Initialization and timing
// -----------------------------------------------------------------------------
void init() {
  HAL_Init();
  __HAL_RCC_DMA1_CLK_ENABLE();
  __HAL_RCC_ADC12_CLK_ENABLE();
  __HAL_RCC_TIM1_CLK_ENABLE();
}

uint64_t get_time_us() {
  return static_cast<uint64_t>(HAL_GetTick()) * 1000ULL;
}

void delay_us(uint32_t usec) {
  const uint64_t start = get_time_us();
  while ((get_time_us() - start) < usec) { __NOP(); }
}

// -----------------------------------------------------------------------------
// ADC synchronized with TIM1 trigger
// -----------------------------------------------------------------------------
static void tim1_trigger_init_() {
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 0;
  htim1.Init.CounterMode = TIM_COUNTERMODE_CENTERALIGNED1;
  htim1.Init.Period = 4000 - 1; // adjustable sampling period
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  HAL_TIM_Base_Init(&htim1);

  TIM_MasterConfigTypeDef master = {};
  master.MasterOutputTrigger = TIM_TRGO_UPDATE;
  master.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  HAL_TIMEx_MasterConfigSynchronization(&htim1, &master);
}

static void adc1_regular_dma_init_() {
  hadc1.Instance = ADC1;
  hadc1.Init.Resolution            = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode          = ADC_SCAN_ENABLE;
  hadc1.Init.ContinuousConvMode    = DISABLE;
  hadc1.Init.NbrOfConversion       = kAdcFrameCount;
  hadc1.Init.ExternalTrigConv      = ADC_EXTERNALTRIG_T1_TRGO;
  hadc1.Init.ExternalTrigConvEdge  = ADC_EXTERNALTRIGCONVEDGE_RISING;
  hadc1.Init.DMAContinuousRequests = ENABLE;
  HAL_ADC_Init(&hadc1);
  HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);

  ADC_ChannelConfTypeDef s = {};
  s.SamplingTime = ADC_SAMPLETIME_19CYCLES_5;

  s.Channel = ADC_CHANNEL_1; s.Rank = ADC_REGULAR_RANK_1; HAL_ADC_ConfigChannel(&hadc1,&s);
  s.Channel = ADC_CHANNEL_2; s.Rank = ADC_REGULAR_RANK_2; HAL_ADC_ConfigChannel(&hadc1,&s);
  s.Channel = ADC_CHANNEL_12; s.Rank = ADC_REGULAR_RANK_3; HAL_ADC_ConfigChannel(&hadc1,&s);
  s.Channel = ADC_CHANNEL_13; s.Rank = ADC_REGULAR_RANK_4; HAL_ADC_ConfigChannel(&hadc1,&s);

  hdma_adc1.Instance                 = DMA1_Channel1;
  hdma_adc1.Init.Request             = DMA_REQUEST_ADC1;
  hdma_adc1.Init.Direction           = DMA_PERIPH_TO_MEMORY;
  hdma_adc1.Init.PeriphInc           = DMA_PINC_DISABLE;
  hdma_adc1.Init.MemInc              = DMA_MINC_ENABLE;
  hdma_adc1.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
  hdma_adc1.Init.MemDataAlignment    = DMA_MDATAALIGN_HALFWORD;
  hdma_adc1.Init.Mode                = DMA_CIRCULAR;
  hdma_adc1.Init.Priority            = DMA_PRIORITY_HIGH;
  HAL_DMA_Init(&hdma_adc1);
  __HAL_LINKDMA(&hadc1, DMA_Handle, hdma_adc1);

  HAL_NVIC_SetPriority(DMA1_Channel1_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel1_IRQn);
}

void adc_init_sync() {
  tim1_trigger_init_();
  adc1_regular_dma_init_();
  std::memset((void*)s_adc_last, 0, sizeof(s_adc_last));
  s_frame_counter.store(0, std::memory_order_release);
}

void adc_start() {
  HAL_ADC_Start_DMA(&hadc1, (uint32_t*)s_adc_dma, kAdcFrameCount);
  HAL_TIM_Base_Start(&htim1);
}

void adc_stop() {
  HAL_TIM_Base_Stop(&htim1);
  HAL_ADC_Stop_DMA(&hadc1);
}

void adc_read_latest(AdcSample& out) {
  out.raw_i_a  = s_adc_last[0];
  out.raw_i_b  = s_adc_last[1];
  out.raw_vbus = s_adc_last[2];
  out.raw_temp = s_adc_last[3];

  out.i_a   = current_from_raw(out.raw_i_a);
  out.i_b   = current_from_raw(out.raw_i_b);
  out.v_bus = (out.raw_vbus * kVref / kAdcMax) * kVbusScale;
  out.temp_c= ntc_to_celsius(out.raw_temp);
}

// DMA transfer-complete callback
extern "C" void DMA1_Channel1_IRQHandler(void) {
  HAL_DMA_IRQHandler(&hdma_adc1);
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc) {
  if (hadc == &hadc1) {
    for (size_t i = 0; i < kAdcFrameCount; ++i)
      s_adc_last[i] = s_adc_dma[i];
    s_frame_counter.fetch_add(1, std::memory_order_acq_rel);
  }
}

// -----------------------------------------------------------------------------
// PWM stub (next TODO items will implement SVPWM)
// -----------------------------------------------------------------------------
void write_pwm(float, float, float) {}

} // namespace infinity::esc::hal

#else  // Host build -----------------------------------------------------------
#include <chrono>
#include <thread>
namespace infinity::esc::hal {
void init() {}
uint64_t get_time_us() {
  using namespace std::chrono;
  static const auto start = steady_clock::now();
  return duration_cast<microseconds>(steady_clock::now() - start).count();
}
void delay_us(uint32_t usec) {
  std::this_thread::sleep_for(std::chrono::microseconds(usec));
}
void adc_init_sync() {}
void adc_start() {}
void adc_stop() {}
void adc_read_latest(AdcSample& out) { out = {}; }
void write_pwm(float, float, float) {}
} // namespace infinity::esc::hal
#endif
