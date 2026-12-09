#include "srhd/game/robot/completion.hpp"

#include "srhd/core/crc32.hpp"

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace srhd::game::robot;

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
    value |= static_cast<std::uint32_t>(bytes[offset + index])
             << (8 * index);
  }
  return value;
}

RobotMapSpec make_spec(std::int32_t id, std::int32_t group,
                       std::int32_t access) {
  RobotMapSpec spec;
  spec.id = id;
  spec.group = group;
  spec.access = access;
  return spec;
}

void test_round_trip() {
  const CompletionDb db = {{7, 3}, {11, 5}, {0, 0}};
  const auto bytes = save_completion_db(db);
  check(bytes.size() == 8 + db.size() * 8, "serialized size");
  check(load_u32(bytes, 4) == 6, "raw int32 count is score/level pairs");
  check(load_u32(bytes, 0) ==
            srhd::core::crc32_compute(bytes.data() + 4, bytes.size() - 4),
        "CRC32 over [4,size)");
  CompletionDb loaded;
  check(load_completion_db(bytes, loaded), "round trip load succeeds");
  check(loaded.size() == db.size() && loaded[0].score == 7 &&
            loaded[0].level == 3 && loaded[2].level == 0,
        "round trip preserves records");
}

void test_corruption() {
  const auto bytes = save_completion_db({{1, 2}, {3, 4}});
  CompletionDb db = {{42, 9}};
  check(!load_completion_db(std::vector<std::uint8_t>{}, db),
        "empty file rejected");
  check(db.size() == 1 && db[0].score == 42, "failed load leaves db intact");
  auto bad_payload = bytes;
  bad_payload[9] ^= 1u;
  check(!load_completion_db(bad_payload, db), "payload corruption rejected");
  auto bad_crc = bytes;
  bad_crc[0] ^= 1u;
  check(!load_completion_db(bad_crc, db), "CRC corruption rejected");
  auto bad_count = bytes;
  put_u32(bad_count, 4, 0x7FFFFFFFu);
  put_u32(bad_count, 0,
          srhd::core::crc32_compute(bad_count.data() + 4,
                                    bad_count.size() - 4));
  check(!load_completion_db(bad_count, db), "oversized count rejected");
  auto odd_count = bytes;
  put_u32(odd_count, 4, 3);
  put_u32(odd_count, 0,
          srhd::core::crc32_compute(odd_count.data() + 4,
                                    odd_count.size() - 4));
  check(!load_completion_db(odd_count, db), "odd count rejected");
  check(!load_completion_db(bytes.data(), 4, db), "truncated header rejected");
}

void test_record_rules() {
  CompletionDb db;
  record_completion(db, 5, 100, 2);
  check(db.size() == 6 && db[5].score == 100 && db[5].level == 2,
        "new map grows database with zero-filled gap");
  const auto bytes = save_completion_db(db);
  CompletionDb loaded;
  check(load_completion_db(bytes, loaded) && loaded.size() == db.size() &&
            loaded[5].score == 100 && loaded[5].level == 2 &&
            loaded[0].score == 0 && loaded[0].level == 0,
        "grown database round trip");

  record_completion(db, 5, 999, 1);
  check(db[5].score == 100 && db[5].level == 2, "lower level ignored");
  record_completion(db, 5, 40, 2);
  check(db[5].score == 40, "equal level keeps minimum score");
  record_completion(db, 5, 60, 2);
  check(db[5].score == 40, "larger equal-level score ignored");
  record_completion(db, 5, 70, 3);
  check(db[5].score == 70 && db[5].level == 3,
        "higher level replaces score");
  record_completion(db, -1, 1, 9);
  check(db.size() == 6, "negative map id ignored");

  CompletionDb zero;
  record_completion(zero, 1, 0, 1);
  record_completion(zero, 1, 50, 1);
  check(zero[1].score == 50, "zero score replaced on equal level");
}

void test_unlock_boundary() {
  const std::vector<RobotMapSpec> defs = {
      make_spec(0, 0, 1), make_spec(1, 0, 1), make_spec(2, 0, 1),
      make_spec(3, 0, 2)};
  CompletionDb db;
  check(get_unlocked_access(defs, db, 0) == 1,
        "nothing completed keeps first positive access");
  record_completion(db, 0, 10, 1);
  check(get_unlocked_access(defs, db, 0) == 1,
        "Count-2 completed maps do not unlock next access");
  record_completion(db, 1, 10, 1);
  check(get_unlocked_access(defs, db, 0) == 2,
        "Count-1 completed maps unlock next access");
  record_completion(db, 2, 10, 1);
  check(get_unlocked_access(defs, db, 0) == 2,
        "last access group is returned after full completion");

  const std::vector<RobotMapSpec> free_defs = {
      make_spec(0, 0, 0), make_spec(1, 0, 0)};
  check(get_unlocked_access(free_defs, db, 0) == 1,
        "zero access falls back to 1");
}

void test_counts() {
  const std::vector<RobotMapSpec> defs = {
      make_spec(0, 0, 0), make_spec(1, 1, 0), make_spec(2, 2, 0),
      make_spec(3, -1, 0), make_spec(4, 3, 0)};
  CompletionDb db(5);
  record_completion(db, 0, 10, 1);
  record_completion(db, 2, 10, 1);
  record_completion(db, 4, 10, 1);
  const auto counts = get_completion_counts(defs, db);
  check(counts.eligible == 3 && counts.completed == 2,
        "counts limited to groups 0..2");
}

} // namespace

int main() {
  test_round_trip();
  test_corruption();
  test_record_rules();
  test_unlock_boundary();
  test_counts();
  return failures == 0 ? 0 : 1;
}
