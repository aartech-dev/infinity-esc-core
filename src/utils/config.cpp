#include "infinity_esc_core/config.hpp"

namespace infinity::esc {

  // Static default instance
  static ESCConfig default_cfg{};

  const ESCConfig& DefaultConfig() {
    return default_cfg;
  }

} // namespace infinity::esc
