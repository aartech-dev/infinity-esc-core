#include "infinity_esc_core/hal_stm32.hpp"
#include <cstring>
#include <atomic>
#include <algorithm>

#if defined(ESC_TARGET_STM32G4)
#include "stm32g4xx_hal.h"

namespace infinity::esc::hal {

// ============================================================================
// Peripherals (ADC/DMA/TIM1)
// ============================================================================
static ADC_HandleTypeDef hadc1;
static DMA_HandleTypeDef hdma_adc1;
static TIM_HandleTypeDef htim1;

// ----------------------------------------------------------------------------
// ADC DMA frame (IA, IB, VBUS, TEMP)
// ----------------------------------------------------------------------------
static constexpr size_t kAdcFrameCount = 4;
alignas(4) static volatile uint16_t s_adc_dma[kAdcFrameCount];
static uint16_t s_adc_last[kAdcFrameCount];
static std::atomic<uint32_t> s_frame_counter{0};
static std::atomic<bool> s_adc_running{false};

// ----------------------------------------------------------------------------
// Board scaling placeholders (move to board config later)
// ----------------------------------------------------------------------------
static constexpr float kVref      = 3.3f;
static constexpr float kAdcMax    = 4095.0f;
static constexpr float kShuntOhms = 0.0005f;  // 0.5 mΩ
static constexpr float kGain      = 20.0f;    // amplifier gain
static constexpr float kRtop      = 100000.0f;
static constexpr float kRbot      = 3300.0f;
static constexpr float kVbusScale = (kRtop + kRbot) / kRbot;

// ----------------------------------------------------------------------------
// Local state for PWM & BKIN & Gate driver
// ----------------------------------------------------------------------------
static uint32_t s_tim_clk_hz = 0;      // TIM1 input clock
static uint32_t s_arr        = 0;      // Auto-reload value
static uint16_t s_deadtime_ns= 0;      // Requested deadtime (ns)
static bool     s_pwm_armed  = false;  // MOE armed
static std::atomic<bool> s_bkin_fault{false}; // latched BKIN fault

static GatePolarity s_gate_pol;        // runtime polarity config

// ----------------------------------------------------------------------------
// Current offset storage (raw units). Applied automatically in scaling.
// ----------------------------------------------------------------------------
static std::atomic<uint16_t> s_off_ia_raw{0};
static std::atomic<uint16_t> s_off_ib_raw{0};

// ============================================================================
// Helpers
// ============================================================================
static float current_from_raw(uint16_t raw, uint16_t raw_off) {
  // Subtract measured raw offset before converting to voltage
  const int32_t val = static_cast<int32_t>(raw) - static_cast<int32_t>(raw_off);
  // Convert back to a centered ADC code and then to volts
  const float v = (static_cast<float>(val) * kVref) / kAdcMax;
  // Assuming mid-bias near Vref/2 after offset removal is ~0
  // Current = V / (Rs * Gain)
  return v / (kShuntOhms * kGain);
}

static float ntc_to_celsius(uint16_t raw) {
  const float v = (raw * kVref) / kAdcMax;
  // NOTE: placeholder — replace with Steinhart–Hart or lookup table
  return (v - 0.5f) * 100.0f;
}

static uint32_t get_sysclk_hz_() {
  return HAL_RCC_GetSysClockFreq();
}

static void clocks_enable_basic_() {
  __HAL_RCC_DMA1_CLK_ENABLE();
  __HAL_RCC_ADC12_CLK_ENABLE();
  __HAL_RCC_TIM1_CLK_ENABLE();
  // GPIO clocks for PWM and gate-driver pins should be enabled by board init.
}

// Map requested deadtime (ns) to BDTR.DTG encoding (advanced timer scheme).
static uint32_t deadtime_ns_to_dtg_(uint16_t deadtime_ns, uint32_t tim_clk_hz) {
  const float t_ns = 1e9f / static_cast<float>(tim_clk_hz);
  const float want = static_cast<float>(deadtime_ns);

  for (uint32_t dtg = 0; dtg <= 127; ++dtg) {
    if (dtg * t_ns >= want) return dtg;
  }
  for (uint32_t dtg = 128; dtg <= 191; ++dtg) {
    const float dt = (64.0f + (dtg - 64.0f) * 2.0f) * t_ns;
    if (dt >= want) return dtg;
  }
  for (uint32_t dtg = 192; dtg <= 223; ++dtg) {
    const float dt = (32.0f + (dtg - 128.0f) * 8.0f) * t_ns;
    if (dt >= want) return dtg;
  }
  for (uint32_t dtg = 224; dtg <= 255; ++dtg) {
    const float dt = (32.0f + (dtg - 224.0f) * 16.0f) * t_ns;
    if (dt >= want) return dtg;
  }
  return 255;
}

// ============================================================================
// Public init & timing
// ============================================================================
void init() {
  HAL_Init();
  clocks_enable_basic_();
  s_tim_clk_hz = get_sysclk_hz_();
}

uint64_t get_time_us() {
  return static_cast<uint64_t>(HAL_GetTick()) * 1000ULL;
}

void delay_us(uint32_t usec) {
  const uint64_t start = get_time_us();
  while ((get_time_us() - start) < usec) { __NOP(); }
}

// ============================================================================
// ADC (TIM1-triggered, DMA circular) — from TODO #8
// ============================================================================
static void tim1_trigger_init_() {
  htim1.Instance = TIM1;
  htim1.Init.Prescaler         = 0;
  htim1.Init.CounterMode       = TIM_COUNTERMODE_CENTERALIGNED1;
  htim1.Init.Period            = 4000 - 1; // temporary; pwm_init() will set it
  htim1.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  HAL_TIM_Base_Init(&htim1);

  TIM_MasterConfigTypeDef master = {};
  master.MasterOutputTrigger = TIM_TRGO_UPDATE;
  master.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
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

  // IA, IB, VBUS, TEMP — replace with board-specific channels later.
  s.Channel = ADC_CHANNEL_1;  s.Rank = ADC_REGULAR_RANK_1; HAL_ADC_ConfigChannel(&hadc1, &s);
  s.Channel = ADC_CHANNEL_2;  s.Rank = ADC_REGULAR_RANK_2; HAL_ADC_ConfigChannel(&hadc1, &s);
  s.Channel = ADC_CHANNEL_12; s.Rank = ADC_REGULAR_RANK_3; HAL_ADC_ConfigChannel(&hadc1, &s);
  s.Channel = ADC_CHANNEL_13; s.Rank = ADC_REGULAR_RANK_4; HAL_ADC_ConfigChannel(&hadc1, &s);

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
  HAL_TIM_Base_Start(&htim1); // starts update events for ADC triggering
  s_adc_running.store(true, std::memory_order_release);
}

void adc_stop() {
  HAL_TIM_Base_Stop(&htim1);
  HAL_ADC_Stop_DMA(&hadc1);
  s_adc_running.store(false, std::memory_order_release);
}

void adc_read_latest(AdcSample& out) {
  out.raw_i_a  = s_adc_last[0];
  out.raw_i_b  = s_adc_last[1];
  out.raw_vbus = s_adc_last[2];
  out.raw_temp = s_adc_last[3];

  // Apply raw offsets for currents before scaling
  const uint16_t off_a = s_off_ia_raw.load(std::memory_order_acquire);
  const uint16_t off_b = s_off_ib_raw.load(std::memory_order_acquire);

  out.i_a   = current_from_raw(out.raw_i_a, off_a);
  out.i_b   = current_from_raw(out.raw_i_b, off_b);
  out.v_bus = (out.raw_vbus * kVref / kAdcMax) * kVbusScale;
  out.temp_c= ntc_to_celsius(out.raw_temp);
}

// DMA transfer-complete callback
extern "C" void DMA1_Channel1_IRQHandler(void) { HAL_DMA_IRQHandler(&hdma_adc1); }

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc) {
  if (hadc == &hadc1) {
    for (size_t i = 0; i < kAdcFrameCount; ++i) s_adc_last[i] = s_adc_dma[i];
    s_frame_counter.fetch_add(1, std::memory_order_acq_rel);
  }
}

// ============================================================================
// Offset Calibration — TODO #12
// ============================================================================
void adc_calibrate_offsets(uint16_t samples, uint32_t inter_sample_delay_us)
{
  // Safety precondition: outputs should be disarmed by caller.
  const bool was_running = s_adc_running.load(std::memory_order_acquire);
  if (!was_running) {
    // Ensure ADC is running so DMA buffer updates
    adc_start();
    // Small settle time to align to next DMA frames
    delay_us(500);
  }

  uint64_t sum_a = 0;
  uint64_t sum_b = 0;

  for (uint16_t i = 0; i < samples; ++i) {
    // Read the latest DMA-latched frame
    const uint16_t ra = s_adc_last[0];
    const uint16_t rb = s_adc_last[1];
    sum_a += ra;
    sum_b += rb;

    if (inter_sample_delay_us) delay_us(inter_sample_delay_us);
  }

  const uint16_t avg_a = static_cast<uint16_t>(sum_a / samples);
  const uint16_t avg_b = static_cast<uint16_t>(sum_b / samples);

  s_off_ia_raw.store(avg_a, std::memory_order_release);
  s_off_ib_raw.store(avg_b, std::memory_order_release);

  if (!was_running) {
    adc_stop();
  }
}

void adc_set_offsets_raw(uint16_t ia_raw, uint16_t ib_raw)
{
  s_off_ia_raw.store(ia_raw, std::memory_order_release);
  s_off_ib_raw.store(ib_raw, std::memory_order_release);
}

// ============================================================================
// PWM (TIM1 center-aligned 3-phase + complementary + deadtime) — TODO #9
// ============================================================================
static uint32_t duty_to_ccr_(float d_norm, uint32_t arr)
{
  float d = std::clamp(d_norm, -1.0f, 1.0f);
  float up = 0.5f * (d + 1.0f); // [-1..+1] -> [0..1]
  uint32_t ccr = static_cast<uint32_t>(up * static_cast<float>(arr));
  if (ccr > arr) ccr = arr;
  return ccr;
}

void pwm_init(uint32_t pwm_freq_hz, uint16_t deadtime_ns)
{
  s_tim_clk_hz = get_sysclk_hz_();
  const uint32_t psc = 0;
  const uint32_t ticks = (s_tim_clk_hz / (2u * pwm_freq_hz)) - 1u;
  s_arr = std::max<uint32_t>(1, ticks);
  s_deadtime_ns = deadtime_ns;

  htim1.Instance = TIM1;
  htim1.Init.Prescaler         = psc;
  htim1.Init.CounterMode       = TIM_COUNTERMODE_CENTERALIGNED1;
  htim1.Init.Period            = s_arr;
  htim1.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  HAL_TIM_Base_Init(&htim1);

  TIM_MasterConfigTypeDef master = {};
  master.MasterOutputTrigger = TIM_TRGO_UPDATE; // keep for ADC sync
  master.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
  HAL_TIMEx_MasterConfigSynchronization(&htim1, &master);

  TIM_OC_InitTypeDef oc = {};
  oc.OCMode       = TIM_OCMODE_PWM1;
  oc.Pulse        = s_arr / 2;
  oc.OCPolarity   = TIM_OCPOLARITY_HIGH;
  oc.OCNPolarity  = TIM_OCNPOLARITY_HIGH;
  oc.OCFastMode   = TIM_OCFAST_DISABLE;
  oc.OCIdleState  = TIM_OCIDLESTATE_RESET;
  oc.OCNIdleState = TIM_OCNIDLESTATE_RESET;

  HAL_TIM_PWM_Init(&htim1);
  HAL_TIM_PWM_ConfigChannel(&htim1, &oc, TIM_CHANNEL_1);
  HAL_TIM_PWM_ConfigChannel(&htim1, &oc, TIM_CHANNEL_2);
  HAL_TIM_PWM_ConfigChannel(&htim1, &oc, TIM_CHANNEL_3);

  TIM_BreakDeadTimeConfigTypeDef bdtr = {};
  bdtr.OffStateRunMode  = TIM_OSSR_ENABLE;
  bdtr.OffStateIDLEMode = TIM_OSSI_ENABLE;
  bdtr.LockLevel        = TIM_LOCKLEVEL_OFF;
  bdtr.DeadTime         = deadtime_ns_to_dtg_(s_deadtime_ns, s_tim_clk_hz);
  bdtr.BreakState       = TIM_BREAK_DISABLE;     // enabled by pwm_config_bkin()
  bdtr.BreakPolarity    = TIM_BREAKPOLARITY_HIGH;
  bdtr.AutomaticOutput  = TIM_AUTOMATICOUTPUT_DISABLE; // MOE manual
  HAL_TIMEx_ConfigBreakDeadTime(&htim1, &bdtr);

  __HAL_TIM_ENABLE_OCxPRELOAD(&htim1, TIM_CHANNEL_1);
  __HAL_TIM_ENABLE_OCxPRELOAD(&htim1, TIM_CHANNEL_2);
  __HAL_TIM_ENABLE_OCxPRELOAD(&htim1, TIM_CHANNEL_3);

  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_3);

  s_pwm_armed = false; // require explicit arm
}

void pwm_arm_outputs(bool enable)
{
  if (enable) {
    __HAL_TIM_MOE_ENABLE(&htim1);
    s_pwm_armed = true;
  } else {
    __HAL_TIM_MOE_DISABLE(&htim1);
    s_pwm_armed = false;
  }
}

void write_pwm(float a, float b, float c)
{
  __disable_irq();
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, duty_to_ccr_(a, s_arr));
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, duty_to_ccr_(b, s_arr));
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, duty_to_ccr_(c, s_arr));
  __enable_irq();
}

// ============================================================================
// Fast OC via BKIN — TODO #10
// ============================================================================
void pwm_config_bkin(bool enable, bool active_high)
{
  TIM_BreakDeadTimeConfigTypeDef bdtr = {};
  bdtr.OffStateRunMode  = TIM_OSSR_ENABLE;
  bdtr.OffStateIDLEMode = TIM_OSSI_ENABLE;
  bdtr.LockLevel        = TIM_LOCKLEVEL_OFF;
  bdtr.DeadTime         = deadtime_ns_to_dtg_(s_deadtime_ns, s_tim_clk_hz);
  bdtr.BreakState       = enable ? TIM_BREAK_ENABLE : TIM_BREAK_DISABLE;
  bdtr.BreakPolarity    = active_high ? TIM_BREAKPOLARITY_HIGH
                                      : TIM_BREAKPOLARITY_LOW;
  bdtr.AutomaticOutput  = TIM_AUTOMATICOUTPUT_DISABLE; // keep MOE manual
  HAL_TIMEx_ConfigBreakDeadTime(&htim1, &bdtr);

  if (enable) {
    __HAL_TIM_ENABLE_IT(&htim1, TIM_IT_BREAK);
    HAL_NVIC_SetPriority(TIM1_BRK_TIM15_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(TIM1_BRK_TIM15_IRQn);
  } else {
    __HAL_TIM_DISABLE_IT(&htim1, TIM_IT_BREAK);
  }
}

bool pwm_fault_latched() {
  return s_bkin_fault.load(std::memory_order_acquire);
}

void pwm_fault_clear() {
  __HAL_TIM_CLEAR_IT(&htim1, TIM_IT_BREAK);
  s_bkin_fault.store(false, std::memory_order_release);
}

extern "C" void TIM1_BRK_TIM15_IRQHandler(void)
{
  if (__HAL_TIM_GET_IT_SOURCE(&htim1, TIM_IT_BREAK) &&
      __HAL_TIM_GET_FLAG(&htim1, TIM_FLAG_BREAK)) {
    s_bkin_fault.store(true, std::memory_order_release);
    __HAL_TIM_CLEAR_IT(&htim1, TIM_IT_BREAK);
  }
  HAL_TIM_IRQHandler(&htim1);
}

// ============================================================================
// Gate driver control (enable, sleep, fault, reset) — TODO #11
// ============================================================================

static GatePolarity s_gate_pol_local;

void gate_configure_polarity(const GatePolarity& p) {
  s_gate_pol = p;
  s_gate_pol_local = p;
}

// Board must supply GPIO mappings via macros (see header). If absent, no-ops.
static void config_output_(GPIO_TypeDef* port, uint16_t pin, GPIO_Pull pull = GPIO_NOPULL) {
  if (!port) return;
  GPIO_InitTypeDef cfg = {};
  cfg.Pin   = pin;
  cfg.Mode  = GPIO_MODE_OUTPUT_PP;
  cfg.Pull  = pull;
  cfg.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(port, &cfg);
}

static void config_input_(GPIO_TypeDef* port, uint16_t pin, GPIO_Pull pull = GPIO_PULLUP) {
  if (!port) return;
  GPIO_InitTypeDef cfg = {};
  cfg.Pin   = pin;
  cfg.Mode  = GPIO_MODE_INPUT;
  cfg.Pull  = pull;
  cfg.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(port, &cfg);
}

void gate_init()
{
#if defined(GATE_EN_GPIO_Port) && defined(GATE_EN_Pin)
  config_output_(GATE_EN_GPIO_Port, GATE_EN_Pin);
  HAL_GPIO_WritePin(GATE_EN_GPIO_Port, GATE_EN_Pin,
                    s_gate_pol.en_active_high ? GPIO_PIN_RESET : GPIO_PIN_SET);
#endif

#if defined(GATE_SLEEP_GPIO_Port) && defined(GATE_SLEEP_Pin)
  config_output_(GATE_SLEEP_GPIO_Port, GATE_SLEEP_Pin);
  const GPIO_PinState sleep_state =
      s_gate_pol.sleep_active_low ? GPIO_PIN_RESET : GPIO_PIN_SET;
  HAL_GPIO_WritePin(GATE_SLEEP_GPIO_Port, GATE_SLEEP_Pin, sleep_state);
#endif

#if defined(GATE_RESET_GPIO_Port) && defined(GATE_RESET_Pin)
  config_output_(GATE_RESET_GPIO_Port, GATE_RESET_Pin);
  const GPIO_PinState rst_idle =
      s_gate_pol.reset_active_low ? GPIO_PIN_SET : GPIO_PIN_RESET;
  HAL_GPIO_WritePin(GATE_RESET_GPIO_Port, GATE_RESET_Pin, rst_idle);
#endif

#if defined(GATE_FAULT_GPIO_Port) && defined(GATE_FAULT_Pin)
  config_input_(GATE_FAULT_GPIO_Port, GATE_FAULT_Pin,
                s_gate_pol.fault_active_low ? GPIO_PULLUP : GPIO_PULLDOWN);
#endif
}

void gate_enable(bool enable)
{
#if defined(GATE_EN_GPIO_Port) && defined(GATE_EN_Pin)
  const bool want_high = (enable == s_gate_pol.en_active_high);
  HAL_GPIO_WritePin(GATE_EN_GPIO_Port, GATE_EN_Pin,
                    want_high ? GPIO_PIN_SET : GPIO_PIN_RESET);
#else
  (void)enable;
#endif
}

void gate_sleep(bool sleep)
{
#if defined(GATE_SLEEP_GPIO_Port) && defined(GATE_SLEEP_Pin)
  const bool drive_high =
      (s_gate_pol.sleep_active_low ? !sleep : sleep);
  HAL_GPIO_WritePin(GATE_SLEEP_GPIO_Port, GATE_SLEEP_Pin,
                    drive_high ? GPIO_PIN_SET : GPIO_PIN_RESET);
#else
  (void)sleep;
#endif
}

void gate_reset_pulse(uint32_t low_time_us)
{
#if defined(GATE_RESET_GPIO_Port) && defined(GATE_RESET_Pin)
  if (s_gate_pol.reset_active_low) {
    HAL_GPIO_WritePin(GATE_RESET_GPIO_Port, GATE_RESET_Pin, GPIO_PIN_RESET);
    delay_us(low_time_us);
    HAL_GPIO_WritePin(GATE_RESET_GPIO_Port, GATE_RESET_Pin, GPIO_PIN_SET);
  } else {
    HAL_GPIO_WritePin(GATE_RESET_GPIO_Port, GATE_RESET_Pin, GPIO_PIN_SET);
    delay_us(low_time_us);
    HAL_GPIO_WritePin(GATE_RESET_GPIO_Port, GATE_RESET_Pin, GPIO_PIN_RESET);
  }
#else
  (void)low_time_us;
#endif
}

bool gate_fault_active()
{
#if defined(GATE_FAULT_GPIO_Port) && defined(GATE_FAULT_Pin)
  GPIO_PinState s = HAL_GPIO_ReadPin(GATE_FAULT_GPIO_Port, GATE_FAULT_Pin);
  const bool level_high = (s == GPIO_PIN_SET);
  return s_gate_pol.fault_active_low ? !level_high : level_high;
#else
  return false;
#endif
}

} // namespace infinity::esc::hal

#else  // Host build (non-STM32G4) ============================================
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

// ADC stubs
void adc_init_sync() {}
void adc_start() {}
void adc_stop() {}
void adc_read_latest(AdcSample& out) { out = {}; }
void adc_calibrate_offsets(uint16_t, uint32_t) {}
void adc_set_offsets_raw(uint16_t, uint16_t) {}

// PWM stubs
void pwm_init(uint32_t, uint16_t) {}
void pwm_arm_outputs(bool) {}
void write_pwm(float, float, float) {}

// BKIN stubs
void pwm_config_bkin(bool, bool) {}
bool pwm_fault_latched() { return false; }
void pwm_fault_clear() {}

// Gate driver stubs
void gate_configure_polarity(const GatePolarity&) {}
void gate_init() {}
void gate_enable(bool) {}
void gate_sleep(bool) {}
void gate_reset_pulse(uint32_t) {}
bool gate_fault_active() { return false; }

} // namespace infinity::esc::hal
#endif
