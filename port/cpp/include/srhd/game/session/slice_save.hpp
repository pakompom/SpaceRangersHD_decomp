#pragma once

#include "srhd/game/session/game_session.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace srhd::game::session {

// The save format of the slice.  It is not the original .sav: it has its own
// magic, its own version and its own CRC, and a file of any other format is
// refused with an explicit error.  No compatibility with the saves of the
// original game is claimed.
inline constexpr std::uint32_t kSliceSaveMagic = 0x53524853;  // "SRHS"
inline constexpr std::uint32_t kSliceSaveVersion = 1;

class SliceSaveError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// The front-end position that travels with a save: the screen, the selected
// star and the jump target.
struct SliceFrontEnd {
  Screen screen = Screen::kStarMap;
  int selected_star = 0;
  int jump_target_star = -1;
  int jump_days_remaining = 0;
};

// The whole save: the runtime document, the interface state, the front-end
// position and the metadata of the new game.
struct SliceSaveDocument {
  std::vector<std::uint8_t> runtime_bytes;
  std::u16string player_name;
  std::uint32_t seed = 0;
  SliceFrontEnd front_end;
};

// Serializes the state of a session.  Refuses while a battle or a turn
// transition runs, the way the product decision asks.
std::vector<std::uint8_t> save_slice(const GameSession& session);
std::vector<std::uint8_t> save_slice(const GameSession& session,
                                     const SliceFrontEnd& front_end);
// Serializes an already built document.
std::vector<std::uint8_t> save_slice_document(
    const SliceSaveDocument& document);

// Parses a save into a document without touching a session.  Throws
// SliceSaveError when the magic, the version or the CRC does not match.
SliceSaveDocument parse_slice(const std::vector<std::uint8_t>& bytes);

// Applies a document to a session.  The session is only touched when the whole
// document parsed: the runtime is loaded into a temporary first, the way
// GalaxyRuntime::load() commits.
void load_slice(GameSession& session, const std::vector<std::uint8_t>& bytes);

// The single slot of the slice, through the existing save_manager naming.
std::u16string slice_save_file_name();
std::u16string slice_save_path(const std::u16string& directory);

// Writes a save atomically: the bytes go to a temporary file next to the slot
// and are renamed over it, so a failed write leaves the old slot valid.
bool write_slice_file(const std::u16string& path,
                      const std::vector<std::uint8_t>& bytes);
// Reads a save file; returns false when it cannot be read.
bool read_slice_file(const std::u16string& path,
                     std::vector<std::uint8_t>& bytes);

} // namespace srhd::game::session
