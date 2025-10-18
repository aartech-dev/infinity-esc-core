#pragma once
/**
 * @file hal_stub.hpp
 * @brief Stub for MCU hardware abstraction (e.g. STM32 HAL replacement).
 */

namespace infinity::esc {

class HALStub {
public:
    /** Initialize MCU peripherals or mock environment */
    static void init();
};

} // namespace infinity::esc
