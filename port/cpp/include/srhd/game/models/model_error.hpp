#pragma once

#include <stdexcept>
#include <string>

namespace srhd::game::models {

class ModelFormatError : public std::runtime_error {
public:
  explicit ModelFormatError(const std::string& message);
};

} // namespace srhd::game::models
