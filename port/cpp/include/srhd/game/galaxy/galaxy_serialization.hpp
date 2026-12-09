#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "srhd/core/byte_reader.hpp"
#include "srhd/game/galaxy/galaxy_state.hpp"
#include "srhd/resources/byte_buffer.hpp"

namespace srhd::game::galaxy {

class GalaxyFormatError : public std::runtime_error {
public:
  explicit GalaxyFormatError(const std::string& message);
};

void check_galaxy_version(std::uint32_t version);

srhd::resources::ByteBuffer write_galaxy(
    const GalaxyState& state,
    std::uint32_t version = kCurrentSaveVersion);
void write_galaxy(const GalaxyState& state,
                  srhd::resources::ByteBuffer& out,
                  std::uint32_t version = kCurrentSaveVersion);

GalaxyState read_galaxy(const std::uint8_t* data, std::size_t size,
                        std::uint32_t version);
GalaxyState read_galaxy(const srhd::resources::ByteBuffer& buffer,
                        std::uint32_t version);

int next_galaxy_roll(GalaxyState& state, int bound_a, int bound_b);

} // namespace srhd::game::galaxy
