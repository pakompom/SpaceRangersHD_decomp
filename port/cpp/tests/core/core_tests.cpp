#include "srhd/core/byte_reader.hpp"
#include "srhd/core/crc32.hpp"
#include "srhd/core/rng.hpp"
#include "srhd/core/text.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void expect_throw(const std::function<void()>& action,
                  const std::string& description) {
  try {
    action();
  } catch (const std::runtime_error&) {
    return;
  } catch (const std::exception& error) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (unexpected %s)\n", description.c_str(),
                 error.what());
    return;
  }
  ++failures;
  std::fprintf(stderr, "FAIL: %s (no exception)\n", description.c_str());
}

std::vector<std::uint8_t> utf16le(const std::vector<std::uint16_t>& units) {
  std::vector<std::uint8_t> bytes;
  for (const std::uint16_t unit : units) {
    bytes.push_back(static_cast<std::uint8_t>(unit));
    bytes.push_back(static_cast<std::uint8_t>(unit >> 8));
  }
  return bytes;
}

void test_byte_reader() {
  const std::array<std::uint8_t, 2> two{0x34, 0x12};
  check(srhd::core::decode_u16_le(two.data()) == 0x1234, "decode_u16_le");

  const std::array<std::uint8_t, 4> four{0x78, 0x56, 0x34, 0x12};
  check(srhd::core::decode_u32_le(four.data()) == 0x12345678u,
        "decode_u32_le");

  const std::array<std::uint8_t, 4> minus_one{0xFF, 0xFF, 0xFF, 0xFF};
  check(srhd::core::decode_i32_le(minus_one.data()) == -1, "decode_i32_le -1");
  const std::array<std::uint8_t, 4> lowest{0x00, 0x00, 0x00, 0x80};
  check(srhd::core::decode_i32_le(lowest.data()) ==
            std::numeric_limits<std::int32_t>::min(),
        "decode_i32_le INT32_MIN");

  const std::array<std::uint8_t, 4> one{0x00, 0x00, 0x80, 0x3F};
  check(srhd::core::decode_f32_le(one.data()) == 1.0f, "decode_f32_le 1.0");

  std::vector<std::uint8_t> mixed = {0x34, 0x12, 0x78, 0x56, 0x34, 0x12,
                                     0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00,
                                     0x80, 0x3F};
  srhd::core::ByteReader reader(mixed.data(), mixed.size());
  check(reader.read_u16() == 0x1234, "reader u16");
  check(reader.offset() == 2 && reader.remaining() == 12, "reader cursor 2");
  check(reader.read_u32() == 0x12345678u, "reader u32");
  check(reader.read_i32() == -1, "reader i32");
  check(reader.read_f32() == 1.0f, "reader f32");
  check(reader.offset() == mixed.size() && reader.remaining() == 0,
        "reader exhausted");
  expect_throw([&] { reader.read_u16(); }, "reader rejects read past end");
  expect_throw([&] { reader.skip(1); }, "reader rejects skip past end");

  srhd::core::ByteReader empty(nullptr, 0);
  check(empty.remaining() == 0, "empty reader");
  expect_throw([&] { empty.read_u32(); }, "empty reader rejects read");
  expect_throw([&] { srhd::core::ByteReader invalid(nullptr, 4); },
               "reader rejects null buffer");
}

void test_crc32() {
  check(srhd::core::crc32_init() == 0xFFFFFFFFu, "InitCrc32");
  check(srhd::core::crc32_finish(srhd::core::crc32_init()) == 0u,
        "FinishCrc32(InitCrc32)");

  const std::string check_value = "123456789";
  const auto bytes = reinterpret_cast<const std::uint8_t*>(check_value.data());
  check(srhd::core::crc32_compute(bytes, check_value.size()) == 0xCBF43926u,
        "ComputeCrc32(\"123456789\")");
  check(srhd::core::crc32_compute(nullptr, 0) == 0u, "ComputeCrc32(empty)");

  const std::string header = "RSG";
  check(srhd::core::crc32_compute(
            reinterpret_cast<const std::uint8_t*>(header.data()),
            header.size()) == 0xE957F968u,
        "ComputeCrc32(\"RSG\")");

  const std::array<std::uint8_t, 4> integers{1, 2, 3, 4};
  check(srhd::core::crc32_compute(integers.data(), integers.size()) ==
            0xB63CFBCDu,
        "ComputeCrc32(01 02 03 04)");

  const auto name = utf16le({0x041F, 0x0440, 0x0438, 0x0432, 0x0435, 0x0442});
  check(srhd::core::crc32_compute(name.data(), name.size()) == 0x6D5DB4A0u,
        "ComputeCrc32(UTF-16LE name)");

  const std::string first = "1234";
  const std::string second = "56789";
  const auto state = srhd::core::crc32_update(
      srhd::core::crc32_init(),
      reinterpret_cast<const std::uint8_t*>(first.data()), first.size());
  check(state == 0x641C1F5Cu, "UpdateCrc32(\"1234\")");
  const auto continued = srhd::core::crc32_update(
      state, reinterpret_cast<const std::uint8_t*>(second.data()),
      second.size());
  check(continued == 0x340BC6D9u, "UpdateCrc32(continued)");
  check(srhd::core::crc32_finish(continued) == 0xCBF43926u,
        "FinishCrc32(continued)");
}

void test_rng() {
  check(srhd::core::step_random_seed(0) == 567u, "StepRandomSeed(0)");
  check(srhd::core::step_random_seed(1) == 8548u, "StepRandomSeed(1)");
  check(srhd::core::step_random_seed(2) == 16529u, "StepRandomSeed(2)");
  check(srhd::core::step_random_seed(7981) == 63696928u,
        "StepRandomSeed(7981)");
  check(srhd::core::step_random_seed(1000000000u) == 950764599u,
        "StepRandomSeed(1000000000)");
  check(srhd::core::step_random_seed(0xFFFFFFFFu) == 4294959882u,
        "StepRandomSeed(0xFFFFFFFF) wraps");
  check(srhd::core::step_random_seed(srhd::core::step_random_seed(1)) ==
            68222155u,
        "StepRandomSeed twice");

  check(srhd::core::seeded_random_int_range(5, 9, 1) == 6,
        "SeededRandomIntRange(5,9,1)");
  check(srhd::core::seeded_random_int_range(9, 5, 1) == 6,
        "SeededRandomIntRange accepts reversed endpoints");
  check(srhd::core::seeded_random_int_range(7, 7, 1) == 7,
        "SeededRandomIntRange equal endpoints");
  check(srhd::core::seeded_random_int_range(-250, 250, 1) == -249,
        "SeededRandomIntRange negative bound");
  check(srhd::core::seeded_random_int_range(0, 360, 1000000000u) == 37,
        "SeededRandomIntRange galaxy roll");
  check(srhd::core::seeded_random_int_range(0, 5, 0) == 0,
        "SeededRandomIntRange zero seed");
  check(srhd::core::seeded_random_int_range(0, 5, 5) == 5,
        "SeededRandomIntRange upper bound");
  check(srhd::core::seeded_random_int_range(0, 5, 6) == 0,
        "SeededRandomIntRange wraps at range");
  check(srhd::core::seeded_random_int_range(1, 1000, 7988) == 989,
        "SeededRandomIntRange unit-float range");
  check(srhd::core::seeded_random_int_range(3, 6, 1000000000u) == 3,
        "SeededRandomIntRange planet count");

  std::uint32_t seed = 1;
  check(srhd::core::random_int_range(5, 9, seed) == 8,
        "RandomIntRange(5,9)");
  check(seed == 8548u, "RandomIntRange advances seed");
  seed = 1;
  check(srhd::core::random_int_range(9, 5, seed) == 8,
        "RandomIntRange reversed endpoints");
  seed = 1;
  check(srhd::core::random_int_range(-250, 250, seed) == -219,
        "RandomIntRange negative endpoints");
  seed = 1000000000u;
  check(srhd::core::random_int_range(0, 360, seed) == 343,
        "RandomIntRange galaxy seed");
  check(seed == 950764599u, "RandomIntRange galaxy seed advanced");
}

void test_text() {
  const auto greeting = utf16le({0x041F, 0x0440, 0x0438, 0x0432, 0x0435, 0x0442});
  check(srhd::core::utf16le_to_utf8(greeting.data(), greeting.size()) ==
            "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82",
        "utf16le_to_utf8 Cyrillic");

  const auto terminated = utf16le({0x0041, 0x0042, 0x0000, 0x0043});
  check(srhd::core::utf16le_to_utf8(terminated.data(), terminated.size()) ==
            "AB",
        "utf16le_to_utf8 stops at NUL");

  const auto emoji = utf16le({0xD83D, 0xDE00});
  check(srhd::core::utf16le_to_utf8(emoji.data(), emoji.size()) ==
            "\xF0\x9F\x98\x80",
        "utf16le_to_utf8 surrogate pair");

  const auto lone = utf16le({0xD83D, 0x0041});
  check(srhd::core::utf16le_to_utf8(lone.data(), lone.size()) ==
            "\xEF\xBF\xBD"
            "A",
        "utf16le_to_utf8 unpaired surrogate");

  const std::array<std::uint8_t, 5> odd{0x41, 0x00, 0x42, 0x00, 0x43};
  check(srhd::core::utf16le_to_utf8(odd.data(), odd.size()) == "AB",
        "utf16le_to_utf8 ignores trailing odd byte");
  check(srhd::core::utf16le_to_utf8(nullptr, 0).empty(), "empty UTF-16");
  expect_throw([] { srhd::core::utf16le_to_utf8(nullptr, 2); },
               "UTF-16 rejects null buffer");

  check(srhd::core::count_delimited_parts("", ",") == 0, "count empty");
  check(srhd::core::count_delimited_parts("abc", ",") == 1, "count no delimiter");
  check(srhd::core::count_delimited_parts("a,b,,c", ",") == 4,
        "count includes empty part");
  check(srhd::core::count_delimited_parts("a,b;c", ",;") == 3,
        "count delimiter set");

  const std::string config = "a,b,,c";
  check(srhd::core::extract_delimited_part(config, 0, ",") == "a",
        "part 0");
  check(srhd::core::extract_delimited_part(config, 1, ",") == "b",
        "part 1");
  check(srhd::core::extract_delimited_part(config, 2, ",").empty(),
        "empty part 2");
  check(srhd::core::extract_delimited_part(config, 3, ",") == "c",
        "part 3");
  check(srhd::core::extract_delimited_part(config, -1, ",") == "a",
        "nonpositive part index");
  expect_throw([&] { srhd::core::extract_delimited_part(config, 4, ","); },
               "missing delimited part throws");

  std::string path = "string,0,1";
  check(srhd::core::extract_next_delimited_part(path, ',') == "string",
        "extract next first");
  check(path == "0,1", "extract next remainder");
  check(srhd::core::extract_next_delimited_part(path, ',') == "0",
        "extract next second");
  check(srhd::core::extract_next_delimited_part(path, ',') == "1",
        "extract next last");
  check(path.empty(), "extract next clears remainder");
  path = "value";
  check(srhd::core::extract_next_delimited_part(path, ',') == "value",
        "extract next without delimiter");
  check(path.empty(), "extract next without delimiter clears text");
}

} // namespace

int main() {
  test_byte_reader();
  test_crc32();
  test_rng();
  test_text();
  if (failures != 0) {
    std::fprintf(stderr, "%d core test(s) failed\n", failures);
    return 1;
  }
  return 0;
}
