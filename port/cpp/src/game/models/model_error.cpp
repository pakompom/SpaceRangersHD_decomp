#include "srhd/game/models/model_error.hpp"

namespace srhd::game::models {

ModelFormatError::ModelFormatError(const std::string& message)
    : std::runtime_error(message) {}

} // namespace srhd::game::models
