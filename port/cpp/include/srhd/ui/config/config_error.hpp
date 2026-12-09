#pragma once

#include <stdexcept>
#include <string>

namespace srhd::ui::config {

class UiConfigError : public std::runtime_error {
public:
  explicit UiConfigError(const std::string& message);
};

class BreakUiMessage : public std::runtime_error {
public:
  BreakUiMessage();
};

[[noreturn]] void break_ui_message();

} // namespace srhd::ui::config
