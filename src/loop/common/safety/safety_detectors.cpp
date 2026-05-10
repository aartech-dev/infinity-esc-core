/**
 * @file safety_detectors.cpp
 * @brief Safety detectors implementation (Core).
 *
 * Implements debounce + hysteresis in integer/raw domain and publishes
 * SafetyEvents. No atomics: these run in the inner loop (single producer)
 * and update the Safety latch via Safety publish/commit primitives.
 *
 * Hot path discipline: detector_vbus_update and detector_hardware_trips
 * run on every inner-loop tick. The platform-faults rev_1 symbol is
 * pinned once via detector_reset() at init time so we do not pay a symbol
 * reference per tick.
 *
 * [placeholder-version: safety_detectors.cpp v4]
 */

#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/api_platform_faults.hpp>
#include <inf_esc_core/loop/common/safety/safety_detectors.hpp>

namespace {

  using inf_esc_core::base::u16;
  using inf_esc_core::base::u32;
  namespace safety_api = inf_esc_core::loop::common::safety::api;

  // Debounce counters (deterministic).
  static u16 g_cnt_ov = 0;
  static u16 g_cnt_uv = 0;
  static u16 g_cnt_adc_sanity = 0;

  // Compile-time thresholds (raw domain). Override via build defines if needed.
#ifndef INF_ESC_SAFETY_VBUS_OVER_HI_RAW
#define INF_ESC_SAFETY_VBUS_OVER_HI_RAW 3800
#endif

#ifndef INF_ESC_SAFETY_VBUS_OVER_LO_RAW
#define INF_ESC_SAFETY_VBUS_OVER_LO_RAW 3600
#endif

#ifndef INF_ESC_SAFETY_VBUS_UNDER_LO_RAW
#define INF_ESC_SAFETY_VBUS_UNDER_LO_RAW 900
#endif

#ifndef INF_ESC_SAFETY_VBUS_UNDER_HI_RAW
#define INF_ESC_SAFETY_VBUS_UNDER_HI_RAW 1000
#endif

#ifndef INF_ESC_SAFETY_ADC_MIN_RAW
#define INF_ESC_SAFETY_ADC_MIN_RAW 1
#endif

#ifndef INF_ESC_SAFETY_ADC_MAX_RAW
#define INF_ESC_SAFETY_ADC_MAX_RAW 4094
#endif

#ifndef INF_ESC_SAFETY_DEBOUNCE_LIMIT
#define INF_ESC_SAFETY_DEBOUNCE_LIMIT 8
#endif

  static constexpr u16 VBUS_OVER_HI_RAW  = static_cast<u16>(INF_ESC_SAFETY_VBUS_OVER_HI_RAW);
  static constexpr u16 VBUS_OVER_LO_RAW  = static_cast<u16>(INF_ESC_SAFETY_VBUS_OVER_LO_RAW);
  static constexpr u16 VBUS_UNDER_LO_RAW = static_cast<u16>(INF_ESC_SAFETY_VBUS_UNDER_LO_RAW);
  static constexpr u16 VBUS_UNDER_HI_RAW = static_cast<u16>(INF_ESC_SAFETY_VBUS_UNDER_HI_RAW);

  static constexpr u16 ADC_MIN_RAW = static_cast<u16>(INF_ESC_SAFETY_ADC_MIN_RAW);
  static constexpr u16 ADC_MAX_RAW = static_cast<u16>(INF_ESC_SAFETY_ADC_MAX_RAW);

  static constexpr u16 DEBOUNCE_LIMIT = static_cast<u16>(INF_ESC_SAFETY_DEBOUNCE_LIMIT);

  static inline void publish_evt(
      u16 code,
      safety_api::Severity sev,
      safety_api::EventSource src,
      u32 ts,
      u32 ctx) noexcept {

    safety_api::SafetyEvent e{};
    e.code = code;
    e.severity = sev;
    e.source = src;
    e.timestamp = ts;
    e.context = ctx;

    safety_api::publish(e);
  }

} // namespace

namespace inf_esc_core::loop::common::safety {

void detector_reset() noexcept {
  // Linker-pinned revision gate for the platform faults ABI: invoking the
  // noexcept no-op symbol forces it to be required at link time. Done once
  // at init/reset so the inner-loop hot path stays free of the symbol
  // reference.
  inf_esc_core_hal_faults_api_rev_1();

  g_cnt_ov = 0;
  g_cnt_uv = 0;
  g_cnt_adc_sanity = 0;
}

void detector_vbus_update(u16 vbus_raw, u32 timestamp) noexcept {
  // ADC sanity (raw range guard).
  const bool adc_bad = (vbus_raw < ADC_MIN_RAW) || (vbus_raw > ADC_MAX_RAW);
  if (adc_bad) {
    if (g_cnt_adc_sanity < 0xFFFFu) {
      ++g_cnt_adc_sanity;
    }
  } else {
    g_cnt_adc_sanity = 0;
  }

  if (g_cnt_adc_sanity >= DEBOUNCE_LIMIT) {
    publish_evt(
        0x0003u,
        safety_api::Severity::fatal,
        safety_api::EventSource::adc,
        timestamp,
        static_cast<u32>(vbus_raw));
  }

  // Over-voltage window with hysteresis and debounce.
  if (vbus_raw >= VBUS_OVER_HI_RAW) {
    if (g_cnt_ov < 0xFFFFu) {
      ++g_cnt_ov;
    }
  } else if (vbus_raw <= VBUS_OVER_LO_RAW) {
    g_cnt_ov = 0;
  }

  if (g_cnt_ov >= DEBOUNCE_LIMIT) {
    publish_evt(
        0x0001u,
        safety_api::Severity::fatal,
        safety_api::EventSource::adc,
        timestamp,
        static_cast<u32>(vbus_raw));
  }

  // Under-voltage window with hysteresis and debounce.
  if (vbus_raw <= VBUS_UNDER_LO_RAW) {
    if (g_cnt_uv < 0xFFFFu) {
      ++g_cnt_uv;
    }
  } else if (vbus_raw >= VBUS_UNDER_HI_RAW) {
    g_cnt_uv = 0;
  }

  if (g_cnt_uv >= DEBOUNCE_LIMIT) {
    publish_evt(
        0x0002u,
        safety_api::Severity::fatal,
        safety_api::EventSource::adc,
        timestamp,
        static_cast<u32>(vbus_raw));
  }
}

void detector_hardware_trips(u32 timestamp) noexcept {
  if (inf_esc_core_hal_fault_bkin_latched() != 0u) {
    publish_evt(
        0x0004u,
        safety_api::Severity::fatal,
        safety_api::EventSource::motor,
        timestamp,
        0u);
  }

  if (inf_esc_core_hal_fault_gate_active() != 0u) {
    publish_evt(
        0x0005u,
        safety_api::Severity::fatal,
        safety_api::EventSource::motor,
        timestamp,
        0u);
  }
}

} // namespace inf_esc_core::loop::common::safety
