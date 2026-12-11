#pragma once

#include <string>

namespace srhd::game::arcade {

// True when the environment value is "1" or the marker file
// <data_root>/srhd-arcade-compose.txt contains a line "1".
bool compose_optin_enabled(const std::string& data_root,
                           const char* environment_value);

} // namespace srhd::game::arcade
