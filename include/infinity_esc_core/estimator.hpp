#pragma once
/**
 * @file estimator.hpp
 * @brief Observer/Estimator for rotor position and speed.
 */

namespace infinity::esc {

class Estimator {
public:
    /** Returns the current estimated speed in rad/s */
    float getSpeed() const;
};

} // namespace infinity::esc
