#include "srhd/game/arcade/gai.hpp"

#include <cstdio>
#include <vector>

namespace {
int failures = 0;
void check(bool condition, const char* what) {
  if (!condition) { ++failures; std::fprintf(stderr, "FAIL: %s\n", what); }
}
using namespace srhd::game::arcade;

void put_u32(std::vector<std::uint8_t>& b, std::uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF));
}

void run() {
  std::vector<std::uint8_t> bytes;
  put_u32(bytes, 0x00696167u);  // 'gai\0'
  put_u32(bytes, 1);            // version
  put_u32(bytes, 0); put_u32(bytes, 0); put_u32(bytes, 64); put_u32(bytes, 32);
  put_u32(bytes, 2);            // frame count
  put_u32(bytes, 0);            // flags
  const std::uint32_t seq_offset = 0x30u + 2u * 8u;
  put_u32(bytes, seq_offset);   // sequence table offset
  put_u32(bytes, 20);           // sequence table size
  put_u32(bytes, 0); put_u32(bytes, 0);  // reserved
  put_u32(bytes, 100); put_u32(bytes, 20);  // frame 0
  put_u32(bytes, 120); put_u32(bytes, 20);  // frame 1
  put_u32(bytes, 1);            // sequence count
  put_u32(bytes, 12);           // reserved
  put_u32(bytes, 12);           // block relative (after count + directory)
  put_u32(bytes, 2);            // frame total
  put_u32(bytes, 0); put_u32(bytes, 30);
  put_u32(bytes, 1); put_u32(bytes, 40);

  GaiFile file;
  check(parse_gai(bytes, file), "the gai parses");
  check(file.version == 1 && file.right == 64 && file.bottom == 32,
        "header fields");
  check(file.frames.size() == 2 && file.frames[0].data_offset == 100,
        "frame catalog");
  check(file.sequences.size() == 1 && file.sequences[0].frames.size() == 2,
        "sequence table");
  check(file.sequences[0].frames[1].source_frame == 1 &&
            file.sequences[0].frames[1].delay_ms == 40,
        "sequence frame");

  std::vector<std::uint8_t> bad{1, 2, 3};
  GaiFile other;
  check(!parse_gai(bad, other), "short input is rejected");
}
} // namespace

int main() { run(); if (failures == 0) std::printf("gai_tests: all checks passed\n"); return failures == 0 ? 0 : 1; }
