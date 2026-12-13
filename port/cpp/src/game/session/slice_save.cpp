#include "srhd/game/session/slice_save.hpp"

#include "srhd/core/crc32.hpp"
#include "srhd/game/save_manager/save_manager.hpp"
#include "srhd/resources/byte_buffer.hpp"

#include <cstdio>
#include <cstring>
#include <utility>

namespace srhd::game::session {
namespace {

using srhd::resources::ByteBuffer;

constexpr std::uint32_t kHeaderMagic = kSliceSaveMagic;
constexpr std::size_t kHeaderSize = 4 + 4 + 4;

void write_u16_string(ByteBuffer& out, const std::u16string& value) {
  out.add_u32(static_cast<std::uint32_t>(value.size()));
  for (const char16_t unit : value) {
    out.add_u16(static_cast<std::uint16_t>(unit));
  }
}

std::u16string read_u16_string(ByteBuffer& in) {
  const auto count = in.get_u32();
  std::u16string value;
  value.reserve(count);
  for (std::uint32_t index = 0; index < count; ++index) {
    value.push_back(static_cast<char16_t>(in.get_u16()));
  }
  return value;
}

std::vector<std::uint8_t> payload_of(const SliceSaveDocument& document) {
  ByteBuffer out;
  out.add_u32(static_cast<std::uint32_t>(document.runtime_bytes.size()));
  if (!document.runtime_bytes.empty()) {
    out.add_bytes(document.runtime_bytes.data(), document.runtime_bytes.size());
  }
  write_u16_string(out, document.player_name);
  out.add_u32(document.seed);
  out.add_byte(static_cast<std::uint8_t>(document.front_end.screen));
  out.add_i32(document.front_end.selected_star);
  out.add_i32(document.front_end.jump_target_star);
  out.add_i32(document.front_end.jump_days_remaining);
  return out.bytes();
}

} // namespace

std::vector<std::uint8_t> save_slice(const GameSession& session,
                                     const SliceFrontEnd& front_end) {
  if (!session.can_save()) {
    throw SliceSaveError("the game cannot be saved during a battle or a turn");
  }
  SliceSaveDocument document;
  document.runtime_bytes = session.runtime().save();
  document.player_name = session.player_name();
  document.seed = session.seed();
  document.front_end = front_end;
  return save_slice_document(document);
}

std::vector<std::uint8_t> save_slice(const GameSession& session) {
  SliceFrontEnd front_end;
  front_end.screen = session.screen();
  front_end.selected_star = session.selected_star();
  front_end.jump_target_star = session.jump_target_star();
  front_end.jump_days_remaining = session.jump_days_remaining();
  return save_slice(session, front_end);
}

std::vector<std::uint8_t> save_slice_document(
    const SliceSaveDocument& document) {
  const std::vector<std::uint8_t> payload = payload_of(document);
  ByteBuffer out;
  out.add_u32(kHeaderMagic);
  out.add_u32(kSliceSaveVersion);
  out.add_u32(srhd::core::crc32_compute(payload.data(), payload.size()));
  out.add_bytes(payload.data(), payload.size());
  return out.bytes();
}

SliceSaveDocument parse_slice(const std::vector<std::uint8_t>& bytes) {
  if (bytes.size() < kHeaderSize) {
    throw SliceSaveError("slice save: the file is too short");
  }
  ByteBuffer in(bytes.data(), bytes.size());
  if (in.get_u32() != kHeaderMagic) {
    throw SliceSaveError("slice save: this is not a slice save");
  }
  if (in.get_u32() != kSliceSaveVersion) {
    throw SliceSaveError("slice save: unknown version");
  }
  const std::uint32_t crc = in.get_u32();
  const std::size_t payload_size = in.size() - in.position();
  std::vector<std::uint8_t> payload(payload_size);
  if (payload_size != 0) {
    in.read_bytes(payload.data(), payload.size());
  }
  if (srhd::core::crc32_compute(payload.data(), payload.size()) != crc) {
    throw SliceSaveError("slice save: the checksum does not match");
  }

  ByteBuffer body(payload.data(), payload.size());
  SliceSaveDocument document;
  const auto runtime_size = body.get_u32();
  if (runtime_size > body.size() - body.position()) {
    throw SliceSaveError("slice save: the runtime block is truncated");
  }
  document.runtime_bytes.resize(runtime_size);
  if (runtime_size != 0) {
    body.read_bytes(document.runtime_bytes.data(), runtime_size);
  }
  document.player_name = read_u16_string(body);
  document.seed = body.get_u32();
  document.front_end.screen = static_cast<Screen>(body.get_byte());
  document.front_end.selected_star = body.get_i32();
  document.front_end.jump_target_star = body.get_i32();
  document.front_end.jump_days_remaining = body.get_i32();
  return document;
}

void load_slice(GameSession& session, const std::vector<std::uint8_t>& bytes) {
  // Parse into a temporary first and commit only when everything parsed, the
  // way GalaxyRuntime::load() does.
  const SliceSaveDocument document = parse_slice(bytes);
  runtime::GalaxyRuntime pending;
  pending.load(document.runtime_bytes);
  session.restore(std::move(pending), document.front_end.screen,
                  document.front_end.selected_star,
                  document.front_end.jump_target_star,
                  document.front_end.jump_days_remaining,
                  document.player_name, document.seed);
}

std::u16string slice_save_file_name() {
  // The slot rides on the naming of the existing save manager.
  return save_manager::save_file_name(save_manager::manual_save_slot(
      u"SliceSave.sav"));
}

std::u16string slice_save_path(const std::u16string& directory) {
  std::u16string path = directory;
  if (!path.empty() && path.back() != u'/' && path.back() != u'\\') {
    path.push_back(u'/');
  }
  path += slice_save_file_name();
  return path;
}

namespace {

std::string narrow(const std::u16string& path) {
  std::string result;
  for (const char16_t unit : path) {
    result.push_back(static_cast<char>(unit & 0x7F));
  }
  return result;
}

} // namespace

bool write_slice_file(const std::u16string& path,
                      const std::vector<std::uint8_t>& bytes) {
  const std::string target = narrow(path);
  const std::string temporary = target + ".tmp";
  std::FILE* file = std::fopen(temporary.c_str(), "wb");
  if (file == nullptr) {
    return false;
  }
  const std::size_t written =
      bytes.empty() ? 0 : std::fwrite(bytes.data(), 1, bytes.size(), file);
  const bool flushed = std::fflush(file) == 0;
  const bool closed = std::fclose(file) == 0;
  if (written != bytes.size() || !flushed || !closed) {
    // A failed write leaves the old slot untouched: only the temporary file is
    // removed.
    std::remove(temporary.c_str());
    return false;
  }
  if (std::rename(temporary.c_str(), target.c_str()) != 0) {
    std::remove(temporary.c_str());
    return false;
  }
  return true;
}

bool read_slice_file(const std::u16string& path,
                     std::vector<std::uint8_t>& bytes) {
  std::FILE* file = std::fopen(narrow(path).c_str(), "rb");
  if (file == nullptr) {
    return false;
  }
  bytes.clear();
  std::uint8_t chunk[4096];
  for (;;) {
    const std::size_t read = std::fread(chunk, 1, sizeof(chunk), file);
    if (read == 0) {
      break;
    }
    bytes.insert(bytes.end(), chunk, chunk + read);
  }
  std::fclose(file);
  return true;
}

} // namespace srhd::game::session
