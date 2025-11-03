#include "inf_esc_core/config.hpp"

namespace inf_esc_core {

  // Static default instance
  static ESCConfig default_cfg{};

  const ESCConfig& DefaultConfig() {
    return default_cfg;
  }

} // namespace inf_esc
