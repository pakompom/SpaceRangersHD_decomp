#pragma once

#include "srhd/game/models/model_error.hpp"
#include "srhd/game/save_load.hpp"

#include <cstdint>

namespace srhd::game::models::detail {

inline void validate_version(std::int32_t version) {
  if (version < static_cast<std::int32_t>(kMinimumLoadableSaveVersion) ||
      version > static_cast<std::int32_t>(kCurrentSaveVersion)) {
    throw ModelFormatError("unsupported loaded save version");
  }
}

} // namespace srhd::game::models::detail
