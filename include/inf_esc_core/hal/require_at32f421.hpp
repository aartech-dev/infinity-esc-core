#pragma once
// Compile-time guard to ensure board overlays provide mandatory HAL mappings
// for AT32F421 targets. If any of these macros are missing, the build fails.
// Required symbols are intentionally generic to keep boards free to wire
// whatever TIM/ADC/DMA/UART they need behind these names.

// ---- PWM / Timer (high-side driver) ----
#ifndef AT32F421_PWM_TIMER
#  error "AT32F421_PWM_TIMER is not defined (e.g., TIM1). Define it in your board overlay."
#endif
#ifndef AT32F421_PWM_DEADTIME_NS
#  error "AT32F421_PWM_DEADTIME_NS is not defined (integer nanoseconds)."
#endif

// ---- ADC channels (current / vbus / temp) ----
#ifndef AT32F421_ADC_I_PHASE_CH
#  error "AT32F421_ADC_I_PHASE_CH is not defined (phase current ADC channel)."
#endif
#ifndef AT32F421_ADC_VBUS_CH
#  error "AT32F421_ADC_VBUS_CH is not defined (bus voltage ADC channel)."
#endif
#ifndef AT32F421_ADC_TEMP_CH
#  error "AT32F421_ADC_TEMP_CH is not defined (board temperature ADC channel)."
#endif

// ---- DMA resources ----
#ifndef AT32F421_DMA_PWM_TX
#  error "AT32F421_DMA_PWM_TX is not defined (DMA channel/stream for PWM updates)."
#endif
#ifndef AT32F421_DMA_ADC_RX
#  error "AT32F421_DMA_ADC_RX is not defined (DMA channel/stream for ADC sampling)."
#endif

// ---- UART (debug / telemetry) ----
#ifndef AT32F421_UART_DEBUG
#  error "AT32F421_UART_DEBUG is not defined (e.g., USART1)."
#endif

// ---- Sanity ranges (soft checks as static_asserts) ----
#ifndef AT32F421_PWM_FREQUENCY_HZ
#  error "AT32F421_PWM_FREQUENCY_HZ is not defined (carrier frequency)."
#endif

static_assert(AT32F421_PWM_DEADTIME_NS >= 100 && AT32F421_PWM_DEADTIME_NS <= 1000,
              "AT32F421_PWM_DEADTIME_NS should be within 100..1000 ns for Remora v1.x");
static_assert(AT32F421_PWM_FREQUENCY_HZ >= 16000 && AT32F421_PWM_FREQUENCY_HZ <= 48000,
              "AT32F421_PWM_FREQUENCY_HZ expected in 16..48 kHz range for Remora v1.x");

// Optional: DSHOT guard (1200 not supported on AT32F421)
#ifdef AT32F421_DSHOT_MODE
static_assert(AT32F421_DSHOT_MODE == 150 || AT32F421_DSHOT_MODE == 300 || AT32F421_DSHOT_MODE == 600,
              "AT32F421_DSHOT_MODE must be 150, 300 or 600 (1200 not supported).");
#endif
