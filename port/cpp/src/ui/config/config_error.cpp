#include "srhd/ui/config/config_error.hpp"

namespace srhd::ui::config {

UiConfigError::UiConfigError(const std::string& message)
    : std::runtime_error(message) {}

BreakUiMessage::BreakUiMessage() : std::runtime_error("No error") {}

void break_ui_message() { throw BreakUiMessage(); }

} // namespace srhd::ui::config
