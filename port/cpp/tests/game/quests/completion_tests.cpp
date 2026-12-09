#include "srhd/game/quests/completion.hpp"

#include "srhd/core/crc32.hpp"

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace srhd::game::quests;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void put_u32(std::vector<std::uint8_t>& bytes, std::size_t offset,
             std::uint32_t value) {
  for (std::size_t index = 0; index < 4; ++index) {
    bytes[offset + index] = static_cast<std::uint8_t>(value >> (8 * index));
  }
}

std::uint32_t load_u32(const std::vector<std::uint8_t>& bytes,
                       std::size_t offset) {
  std::uint32_t value = 0;
  for (std::size_t index = 0; index < 4; ++index) {
    value |= static_cast<std::uint32_t>(bytes[offset + index]) << (8 * index);
  }
  return value;
}

void test_round_trip_and_crc() {
  const std::vector<std::int32_t> data = {7, 3, 11, 5};
  const std::vector<std::uint8_t> bytes = save_completion_data(data);
  check(bytes.size() == 8 + data.size() * 4, "serialized size");
  check(load_u32(bytes, 4) == data.size(), "stored count");
  check(load_u32(bytes, 0) ==
            srhd::core::crc32_compute(bytes.data() + 4, bytes.size() - 4),
        "stored CRC32 over [4,size)");
  const auto loaded = load_completion_data(bytes);
  check(loaded.has_value() && *loaded == data, "completion round trip");
  check(load_completion_data(std::vector<std::uint8_t>{}).has_value() == false,
        "empty file rejected");
}

void test_corruption() {
  const std::vector<std::uint8_t> bytes =
      save_completion_data({1, 2, 3, 4});
  std::vector<std::uint8_t> bad_payload = bytes;
  bad_payload[9] ^= 0x01;
  check(!load_completion_data(bad_payload).has_value(),
        "payload corruption returns nullopt");
  std::vector<std::uint8_t> bad_crc = bytes;
  bad_crc[0] ^= 0x01;
  check(!load_completion_data(bad_crc).has_value(),
        "CRC corruption returns nullopt");
  std::vector<std::uint8_t> bad_count = bytes;
  put_u32(bad_count, 4, 0x7FFFFFFFu);
  put_u32(bad_count, 0,
          srhd::core::crc32_compute(bad_count.data() + 4, bad_count.size() - 4));
  check(!load_completion_data(bad_count).has_value(),
        "oversized count returns nullopt");
  check(!load_completion_data(nullptr, 4).has_value(),
        "truncated header returns nullopt");
}

void test_record_completion() {
  std::vector<std::int32_t> data;
  record_completion(data, 5, 100, 2);
  check(data.size() == 12 && data[10] == 100 && data[11] == 2,
        "new quest appends value/status pair");

  record_completion(data, 5, 999, 1);
  check(data[10] == 100 && data[11] == 2, "lower status ignored");

  record_completion(data, 5, 40, 2);
  check(data[10] == 40 && data[11] == 2, "equal status takes minimum");

  record_completion(data, 5, 60, 2);
  check(data[10] == 40, "equal status keeps smaller value");

  record_completion(data, 5, 70, 3);
  check(data[10] == 70 && data[11] == 3, "higher status overwrites value");

  record_completion(data, 5, 0, 1);
  check(data[10] == 70 && data[11] == 3, "lower status still ignored");

  record_completion(data, 5, 55, 3);
  check(data[10] == 55, "equal status at higher rank takes minimum");

  record_completion(data, -1, 1, 9);
  record_completion(data, kMaxQuestId, 1, 9);
  check(data.size() == 12, "out-of-range quest ids ignored");

  std::vector<std::int32_t> zero_value;
  record_completion(zero_value, 1, 0, 1);
  record_completion(zero_value, 1, 50, 1);
  check(zero_value.size() == 4 && zero_value[2] == 50 && zero_value[3] == 1,
        "stored zero value is replaced on equal status");
}

} // namespace

int main() {
  test_round_trip_and_crc();
  test_corruption();
  test_record_completion();
  return failures == 0 ? 0 : 1;
}
