#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>

namespace srhd::script {

class ScriptError : public std::runtime_error {
public:
  explicit ScriptError(std::string message, std::size_t position = 0)
      : std::runtime_error(std::move(message)), position_(position) {}

  std::size_t position() const noexcept { return position_; }

private:
  std::size_t position_ = 0;
};

} // namespace srhd::script
