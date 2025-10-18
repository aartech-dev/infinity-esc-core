#pragma once
/**
 * @file safety.hpp
 * @brief Safety monitoring for voltage, current and thermal conditions.
 */

namespace infinity::esc {

class Safety {
public:
    /** Perform safety checks and fault detection */
    static void check();
};

} // namespace infinity::esc
