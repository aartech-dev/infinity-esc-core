#pragma once
/**
 * @file foc_core.hpp
 * @brief Core implementation interface for Field-Oriented Control (FOC).
 */

namespace infinity::esc {

class FocCore {
public:
    /** Initialize FOC controller and internal states */
    static void init();

    /** Run one control update iteration */
    static void update();
};

} // namespace infinity::esc
