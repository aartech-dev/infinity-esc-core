/*
* src/config/config.cpp
 * [placeholder-version: config.cpp v2]
 *
 * @file config.cpp
 * @brief Default Core configuration implementation.
 */

#include <inf_esc_core/config/config.hpp>

namespace inf_esc_core::config {

ESCConfig make_default_config() noexcept {
    // Default member initializers in ESCConfig and substructures already
    // provide sane baseline values. If you want different compile-time
    // defaults, adjust the member initializers in config.hpp.
    ESCConfig cfg{};
    return cfg;
}

} // namespace inf_esc_core::config
