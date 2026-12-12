#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>

#include "srhd/assets/gi_decoder.hpp"
#include "srhd/game/config/micro_module.hpp"
#include "srhd/game/config/equipment_config.hpp"
#include "srhd/game/config/hull_fragility.hpp"
#include "srhd/game/config/weapon_info.hpp"
#include "srhd/game/arcade/camera.hpp"
#include "srhd/game/arcade/gai.hpp"
#include "srhd/game/arcade/gai_anim.hpp"
#include "srhd/game/arcade/gai_compose.hpp"
#include "srhd/game/arcade/gai_base_cache.hpp"
#include "srhd/game/arcade/gai_cache.hpp"
#include "srhd/game/arcade/journey.hpp"
#include "srhd/game/arcade/reward.hpp"
#include "srhd/game/arcade/reward_delivery.hpp"
#include "srhd/game/arcade/session.hpp"
#include "srhd/game/arcade/map.hpp"
#include "srhd/game/arcade/map_cache.hpp"
#include "srhd/game/arcade/map_raster.hpp"
#include "srhd/game/arcade/ship_assets.hpp"
#include "srhd/game/arcade/hsai.hpp"
#include "srhd/game/arcade/hsai_anim.hpp"
#include "srhd/game/arcade/hsai_cache.hpp"
#include "srhd/game/arcade/ship_animation.hpp"
#include "srhd/game/arcade/compose_optin.hpp"
#include "srhd/game/arcade/nav.hpp"
#include "srhd/game/arcade/transition.hpp"
#include "srhd/game/arcade/world.hpp"
#include "srhd/game/galaxy/generation.hpp"
#include "srhd/game/runtime/galaxy_runtime.hpp"
#include "srhd/game/script/scr.hpp"
#include "srhd/game/script_fun/bridge.hpp"
#include "srhd/game/script_fun/script_fun.hpp"
#include "srhd/game/script_host/script_host.hpp"
#include "srhd/package_reader.hpp"
#include "srhd/resources/config_tree.hpp"
#include "srhd/resources/data_index.hpp"
#include "srhd/render/gxm_renderer.hpp"
#include "srhd/ui/overlay/overlay.hpp"
#include "srhd/ui/input/events.hpp"
#include "srhd/ui/input/screens.hpp"
#include "srhd/ui/layout/layout.hpp"
#include "srhd/ui/menu/menu.hpp"
#include "srhd/ui/screens/screens.hpp"
#include "srhd/ui/text/compose.hpp"
#include "srhd/ui/text/font.hpp"
#include "srhd/script/error.hpp"
#include "srhd/script/lexer.hpp"
#include "srhd/script/program.hpp"

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
namespace {
std::vector<std::uint8_t> read_loose_file(const std::string& path) {
  const SceUID fd = sceIoOpen(path.c_str(), SCE_O_RDONLY, 0);
  if (fd < 0) {
    return {};
  }
  const SceOff size = sceIoLseek(fd, 0, SCE_SEEK_END);
  sceIoLseek(fd, 0, SCE_SEEK_SET);
  std::vector<std::uint8_t> data;
  if (size > 0) {
    data.resize(static_cast<std::size_t>(size));
    int total = 0;
    while (total < static_cast<int>(size)) {
      const int read = sceIoRead(fd, data.data() + total,
                                 static_cast<unsigned int>(size - total));
      if (read <= 0) {
        break;
      }
      total += read;
    }
    data.resize(static_cast<std::size_t>(total));
  }
  sceIoClose(fd);
  return data;
}
} // namespace

#include <iterator>
#include <cstdlib>
#include <exception>
#include <deque>
#include <malloc.h>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

// Reserve a read-only gap at the end of the text segment. vita-elf-create
// appends its SCE module data there, and a build that ends within ~2 KiB of the
// next 64 KiB boundary makes it report "segment 1 overlaps". The size is not a
// page multiple, so it pushes the data segment to the next 64 KiB boundary.
[[gnu::used]] const unsigned char kSceModuleDataGap[0x2000] = {};

void log_message(const char* message) {
  std::printf("srhd_vita_slice: %s\n", message);
  if (FILE* file = std::fopen("ux0:data/srhd/srhd-slice.log", "a")) {
    std::fprintf(file, "%s\n", message);
    std::fclose(file);
  }
}

void log_printf(const char* format, ...) {
  char message[256];
  std::va_list args;
  va_start(args, format);
  std::vsnprintf(message, sizeof(message), format, args);
  va_end(args);
  log_message(message);
}

void declare_missing_variables(srhd::script::Program& program,
                               const std::string& source) {
  static std::set<std::string> logged_names;
  static const char* const kKeywords[] = {
      "and", "begin", "break", "catch", "const", "continue", "div", "else",
      "end", "exit", "false", "finally", "for", "function", "if", "in", "is",
      "mod", "nil", "not", "or", "procedure", "return", "throw", "true",
      "try", "var", "while"};
  const auto tokens = srhd::script::Lexer(source).tokenize();
  for (std::size_t index = 0; index + 1 < tokens.size(); ++index) {
    if (tokens[index].kind != srhd::script::TokenKind::Identifier) {
      continue;
    }
    if (tokens[index + 1].kind == srhd::script::TokenKind::LParen) {
      continue;
    }
    const auto& name = tokens[index].text;
    bool keyword = false;
    for (const char* const candidate : kKeywords) {
      keyword = keyword || name == candidate;
    }
    if (keyword || program.has_variable(name)) {
      continue;
    }
    program.variables()[name] = srhd::script::Value();
    if (logged_names.insert(name).second) {
      log_printf("script variable declared: %s", name.c_str());
    }
  }
}

void seed_program_variables(srhd::script::Program& program,
                            const srhd::game::script::ScriptDefinition& definition) {
  for (const auto& variable : definition.local_variables) {
    srhd::script::Value value;
    switch (variable.kind) {
    case srhd::game::script::ScriptVariableKind::kDword:
      value = srhd::script::Value::from_dword(variable.dword_value);
      break;
    case srhd::game::script::ScriptVariableKind::kFloat:
      value = srhd::script::Value::from_float(variable.float_value);
      break;
    case srhd::game::script::ScriptVariableKind::kString:
      value = srhd::script::Value::from_string(
          srhd::game::script_fun::ToUtf8(variable.string_value));
      break;
    default:
      value = srhd::script::Value::from_int(variable.int_value);
      break;
    }
    program.variables()[srhd::game::script_fun::ToUtf8(variable.name)] = value;
  }
}

void sample_memory(const char* stage);

struct MissionRunStats {
  std::size_t states_total = 0;
  std::size_t states_executed = 0;
  std::size_t codes_total = 0;
  std::size_t codes_executed = 0;
  std::size_t tips = 0;
  std::size_t sounds = 0;
  std::size_t dialog = 0;
  std::size_t calls = 0;
  std::size_t ships = 0;
  std::size_t groups = 0;
  std::size_t stars = 0;
};

// Runs every executable code of one container the way the game does: init
// code, turn code, all mission states and all dialog codes.  Quest flags and
// the two talk flags are preset because the port has no binding for Dialog
// and the campaign normally writes those flags.
bool run_container_scripts(const srhd::PackageReader& scripts,
                           const std::string& name,
                           std::uint32_t turn,
                           const std::vector<srhd::game::config::MicroModuleTemplate>&
                               micro_modules,
                           const std::vector<srhd::game::config::WeaponInfoTemplate>&
                               weapon_infos,
                           MissionRunStats& stats) {
  static const char* const kQuestFlags[] = {
      "dFlyQuestBegin", "dJumpQuestBegin", "dKillQuestBegin",
      "dAsteroidQuestBegin", "dFakeAsteroidQuestBegin", "dGoodsQuestBegin",
      "dKillQuestTalkOk", "dKillQuestPartnerOk"};

  const auto definition = srhd::game::script::LoadScriptDefinition(
      scripts.read_file("DATA/Script/" + name));

  srhd::game::script_fun::ScriptFunState fun;
  fun.turn = turn;
  // The MicroModuls table a real run carries; the mission containers call no
  // Bonus* builtin, so this is state the slice ships rather than state a
  // mission reads.
  fun.micro_module_templates = micro_modules;
  fun.weapon_templates = weapon_infos;
  for (std::size_t index = 0; index < definition.groups.size(); ++index) {
    const auto ship = fun.AddShip(definition.groups[index].name,
                                  static_cast<std::int32_t>(index));
    if (index == 0) {
      fun.player_ship = ship;
    }
  }
  // The container's star list is the galaxy the mission runs in: the ids the
  // scripts get from GalaxyStar/StarShips resolve against these.
  for (const auto& star : definition.stars) {
    fun.AddStar(star.name);
  }
  // D22: places and items join the same handle space, so a script variable
  // holding a place or a script item resolves like a star or a ship does.
  // Place and item names are the names of the script variables the container
  // declares for them, which is how the game binds the two.
  std::vector<std::uint32_t> item_handles;
  for (const auto& place : definition.places) {
    fun.AddPlace(place.name, 0, place.radius);
  }
  for (const auto& item : definition.items) {
    item_handles.push_back(fun.AddItem(item.name));
  }
  stats.ships = fun.ships.size();
  stats.groups = definition.groups.size();
  stats.stars = fun.stars.size();

  const auto builtins = srhd::game::script_fun::make_script_fun_builtins(fun);

  auto prepare_source = [&](const std::string& source) {
    srhd::script::Program program(source, builtins);
    seed_program_variables(program, definition);
    for (std::size_t index = 0; index < definition.places.size(); ++index) {
      program.variables()[srhd::game::script_fun::ToUtf8(
          definition.places[index].name)] =
          srhd::script::Value::from_dword(
              static_cast<std::uint32_t>(index + 1));
    }
    for (std::size_t index = 0; index < item_handles.size(); ++index) {
      program.variables()[srhd::game::script_fun::ToUtf8(
          definition.items[index].name)] =
          srhd::script::Value::from_dword(item_handles[index]);
    }
    declare_missing_variables(program, source);
    for (const char* const flag : kQuestFlags) {
      program.variables()[flag] = srhd::script::Value::from_dword(1);
    }
    return program;
  };
  auto prepare = [&](const std::u16string& code) {
    return prepare_source(srhd::game::script_fun::ToUtf8(code));
  };

  const std::size_t calls_before = fun.calls.size();
  if (!definition.init_code.empty()) {
    srhd::script::Program init = prepare(definition.init_code);
    init.run();
    // Mid-game location: the campaign writes playerStar/playerPlanet, the
    // slice copies them onto the ships so the turn code has a branch to take.
    if (!init.has_variable("playerStar") ||
        !init.has_variable("playerPlanet") || !init.has_variable("Star2")) {
      sample_memory(name.c_str());
      return true;
    }
    const auto player_star = init.variable("playerStar");
    const auto player_planet = init.variable("playerPlanet");
    const auto star2 = init.variable("Star2");
    // Star2/playerStar name script variables; clamp them into the container's
    // own star list so a stale value cannot point past the end.
    // Star2/playerStar hold script handles; a value that is not a star handle
    // is read as a 1-based star index, the pre-D22 convention.
    const auto clamp_star = [&fun](std::int32_t value) {
      if (fun.stars.empty()) {
        return 0;
      }
      const auto handle = static_cast<std::uint32_t>(value);
      const auto* object = fun.ObjectAt(handle);
      if (object != nullptr &&
          object->kind == srhd::game::script_fun::ScriptObjectKind::kStar) {
        return static_cast<std::int32_t>(handle);
      }
      if (value >= 1 && static_cast<std::size_t>(value) <= fun.stars.size()) {
        return static_cast<std::int32_t>(fun.stars[static_cast<std::size_t>(value) - 1].handle);
      }
      return static_cast<std::int32_t>(fun.stars[0].handle);
    };
    for (auto& ship : fun.ships) {
      ship.star = clamp_star(static_cast<std::int32_t>(
          ship.id == fun.player_ship ? player_star.as_dword()
                                     : star2.as_dword()));
      ship.planet = static_cast<std::int32_t>(player_planet.as_dword());
    }
  }
  if (!definition.turn_code.empty()) {
    prepare(definition.turn_code).run();
    ++stats.codes_total;
    ++stats.codes_executed;
  }

  std::size_t tips_shown = 0;
  for (const auto tip : fun.tips) {
    tips_shown += tip != 0 ? 1u : 0u;
  }
  stats.tips = tips_shown;

  for (const auto& script_state : definition.states) {
    std::string source;
    const auto entry =
        srhd::game::script_fun::ToUtf8(script_state.entry_code);
    const auto body = srhd::game::script_fun::ToUtf8(script_state.state_code);
    if (!entry.empty()) {
      source += entry;
      source += "\n";
    }
    if (!body.empty()) {
      source += body;
    }
    ++stats.states_total;
    if (source.empty()) {
      continue;
    }
    prepare_source(source).run();
    ++stats.states_executed;
    ++stats.codes_total;
    ++stats.codes_executed;
  }

  stats.codes_total += definition.dialogs.size() +
                       definition.dialog_messages.size() +
                       definition.dialog_answers.size() * 2;
  auto run_code = [&](const std::u16string& code) {
    if (code.empty()) {
      return;
    }
    prepare(code).run();
    ++stats.codes_executed;
  };
  for (const auto& dialog : definition.dialogs) {
    run_code(dialog.code);
  }
  for (const auto& message : definition.dialog_messages) {
    run_code(message.code);
  }
  for (const auto& answer : definition.dialog_answers) {
    run_code(answer.answer_code);
    run_code(answer.action_code);
  }

  stats.sounds = fun.sounds.size();
  stats.dialog = fun.dialog_log.size();
  stats.calls = fun.calls.size() - calls_before;
  sample_memory(name.c_str());
  return true;
}


void dump_decoded_image(const srhd::slice::Image& image) {
  std::uint64_t checksum = 1469598103934665603ULL;
  for (const auto byte : image.pixels) {
    checksum ^= byte;
    checksum *= 1099511628211ULL;
  }
  char message[160];
  std::snprintf(message, sizeof(message),
                "decode: %ux%u stride %u bytes %u checksum %u_%u",
                image.width, image.height, image.stride_bytes,
                static_cast<unsigned int>(image.pixels.size()),
                static_cast<unsigned int>(checksum >> 32),
                static_cast<unsigned int>(checksum & 0xffffffffu));
  log_message(message);

  if (FILE* file = std::fopen("ux0:data/srhd/srhd-slice-image.ppm", "wb")) {
    std::fprintf(file, "P6\n%u %u\n255\n", image.width, image.height);
    for (std::uint32_t y = 0; y < image.height; ++y) {
      const auto* row = image.pixels.data() + y * image.stride_bytes;
      for (std::uint32_t x = 0; x < image.width; ++x) {
        const auto* pixel = row + x * 4;
        const unsigned char rgb[3] = {pixel[2], pixel[1], pixel[0]};
        std::fwrite(rgb, 1, sizeof(rgb), file);
      }
    }
    std::fclose(file);
  }
}

std::string u64_string(std::uint64_t value) {
  char buffer[24];
  std::size_t length = 0;
  do {
    buffer[length++] = static_cast<char>('0' + value % 10);
    value /= 10;
  } while (value != 0);
  std::string result;
  while (length != 0) {
    result.push_back(buffer[--length]);
  }
  return result;
}

std::size_t sampled_heap_peak = 0;

void sample_memory(const char* stage) {
  const struct mallinfo heap = mallinfo();
  sampled_heap_peak = std::max(sampled_heap_peak,
                               static_cast<std::size_t>(heap.uordblks));
  SceKernelFreeMemorySizeInfo memory{};
  memory.size = sizeof(memory);
  const int result = sceKernelGetFreeMemorySize(&memory);
  if (FILE* csv = std::fopen("ux0:data/srhd/srhd-slice-memory.csv", "a")) {
    std::fprintf(csv, "%s,%u,%u,%d,%d,%d,%d\n", stage,
                 static_cast<unsigned int>(heap.uordblks),
                 static_cast<unsigned int>(heap.fordblks), result,
                 memory.size_user, memory.size_cdram, memory.size_phycont);
    std::fclose(csv);
  }
}

struct PerfSample {
  std::uint32_t id;
  srhd::render::GpuTimeStatus gpu_status;
  std::uint64_t frame_us;
  std::uint64_t cpu_us;
  std::uint64_t gpu_us;
};

std::uint64_t nearest_rank(const std::vector<std::uint64_t>& sorted,
                           unsigned int percentile) {
  if (sorted.empty()) {
    return 0;
  }
  const auto rank =
      (static_cast<std::uint64_t>(sorted.size()) * percentile + 99) / 100;
  return sorted[rank - 1];
}

void write_perf_report(std::uint64_t load_us, std::uint64_t decode_us,
                       const std::deque<PerfSample>& samples,
                       std::uint64_t frame_count,
                       std::uint64_t total_us, std::size_t heap_used,
                       std::size_t peak_heap_used, std::size_t heap_free,
                       std::uint64_t min_frame_us, std::uint64_t max_frame_us,
                       const SceKernelFreeMemorySizeInfo& memory) {
  // The stdio "w" mode does not truncate on the Vita file system, so a
  // shorter run would leave the tail of the previous csv behind and break
  // the verifier.  The file is therefore rewritten through the kernel API,
  // which writes exactly the bytes of this run.
  {
    std::string content = "frame,cpu_us,frame_us,gpu_us,gpu_status\n";
    for (const auto& sample : samples) {
      const char* status = sample.gpu_status == srhd::render::GpuTimeStatus::ready
                               ? "ready"
                               : sample.gpu_status == srhd::render::GpuTimeStatus::pending
                                     ? "pending"
                                     : "lost";
      const std::string gpu = sample.gpu_status == srhd::render::GpuTimeStatus::ready
                                  ? u64_string(sample.gpu_us)
                                  : std::string();
      content += u64_string(sample.id) + "," + u64_string(sample.cpu_us) + "," +
                 u64_string(sample.frame_us) + "," + gpu + "," + status + "\n";
    }
    // The Vita file system ignores SCE_O_TRUNC, so the file is removed and
    // created again: a shorter run then leaves no tail of the old csv.
    sceIoRemove("ux0:data/srhd/srhd-slice-perf.csv");
    const SceUID fd = sceIoOpen("ux0:data/srhd/srhd-slice-perf.csv",
                                SCE_O_WRONLY | SCE_O_CREAT, 0777);
    if (fd >= 0) {
      sceIoWrite(fd, content.data(), content.size());
      sceIoClose(fd);
    }
  }
  std::vector<std::uint64_t> frames;
  std::vector<std::uint64_t> cpu_times;
  std::vector<std::uint64_t> gpu_times;
  frames.reserve(samples.size());
  cpu_times.reserve(samples.size());
  gpu_times.reserve(samples.size());
  for (const auto& sample : samples) {
    frames.push_back(sample.frame_us);
    cpu_times.push_back(sample.cpu_us);
    if (sample.gpu_status == srhd::render::GpuTimeStatus::ready) {
      gpu_times.push_back(sample.gpu_us);
    }
  }
  std::sort(frames.begin(), frames.end());
  std::sort(cpu_times.begin(), cpu_times.end());
  std::sort(gpu_times.begin(), gpu_times.end());

  if (FILE* report = std::fopen("ux0:data/srhd/srhd-slice-perf.txt", "w")) {
    std::fprintf(report, "gpu_metric submit_to_observed_completion\n");
    std::fprintf(report, "load_us %s\n", u64_string(load_us).c_str());
    std::fprintf(report, "decode_us %s\n", u64_string(decode_us).c_str());
    std::fprintf(report, "frames %s\n", u64_string(frame_count).c_str());
    std::fprintf(report, "sampled_frames %u\n",
                 static_cast<unsigned int>(samples.size()));
    std::fprintf(report, "gpu_ready_frames %u\n",
                 static_cast<unsigned int>(gpu_times.size()));
    std::fprintf(report, "frame_p50_us %s\n",
                 u64_string(nearest_rank(frames, 50)).c_str());
    std::fprintf(report, "frame_p95_us %s\n",
                 u64_string(nearest_rank(frames, 95)).c_str());
    std::fprintf(report, "cpu_p50_us %s\n",
                 u64_string(nearest_rank(cpu_times, 50)).c_str());
    std::fprintf(report, "cpu_p95_us %s\n",
                 u64_string(nearest_rank(cpu_times, 95)).c_str());
    std::fprintf(report, "gpu_p50_us %s\n",
                 u64_string(nearest_rank(gpu_times, 50)).c_str());
    std::fprintf(report, "gpu_p95_us %s\n",
                 u64_string(nearest_rank(gpu_times, 95)).c_str());
    std::fprintf(report, "total_us %s\n", u64_string(total_us).c_str());
    std::fprintf(report, "heap_used_bytes %u\n",
                 static_cast<unsigned int>(heap_used));
    std::fprintf(report, "heap_peak_bytes %u\n",
                 static_cast<unsigned int>(peak_heap_used));
    std::fprintf(report, "sampled_heap_peak_bytes %u\n",
                 static_cast<unsigned int>(peak_heap_used));
    std::fprintf(report, "frame_min_us %s\n", u64_string(min_frame_us).c_str());
    std::fprintf(report, "frame_max_us %s\n", u64_string(max_frame_us).c_str());
    std::fprintf(report, "heap_free_bytes %u\n",
                 static_cast<unsigned int>(heap_free));
    std::fprintf(report, "user_free_bytes %d\n", memory.size_user);
    std::fprintf(report, "cdram_free_bytes %d\n", memory.size_cdram);
    std::fprintf(report, "phycont_free_bytes %d\n", memory.size_phycont);
    std::fclose(report);
  }
}

} // namespace

int main() {
  try {
    const std::uint64_t start_us = sceKernelGetProcessTimeWide();
    if (FILE* csv = std::fopen("ux0:data/srhd/srhd-slice-memory.csv", "w")) {
      std::fprintf(csv, "stage,heap_used_bytes,heap_free_bytes,query_result,user_free_bytes,cdram_free_bytes,phycont_free_bytes\n");
      std::fclose(csv);
    }
    sample_memory("start");
    const char* perf_limit_env = std::getenv("SRHD_PERF_FRAMES");
    std::size_t perf_limit =
        perf_limit_env != nullptr
            ? static_cast<std::size_t>(std::strtoul(perf_limit_env, nullptr, 10))
            : 0;
    if (perf_limit == 0) {
      if (FILE* marker = std::fopen("ux0:data/srhd/srhd-perf-frames.txt", "r")) {
        unsigned long value = 0;
        if (std::fscanf(marker, "%lu", &value) == 1) {
          perf_limit = static_cast<std::size_t>(value);
        }
        std::fclose(marker);
      }
    }
    const char* root = std::getenv("SRHD_GOG_ROOT");
    const std::string data_root = root ? root : "ux0:data/srhd";
    const std::string package = data_root + "/DATA/mainmenu.pkg";
    const std::string entry = "DATA/FormMain3/MicroText.gi";

    log_message("reading package");
    const srhd::PackageReader reader(package);
    const auto bytes = reader.read_file(entry);
    sample_memory("package_read");
    log_message("decoding resource");
    const std::uint64_t decode_start_us = sceKernelGetProcessTimeWide();
    const auto image = srhd::assets::decode_gi(bytes);
    const std::uint64_t decode_us = sceKernelGetProcessTimeWide() - decode_start_us;
    dump_decoded_image(image);
    sample_memory("decoded");

  // D27: the localization data the game loads at startup.  GR_Main.pas:2590
  // reads CFG/<Lang>/Lang.dat into LanguageDataConfig and
  // LoadMicroModuleConfiguration (aConst.pas:2582) turns its MicroModuls block
  // into the TMicroModuleInfo table.  The slice bundles the English file only;
  // a missing or broken file leaves the table empty rather than failing the run,
  // which is what a script without any Bonus* call sees anyway.
  std::vector<srhd::game::config::MicroModuleTemplate> micro_modules;
  std::vector<srhd::game::config::WeaponInfoTemplate> weapon_infos;
  std::optional<srhd::game::item::HullFragilityTables> hull_tables;
  std::optional<srhd::game::config::EquipmentConfig> equipment_config;
  std::optional<srhd::game::config::HullSeriesTable> hull_series_table;
  std::optional<srhd::ui::Layout> main_layout;
  {
    log_message("loading language configuration");
    const std::uint64_t config_start_us = sceKernelGetProcessTimeWide();
    try {
      srhd::resources::ConfigTree language;
      language.load_from_encrypted_dat_file(data_root + "/CFG/Eng/Lang.dat");
      micro_modules =
          srhd::game::config::load_micro_module_templates(language);
      weapon_infos = srhd::game::config::load_weapon_templates(language);
      std::vector<srhd::game::item::ModuleFragility> fragility_modules;
      fragility_modules.reserve(micro_modules.size());
      for (const auto& module : micro_modules) {
        srhd::game::item::ModuleFragility module_fragility;
        module_fragility.factor = module.fragility_factor;
        module_fragility.by_class = module.fragility_by_damage_class;
        fragility_modules.push_back(module_fragility);
      }
      hull_tables = srhd::game::config::load_hull_fragility(
          language, fragility_modules);
      equipment_config =
          srhd::game::config::load_equipment_config(language);
      hull_series_table = srhd::game::config::load_hull_series(language);
      try {
        srhd::resources::ConfigTree main_tree;
        main_tree.load_from_encrypted_dat_file(data_root + "/CFG/Main.dat");
        main_layout = srhd::ui::load_control_layout(
            main_tree, "ML.MainForm.Panel", 1024, 768, 960, 544, "GraphButton");
      } catch (const std::exception& error) {
        log_printf("main configuration failed: %s", error.what());
      }
      sample_memory("configuration_tree_live");
      log_printf(
          "language configuration: checksum %d blocks %u micro modules %u "
          "weapons %u hull fragility %d",
          language.checksum_ok() ? 1 : 0,
          static_cast<unsigned int>(language.block_count()),
          static_cast<unsigned int>(micro_modules.size()),
          static_cast<unsigned int>(weapon_infos.size()),
          hull_tables.has_value() ? 1 : 0);
      log_printf(
          "equipment configuration: hull %d fuel %d engine %d radar %d "
          "scanner %d hook %d",
          equipment_config.has_value() ? equipment_config->hull_base_size : 0,
          equipment_config.has_value() ? equipment_config->fuel_tanks_base_size
                                       : 0,
          equipment_config.has_value() ? equipment_config->engine_base_size : 0,
          equipment_config.has_value() ? equipment_config->radar_base_size : 0,
          equipment_config.has_value() ? equipment_config->scanner_base_size : 0,
          equipment_config.has_value() ? equipment_config->cargo_hook_base_size
                                       : 0);
      log_printf("hull series: count %d",
                 hull_series_table.has_value()
                     ? static_cast<int>(hull_series_table->series.size())
                     : 0);
      log_printf("ui main controls: %u",
                 main_layout.has_value()
                     ? static_cast<unsigned int>(main_layout->elements.size())
                     : 0u);
    } catch (const std::exception& error) {
      log_printf("language configuration failed: %s", error.what());
    }
    log_printf("language configuration us %s",
               u64_string(sceKernelGetProcessTimeWide() - config_start_us)
                   .c_str());
   }

  sample_memory("configuration_loaded");

  // U12: the resource index that maps GI names (e.g. button art) to packages.
  try {
    srhd::resources::DataIndex cache_index;
    cache_index.load_from_file(data_root + "/CFG/CacheData.dat");
    log_printf("cache index: entries %u",
               static_cast<unsigned int>(cache_index.entry_count()));
  } catch (const std::exception& error) {
    log_printf("cache index failed: %s", error.what());
  }

  // G4: generate the galaxy once and apply it through the bridge, then read the
  // graph back through the galaxy/sector bindings.
  log_message("generating galaxy");
  {
    srhd::game::script_fun::ScriptFunState generated_state;
    const srhd::game::galaxy::GenerationConfig generation_config;
    const srhd::game::galaxy::GeneratedGalaxy generated_galaxy =
        srhd::game::galaxy::generate_galaxy(123456, generation_config);
    srhd::game::script_fun::apply_generated_galaxy(generated_state,
                                                   generated_galaxy);
    const auto generated_builtins =
        srhd::game::script_fun::make_script_fun_builtins(generated_state);
    srhd::script::Program generation(
        "sc = GalaxySectors();\n"
        "s0 = GalaxyStar(0);\n"
        "c0 = StarToCon(s0);\n"
        "n0 = ConStars(c0);\n"
        "v0 = SectorVisible(c0);\n"
        "nr = ConNear(c0, GalaxySectors(1));\n",
        generated_builtins);
    for (const char* name : {"sc", "s0", "c0", "n0", "v0", "nr"}) {
      generation.variables()[name] = srhd::script::Value{};
    }
    generation.run();
    log_printf(
        "galaxy generation: stars %u planets %u sectors %d galaxiesectors %d "
        "star0 %d sector0 %d stars0 %d visible %d near %d main_pirate %u",
        static_cast<unsigned int>(generated_state.stars.size()),
        static_cast<unsigned int>(generated_state.planets.size()),
        static_cast<int>(generated_state.constellations.size()),
        generation.variable("sc").as_int(),
        generation.variable("s0").as_int(),
        generation.variable("c0").as_int(),
        generation.variable("n0").as_int(),
        generation.variable("v0").as_int(),
        generation.variable("nr").as_int(),
        generated_state.main_pirate_planet);
  }
  sample_memory("galaxy_generated");

  // B2: ShipRefit raises the money (clamped to 100000000) and the equipped
  // hull's weight/hull points, and answers 1.
  log_message("running ship refit");
  {
    srhd::game::script_fun::ScriptFunState refit_state;
    const std::uint32_t refit_ship = refit_state.AddShip(u"RefitShip");
    refit_state.player_ship = refit_ship;
    const auto refit_builtins =
        srhd::game::script_fun::make_script_fun_builtins(refit_state);
    srhd::script::Program refit(
        "hull = CreateHull(2, 250, 3, 2);\n"
        "AddItemToShip(ship, hull);\n"
        "ShipMoney(ship, 1000);\n"
        "a = ShipRefit(ship, 400, 200000000);\n",
        refit_builtins);
    for (const char* name : {"hull", "ship", "a"}) {
      refit.variables()[name] = srhd::script::Value{};
    }
    refit.variables()["ship"] = srhd::script::Value::from_dword(refit_ship);
    refit.run();
    const srhd::game::script_fun::ShipInfo& refit_info =
        *refit_state.FindShip(refit_ship);
    const srhd::game::script_fun::ScriptItemObject* refit_hull =
        refit_state.ItemObjectFor(refit_info.equipped_hull);
    log_printf("ship refit: answer %d money %d weight %d",
               refit.variable("a").as_int(), refit_info.money,
               refit_hull != nullptr ? refit_hull->weight : 0);
  }
  sample_memory("ship_refit");

  // B3: BuyPirate/BuyTransport/BuyWarrior spawn skeleton ships from a planet with
  // the economy budget and the right type/subtype.
  log_message("running buy ship creators");
  {
    srhd::game::script_fun::ScriptFunState buy_state;
    const std::uint32_t buy_star = buy_state.AddStar(u"BuyStar", 10, 20);
    if (equipment_config.has_value()) {
      buy_state.equipment = *equipment_config;
    }
    if (hull_series_table.has_value()) {
      buy_state.hull_series = *hull_series_table;
    }
    const std::uint32_t buy_planet = buy_state.AddPlanet(u"BuyPlanet");
    srhd::game::script_fun::PlanetInfo* buy_planet_info =
        buy_state.PlanetFor(buy_planet);
    buy_planet_info->star = static_cast<std::int32_t>(buy_star);
    buy_planet_info->owner = srhd::game::script_fun::k_owner_human;
    buy_planet_info->race = 2;
    buy_planet_info->random_state = 1234;
    const auto buy_builtins =
        srhd::game::script_fun::make_script_fun_builtins(buy_state);
    srhd::script::Program buy(
        "pi = BuyPirate(planet);\n"
        "tr = BuyTransport(planet, 1);\n"
        "wa = BuyWarrior(planet);\n",
        buy_builtins);
    for (const char* name : {"pi", "tr", "wa", "planet"}) {
      buy.variables()[name] = srhd::script::Value{};
    }
    buy.variables()["planet"] = srhd::script::Value::from_dword(buy_planet);
    buy.run();
    const srhd::game::script_fun::ShipInfo* buy_pirate =
        buy_state.ShipFor(buy.variable("pi").as_dword());
    const srhd::game::script_fun::ShipInfo* buy_transport =
        buy_state.ShipFor(buy.variable("tr").as_dword());
    const srhd::game::script_fun::ShipInfo* buy_warrior =
        buy_state.ShipFor(buy.variable("wa").as_dword());
    const int spawned_hull =
        equipment_config.has_value()
            ? equipment_config->hull_base_size * 7 / 10
            : 0;
    log_printf("equipment spawn: hull %d fuel %d engine %d jump %d", spawned_hull,
               buy_transport != nullptr ? buy_transport->fuel_capacity : 0,
               buy_transport != nullptr ? buy_transport->engine : 0,
               buy_transport != nullptr ? buy_transport->jump_range : 0);
    const int picked_series =
        buy_transport != nullptr && buy_transport->equipped_hull != 0
            ? buy_state.ItemObjectFor(buy_transport->equipped_hull)->hull_series
            : -1;
    int picked_size = 0;
    if (picked_series >= 0 &&
        static_cast<std::size_t>(picked_series) <
            buy_state.hull_series.series.size()) {
      picked_size = buy_state.hull_series
                        .series[static_cast<std::size_t>(picked_series)]
                        .size_percent;
    }
    log_printf("hull series pick: index %d size %d", picked_series, picked_size);
    log_printf("hull slots: fuel %d radar %d weapon %d art %d cost %d",
               buy_transport != nullptr ? buy_transport->slot_counts[0] : 0,
               buy_transport != nullptr ? buy_transport->slot_counts[2] : 0,
               buy_transport != nullptr ? buy_transport->slot_counts[7] : 0,
               buy_transport != nullptr ? buy_transport->slot_counts[8] : 0,
               buy_transport != nullptr && buy_transport->equipped_hull != 0
                   ? buy_state.ItemObjectFor(buy_transport->equipped_hull)->cost
                   : 0);
    int engine_cost = 0;
    int radar_cost = 0;
    if (buy_transport != nullptr) {
      for (const std::uint32_t handle : buy_transport->inventory) {
        const srhd::game::script_fun::ScriptItemObject* item =
            buy_state.ItemObjectFor(handle);
        if (item == nullptr) {
          continue;
        }
        if (item->item_type ==
            static_cast<std::uint32_t>(
                srhd::game::script_fun::k_item_type_engine)) {
          engine_cost = item->cost;
        } else if (item->item_type ==
                   static_cast<std::uint32_t>(
                       srhd::game::script_fun::k_item_type_radar)) {
          radar_cost = item->cost;
        }
      }
    }
    log_printf("equipment costs: engine %d radar %d", engine_cost, radar_cost);
    log_printf("buy ships: pirate type %u ptype %d transport type %u ttype %d "
               "warrior type %u wtype %d",
               buy_pirate != nullptr ? buy_pirate->type_id : 0u,
               buy_pirate != nullptr ? buy_pirate->pirate_type : -1,
               buy_transport != nullptr ? buy_transport->type_id : 0u,
               buy_transport != nullptr ? buy_transport->transport_type : -1,
               buy_warrior != nullptr ? buy_warrior->type_id : 0u,
               buy_warrior != nullptr ? buy_warrior->warrior_type : -1);
  }
  sample_memory("buy_ships");

  // C8a: a planet equipment shop (hull/fuel/engine/radar/scanner) with prices.
  log_message("generating planet shop");
  {
    srhd::game::script_fun::ScriptFunState shop_state;
    if (equipment_config.has_value()) {
      shop_state.equipment = *equipment_config;
    }
    shop_state.weapon_templates = weapon_infos;
    const std::uint32_t shop_star = shop_state.AddStar(u"ShopStar", 10, 20);
    const std::uint32_t shop_planet = shop_state.AddPlanet(u"ShopPlanet");
    srhd::game::script_fun::PlanetInfo* shop_info =
        shop_state.PlanetFor(shop_planet);
    shop_info->star = static_cast<std::int32_t>(shop_star);
    shop_info->owner = srhd::game::script_fun::k_owner_human;
    shop_info->race = 2;
    shop_info->random_state = 424242;
    shop_info->invention_levels.fill(3);
    shop_state.generate_equipment_shop(*shop_info);
    const int first_cost =
        shop_info->equipment_shop.empty()
            ? 0
            : shop_state.ItemObjectFor(shop_info->equipment_shop.front())->cost;
    log_printf("planet shop: items %u first_cost %d",
               static_cast<unsigned int>(shop_info->equipment_shop.size()),
               first_cost);
    const std::uint32_t shop_buyer = shop_state.AddShip(u"ShopBuyer");
    srhd::game::script_fun::ShipInfo* shop_buyer_info =
        shop_state.ShipFor(shop_buyer);
    shop_buyer_info->slot_counts = shop_state.equipment.k_default_hull_slot_counts;
    shop_buyer_info->money = 1000000;
    const int bought =
        shop_state.buy_equipment_at_planet(*shop_buyer_info, *shop_info);
    log_printf("equipment buy: count %d money %d", bought,
               shop_buyer_info->money);
  }
  sample_memory("planet_shop");

  // B4: BuyRanger spawns a skeleton ranger with a career and skills.
  log_message("running buy ranger");
  {
    srhd::game::script_fun::ScriptFunState ranger_state;
    const std::uint32_t ranger_star =
        ranger_state.AddStar(u"RangerStar", 10, 20);
    const std::uint32_t ranger_planet = ranger_state.AddPlanet(u"RangerPlanet");
    srhd::game::script_fun::PlanetInfo* ranger_planet_info =
        ranger_state.PlanetFor(ranger_planet);
    ranger_planet_info->star = static_cast<std::int32_t>(ranger_star);
    ranger_planet_info->owner = srhd::game::script_fun::k_owner_human;
    ranger_planet_info->race = 2;
    ranger_planet_info->random_state = 333;
    const auto ranger_builtins =
        srhd::game::script_fun::make_script_fun_builtins(ranger_state);
    srhd::script::Program ranger(
        "h = BuyRanger(planet);\n", ranger_builtins);
    for (const char* name : {"h", "planet"}) {
      ranger.variables()[name] = srhd::script::Value{};
    }
    ranger.variables()["planet"] =
        srhd::script::Value::from_dword(ranger_planet);
    ranger.run();
    const srhd::game::script_fun::ShipInfo* ranger_ship =
        ranger_state.ShipFor(ranger.variable("h").as_dword());
    int ranger_careers = 0;
    if (ranger_ship != nullptr) {
      for (const auto status : ranger_ship->career_status) {
        if (status != 0) {
          ++ranger_careers;
        }
      }
    }
    log_printf("buy ranger: type %u careers %d",
               ranger_ship != nullptr ? ranger_ship->type_id : 0u,
               ranger_careers);
  }
  sample_memory("buy_ranger");

  // T1: one turn advances ship orders and planet orbits on the script galaxy.
  log_message("advancing turn cycle");
  {
    srhd::game::script_fun::ScriptFunState turn_state;
    turn_state.AddStar(u"Dest", 10, 0);
    const std::uint32_t turn_ship_handle = turn_state.AddShip(u"Mover");
    srhd::game::script_fun::ShipInfo* turn_ship =
        turn_state.ShipFor(turn_ship_handle);
    turn_ship->speed = 1;
    turn_ship->order = srhd::game::script_fun::k_order_move;
    turn_ship->order_destination_x = 10.0f;
    turn_ship->order_destination_y = 0.0f;
    const std::uint32_t turn_planet = turn_state.AddPlanet(u"Orb");
    srhd::game::script_fun::PlanetInfo* turn_orbit =
        turn_state.PlanetFor(turn_planet);
    turn_orbit->orbit_angle_degrees = 350.0;
    turn_orbit->orbital_velocity = 20.0;
    turn_state.advance_turn();
    turn_state.advance_turn();
    log_printf("turn cycle: x %d angle %d turn %d", turn_ship->x,
               static_cast<int>(turn_orbit->orbit_angle_degrees), turn_state.turn);
  }
  sample_memory("turn_cycle");

  // T3: OrderTakeOff launches a docked ship and MakeShipEnterStar puts a ship in
  // transit to another star.
  log_message("running takeoff and enter star");
  {
    srhd::game::script_fun::ScriptFunState order_state;
    const std::uint32_t order_star = order_state.AddStar(u"Sol", 0, 0);
    const std::uint32_t order_planet = order_state.AddPlanet(u"P");
    srhd::game::script_fun::PlanetInfo* order_orbit =
        order_state.PlanetFor(order_planet);
    order_orbit->star = static_cast<std::int32_t>(order_star);
    order_orbit->orbit_radius = 100.0;
    order_orbit->orbit_angle_degrees = 0.0;
    order_orbit->random_state = 13;
    const std::uint32_t taker = order_state.AddShip(u"Taker");
    srhd::game::script_fun::ShipInfo* taker_info = order_state.ShipFor(taker);
    taker_info->speed = 100;
    taker_info->seed = 7;
    taker_info->planet = static_cast<std::int32_t>(order_planet);
    const std::uint32_t enter_dest = order_state.AddStar(u"Dest", 30, 40);
    const std::uint32_t enter_origin = order_state.AddStar(u"Origin", 0, 0);
    const std::uint32_t mover = order_state.AddShip(u"Mover");
    const auto order_builtins =
        srhd::game::script_fun::make_script_fun_builtins(order_state);
    srhd::script::Program order(
        "OrderTakeOff(taker);\n"
        "MakeShipEnterStar(mover, dest, origin, 77);\n",
        order_builtins);
    for (const char* name : {"taker", "mover", "dest", "origin"}) {
      order.variables()[name] = srhd::script::Value{};
    }
    order.variables()["taker"] = srhd::script::Value::from_dword(taker);
    order.variables()["mover"] = srhd::script::Value::from_dword(mover);
    order.variables()["dest"] = srhd::script::Value::from_dword(enter_dest);
    order.variables()["origin"] = srhd::script::Value::from_dword(enter_origin);
    order.run();
    const srhd::game::script_fun::ShipInfo* taker_after =
        order_state.ShipFor(taker);
    const srhd::game::script_fun::ShipInfo* mover_info =
        order_state.ShipFor(mover);
    log_printf("order t3: takeoff %d enter %d hyper %d",
               taker_after != nullptr ? taker_after->order : -1,
               mover_info != nullptr ? mover_info->order : -1,
               mover_info != nullptr && mover_info->in_hyperspace ? 1 : 0);
  }
  sample_memory("takeoff_enter");

  // T4: ShipCanJump checks every star pair against the jump range and the
  // optional fuel; ShipFreeFlight is a recorded no-op (AI not modelled).
  log_message("running jump check and free flight");
  {
    srhd::game::script_fun::ScriptFunState jump_state;
    const std::uint32_t js1 = jump_state.AddStar(u"A", 0, 0);
    const std::uint32_t js2 = jump_state.AddStar(u"B", 10, 0);
    const std::uint32_t js3 = jump_state.AddStar(u"C", 30, 0);
    const std::uint32_t jumper = jump_state.AddShip(u"Jumper");
    srhd::game::script_fun::ShipInfo* jumper_info = jump_state.ShipFor(jumper);
    jumper_info->jump_range = 15;
    jumper_info->fuel = 12;
    const auto jump_builtins =
        srhd::game::script_fun::make_script_fun_builtins(jump_state);
    srhd::script::Program jump(
        "a = ShipCanJump(jumper, s1, s2);\n"
        "b = ShipCanJump(jumper, s1, s3);\n"
        "c = ShipCanJump(jumper, s1, s2, 1);\n"
        "d = ShipCanJump(jumper, s1, s3, 1);\n"
        "ShipFreeFlight(jumper);\n",
        jump_builtins);
    for (const char* name : {"a", "b", "c", "d", "jumper", "s1", "s2", "s3"}) {
      jump.variables()[name] = srhd::script::Value{};
    }
    jump.variables()["jumper"] = srhd::script::Value::from_dword(jumper);
    jump.variables()["s1"] = srhd::script::Value::from_dword(js1);
    jump.variables()["s2"] = srhd::script::Value::from_dword(js2);
    jump.variables()["s3"] = srhd::script::Value::from_dword(js3);
    jump.run();
    log_printf("jump t4: a %d b %d c %d d %d", jump.variable("a").as_int(),
               jump.variable("b").as_int(), jump.variable("c").as_int(),
               jump.variable("d").as_int());
  }
  sample_memory("jump_free_flight");

  // D28: the pair the plot scripts call.  PC_part1.scr, PC_part3.scr and
  // PC_fem_rangers.scr write BuildListOfMMByPriority(rewards, low, high) as a
  // statement, drop the count it answers and read rewards[i] back through
  // BonusText, so the array reaches the caller only through the builtin's own
  // first argument.  Running that shape here keeps the write-back honest.
  log_message("building reward list");
  {
    srhd::game::script_fun::ScriptFunState reward_state;
    reward_state.micro_module_templates = micro_modules;
    const auto reward_builtins =
        srhd::game::script_fun::make_script_fun_builtins(reward_state);
    srhd::script::Program rewards(
        "n = BuildListOfMMByPriority(rewards, 0, 100);\n"
        "t = BonusText(rewards[0]);\n",
        reward_builtins);
    for (const char* name : {"rewards", "n", "t"}) {
      rewards.variables()[name] = srhd::script::Value{};
    }
    rewards.run();

    std::string text = rewards.variable("t").as_string();
    std::string escaped;
    escaped.reserve(text.size());
    for (const char character : text) {
      if (character == '\r') {
        escaped += "\\r";
      } else if (character == '\n') {
        escaped += "\\n";
      } else {
        escaped += character;
      }
    }
    if (escaped.size() > 100) {
      escaped.resize(100);
    }
    log_printf("reward list: count %d text %s", rewards.variable("n").as_int(),
               escaped.c_str());
  }

  // D29: the galaxy, planet, star and ship accessors the plot scripts read
  // instead of computing the values themselves.  PC_fem_rangers.scr feeds
  // ShipGetBad(CurShip) and ShipSpeed(Player()) straight into an `if`, and
  // PC_pla15.scr indexes StarPlanets(quest_star, Rnd(1,1000) %
  // StarPlanets(quest_star)), so answering all three on the device keeps the
  // group table and the planet-to-star link honest.
  log_message("reading galaxy accessors");
  {
    srhd::game::script_fun::ScriptFunState galaxy_state;
    galaxy_state.AddShip(u"SliceShip");
    galaxy_state.AddShip(u"SliceWing");
    galaxy_state.player_ship = 1;
    const std::uint32_t star = galaxy_state.AddStar(u"SliceStar", 10, 20);
    const std::uint32_t planet = galaxy_state.AddPlanet(u"SlicePlanet");
    galaxy_state.PlanetFor(planet)->star = static_cast<std::int32_t>(star);
    galaxy_state.PlanetFor(planet)->owner = 1;
    galaxy_state.SetGroupShip(0, 1);
    galaxy_state.SetGroupShip(0, 2);
    galaxy_state.ships[1].speed = 42;
    galaxy_state.galaxy_tech_level = 7;
    const auto builtins =
        srhd::game::script_fun::make_script_fun_builtins(galaxy_state);
    srhd::script::Program galaxy(
        "g = GroupShip(0, 0);\n"
        "w = GroupShip(0, 1);\n"
        "GroupSetBad(0, 1);\n"
        "b = ShipGetBad(1);\n"
        "s = ShipSpeed(2);\n"
        "o = ShipOwner(2);\n"
        "p = PlanetOwner(planet);\n"
        "r = PlanetRace(planet);\n"
        "f = StarOwner(star);\n"
        "n = NoComeKlingToStar(star);\n"
        "c = StarPlanets(star);\n"
        "t = GalaxyTechLevel();\n",
        builtins);
    for (const char* name :
         {"g", "w", "b", "s", "o", "p", "r", "f", "n", "c", "t", "planet",
          "star"}) {
      galaxy.variables()[name] = srhd::script::Value{};
    }
    galaxy.variables()["planet"] = srhd::script::Value::from_dword(planet);
    galaxy.variables()["star"] = srhd::script::Value::from_dword(star);
    galaxy.run();
    log_printf(
        "galaxy accessors: group %d %d bad %d speed %d owner %d planet %d "
        "race %d faction %d nokling %d planets %d tech %d",
        galaxy.variable("g").as_int(), galaxy.variable("w").as_int(),
        galaxy.variable("b").as_int(), galaxy.variable("s").as_int(),
        galaxy.variable("o").as_int(), galaxy.variable("p").as_int(),
        galaxy.variable("r").as_int(), galaxy.variable("f").as_int(),
        galaxy.variable("n").as_int(), galaxy.variable("c").as_int(),
        galaxy.variable("t").as_int());
  }

  // D30: the equipment/special bindings.  The corpus calls
  // SpecialToEquipment(FindBonusByName(...), ShipItems(...)) and
  // CreateEquipmentWithSpecial(template, size, level, owner) to give out
  // special-module equipment.  Running the deterministic form keeps the two
  // module slots, the stat array and the hull rescale honest on the device.
  log_message("running equipment bindings");
  {
    int special_index = -1;
    for (std::size_t i = 0; i < micro_modules.size(); ++i) {
      if (micro_modules[i].special_only) {
        special_index = static_cast<int>(i);
        break;
      }
    }
    srhd::game::script_fun::ScriptFunState equipment_state;
    equipment_state.micro_module_templates = micro_modules;
    equipment_state.weapon_templates = weapon_infos;
    equipment_state.AddShip(u"SlicePlayer");
    equipment_state.player_ship = 1;
    equipment_state.galaxy_tech_level = 7;
    equipment_state.current_turn = 10;
    const auto equipment_builtins =
        srhd::game::script_fun::make_script_fun_builtins(equipment_state);
    std::string source =
        "h = CreateHull(2, 100, 3, 2);\n"
        "ItemImprovement(h, 2);\n"
        "ModuleToEquipment(0, h);\n"
        "ShipSpecialBonuses(1, 0, 7);\n"
        "o = ShipSpecialBonuses(1, 0);\n"
        "t = ShipSpecialBonuses(1, 0, 'Total');\n";
    if (special_index >= 0) {
      source += "SpecialToEquipment(si, h);\n";
      source += "SpecialToEquipment(-1, h);\n";
      source += "e = CreateEquipmentWithSpecial(si, 20, 1, 2);\n";
    }
    srhd::script::Program equipment(
        source, equipment_builtins);
    for (const char* name : {"h", "o", "t", "e", "si"}) {
      equipment.variables()[name] = srhd::script::Value{};
    }
    equipment.variables()["si"] =
        srhd::script::Value::from_int(special_index);
    equipment.run();
    const auto* hull =
        equipment_state.ItemObjectFor(equipment.variable("h").as_dword());
    log_printf(
        "equipment bindings: own %d total %d armor %d weight %d micro %d "
        "special %d",
        equipment.variable("o").as_int(), equipment.variable("t").as_int(),
        hull != nullptr ? hull->armor : -1, hull != nullptr ? hull->weight : -1,
        hull != nullptr ? hull->micro_module_index : -1,
        hull != nullptr ? hull->special_module_index : -1);
    if (special_index >= 0) {
      const auto* special =
          equipment_state.ItemObjectFor(equipment.variable("e").as_dword());
      log_printf("equipment special: type %d special %d weight %d hull type %d",
                 special != nullptr
                     ? static_cast<int>(special->item_type)
                     : -1,
                 special != nullptr ? special->special_module_index : -1,
                 special != nullptr ? special->weight : -1,
                 special != nullptr ? special->hull_type : -1);
    }
  }

  // D31: the ship improvement pass.  The mission scripts buff quest ships with
  // ShipImproveItems(ship, N); the slice improves a fresh hull and logs the
  // Armor and cost it gained.  The hull carries RandomState 0, whose first
  // NextRandomUnitFloat gates the pick, so the pass is deterministic.
  log_message("running ship improvement");
  {
    using srhd::game::script_fun::ScriptItemClass;
    srhd::game::script_fun::ScriptFunState improve_state;
    improve_state.micro_module_templates = micro_modules;
    improve_state.weapon_templates = weapon_infos;
    const std::uint32_t ship = improve_state.AddShip(u"SliceQuestShip");
    improve_state.player_ship = ship;
    const std::uint32_t hull = improve_state.AddItemObject(
        ScriptItemClass::kHull,
        static_cast<std::uint32_t>(
            srhd::game::script_fun::k_item_type_hull));
    auto* hull_obj = improve_state.ItemObjectFor(hull);
    hull_obj->weight = 100;
    hull_obj->hull_points = 100;
    hull_obj->owner = 2;
    hull_obj->cost = 1000;
    auto* ship_info = improve_state.ShipFor(ship);
    ship_info->inventory.push_back(hull);
    ship_info->equipped_hull = hull;
    ship_info->random_state = 0;
    improve_state.galaxy_tech_level = 7;
    improve_state.current_turn = 10;
    const auto improve_builtins =
        srhd::game::script_fun::make_script_fun_builtins(improve_state);
    srhd::script::Program improve("r = ShipImproveItems(s, 5);\n",
                                  improve_builtins);
    for (const char* name : {"r", "s"}) {
      improve.variables()[name] = srhd::script::Value{};
    }
    improve.variables()["s"] = srhd::script::Value::from_dword(ship);
    improve.run();
    const auto* improved = improve_state.ItemObjectFor(hull);
    log_printf("ship improvement: answer %d armor %d cost %d micro %d",
               improve.variable("r").as_int(),
               improved != nullptr ? improved->armor : -1,
               improved != nullptr ? improved->cost : -1,
               improved != nullptr ? improved->micro_module_index : -1);
  }

  // D32: the star roster and neighbourhood.  GalaxyStars/StarNearbyStars read
  // TStar.StarDistances, the all-stars list sorted by rounded distance, so the
  // slice places three stars on a line and reads the neighbour chain back.
  log_message("reading star neighbourhood");
  {
    srhd::game::script_fun::ScriptFunState star_state;
    const std::uint32_t s0 = star_state.AddStar(u"NeighbourA", 0, 0);
    const std::uint32_t s1 = star_state.AddStar(u"NeighbourB", 30, 40);
    const std::uint32_t s2 = star_state.AddStar(u"NeighbourC", 60, 80);
    star_state.stars[1].control_faction =
        srhd::game::script_fun::k_star_faction_dominators;
    const auto star_builtins =
        srhd::game::script_fun::make_script_fun_builtins(star_state);
    srhd::script::Program stars_program(
        "count = GalaxyStars();\n"
        "self0 = StarNearbyStars(s0, 0);\n"
        "near1 = StarNearbyStars(s0, 1);\n"
        "dist1 = StarNearbyStarsDist(s0, 1);\n"
        "enemy = DistToNearestEnemySystem(s0);\n"
        "StarCustomFaction(s2, 'Pirates');\n"
        "cf = StarCustomFaction(s2);\n",
        star_builtins);
    for (const char* name :
         {"count", "self0", "near1", "dist1", "enemy", "cf", "s0", "s2"}) {
      stars_program.variables()[name] = srhd::script::Value{};
    }
    stars_program.variables()["s0"] = srhd::script::Value::from_dword(s0);
    stars_program.variables()["s2"] = srhd::script::Value::from_dword(s2);
    stars_program.run();
    log_printf(
        "star neighbourhood: count %d self %d near %d dist %d enemy %d cf %s",
        stars_program.variable("count").as_int(),
        stars_program.variable("self0").as_dword() == s0 ? 1 : 0,
        stars_program.variable("near1").as_dword() == s1 ? 1 : 0,
        stars_program.variable("dist1").as_int(),
        stars_program.variable("enemy").as_int(),
        stars_program.variable("cf").as_string().c_str());
  }

  // D33: the ship service bindings.  ShipFreeSpace reads GetCargoFreeSpace,
  // ShipFuel/ShipRefuel move the fuel level, and ShipRepairEq repairs equipped
  // equipment and artefacts.  The slice fills a hull, a broken gear item and a
  // broken artefact, then reads the service back.
  log_message("running ship service");
  {
    using srhd::game::script_fun::ScriptItemClass;
    srhd::game::script_fun::ScriptFunState service_state;
    const std::uint32_t ship = service_state.AddShip(u"SliceServiceShip");
    service_state.player_ship = ship;
    auto* ship_info = service_state.ShipFor(ship);
    const std::uint32_t hull = service_state.AddItemObject(
        ScriptItemClass::kHull,
        static_cast<std::uint32_t>(
            srhd::game::script_fun::k_item_type_hull));
    const std::uint32_t gear =
        service_state.AddItemObject(ScriptItemClass::kEquipment, 45);
    const std::uint32_t art =
        service_state.AddItemObject(ScriptItemClass::kArtefact, 10);
    service_state.ItemObjectFor(hull)->weight = 100;
    ship_info->inventory.push_back(hull);
    ship_info->equipped_hull = hull;
    {
      auto* item = service_state.ItemObjectFor(gear);
      item->weight = 20;
      item->equipped_flag = true;
      item->broken = true;
    }
    {
      auto* item = service_state.ItemObjectFor(art);
      item->weight = 5;
      item->equipped_flag = true;
      item->broken = true;
    }
    ship_info->inventory.push_back(gear);
    ship_info->artefacts.push_back(art);
    ship_info->cargo_goods[0].count = 10;
    ship_info->fuel = 5;
    ship_info->fuel_capacity = 50;
    const auto service_builtins =
        srhd::game::script_fun::make_script_fun_builtins(service_state);
    srhd::script::Program service(
        "free = ShipFreeSpace(s);\n"
        "f0 = ShipFuel(s);\n"
        "ShipRefuel(s);\n"
        "f1 = ShipFuel(s);\n"
        "ShipRepairEq(s);\n",
        service_builtins);
    for (const char* name : {"free", "f0", "f1", "s"}) {
      service.variables()[name] = srhd::script::Value{};
    }
    service.variables()["s"] = srhd::script::Value::from_dword(ship);
    service.run();
    const auto* repaired = service_state.ItemObjectFor(gear);
    log_printf("ship service: free %d fuel %d refuel %d broken %d",
               service.variable("free").as_int(),
               service.variable("f0").as_int(),
               service.variable("f1").as_int(),
               repaired != nullptr && repaired->broken ? 1 : 0);
  }

  // D34: pirate status and text tags.  RaisePirateRank moves TNormalShip.
  // PirateRank, ShipInPirateClan reads the player's clan or the pirate owner,
  // ShipInFear reads TNormalShip.InFear, and DeleteTags strips markup.
  log_message("running pirate status and tags");
  {
    srhd::game::script_fun::ScriptFunState pirate_state;
    const std::uint32_t player = pirate_state.AddShip(u"SlicePlayer");
    const std::uint32_t pirate = pirate_state.AddShip(u"SlicePirate");
    pirate_state.player_ship = player;
    pirate_state.ShipFor(pirate)->owner =
        srhd::game::script_fun::k_owner_pirate;
    const auto pirate_builtins =
        srhd::game::script_fun::make_script_fun_builtins(pirate_state);
    srhd::script::Program tags(
        "RaisePirateRank(pl);\n"
        "RaisePirateRank(pl);\n"
        "c = ShipInPirateClan(px);\n"
        "f = ShipInFear(px);\n"
        "t = DeleteTags(tagged);\n",
        pirate_builtins);
    for (const char* name : {"c", "f", "t", "pl", "px", "tagged"}) {
      tags.variables()[name] = srhd::script::Value{};
    }
    tags.variables()["pl"] = srhd::script::Value::from_dword(player);
    tags.variables()["px"] = srhd::script::Value::from_dword(pirate);
    tags.variables()["tagged"] =
        srhd::script::Value::from_string("a<b>c<color=1,2,3>d");
    tags.run();
    log_printf("pirate status: rank %d clan %d fear %d tags %s",
               pirate_state.ShipFor(player)->pirate_rank,
               tags.variable("c").as_dword(),
               tags.variable("f").as_int(),
               tags.variable("t").as_string().c_str());
  }

  // D35: galaxy and planet queries with the simple landing/jump/hull/race flags.
  // FindPlanet filters a star's planets by owner, ControlledSystems counts a
  // faction's stars, and the rest read and write a block or a value.
  log_message("running galaxy planet queries");
  {
    using srhd::game::script_fun::ScriptItemClass;
    srhd::game::script_fun::ScriptFunState query_state;
    const std::uint32_t player = query_state.AddShip(u"SliceQuery");
    query_state.player_ship = player;
    const std::uint32_t s0 = query_state.AddStar(u"QS0", 0, 0);
    query_state.AddStar(u"QS1", 10, 0);
    query_state.AddStar(u"QS2", 20, 0);
    query_state.stars[1].control_faction =
        srhd::game::script_fun::k_star_faction_dominators;
    query_state.stars[2].custom_faction = u"Pirates";
    const std::uint32_t p_maloc = query_state.AddPlanet(u"QPM");
    query_state.PlanetFor(p_maloc)->star = static_cast<std::int32_t>(s0);
    query_state.PlanetFor(p_maloc)->owner = 0;
    const std::uint32_t p_kling = query_state.AddPlanet(u"QPK");
    query_state.PlanetFor(p_kling)->star = static_cast<std::int32_t>(s0);
    query_state.PlanetFor(p_kling)->owner = 5;
    const std::uint32_t p_none = query_state.AddPlanet(u"QPN");
    query_state.PlanetFor(p_none)->star = static_cast<std::int32_t>(s0);
    query_state.PlanetFor(p_none)->owner = 6;
    const std::uint32_t hull = query_state.AddItemObject(
        ScriptItemClass::kHull,
        static_cast<std::uint32_t>(
            srhd::game::script_fun::k_item_type_hull));
    query_state.ItemObjectFor(hull)->hull_type = 3;
    auto* ship_info = query_state.ShipFor(player);
    ship_info->inventory.push_back(hull);
    ship_info->equipped_hull = hull;
    const auto query_builtins =
        srhd::game::script_fun::make_script_fun_builtins(query_state);
    srhd::script::Program queries(
        "f = FindPlanet(s0, 'NotMaloc,NotKling', 0, 100);\n"
        "c0 = ControlledSystems(0);\n"
        "c1 = ControlledSystems(1);\n"
        "NoLanding(pm, 1);\n"
        "nl = NoLanding(pm);\n"
        "NoJump(1);\n"
        "nj = NoJump();\n"
        "ht = HullType(hull);\n"
        "ShipPilotRace(pl, 3);\n"
        "pr = ShipPilotRace(pl);\n",
        query_builtins);
    for (const char* name : {"f", "c0", "c1", "nl", "nj", "ht", "pr", "s0",
                             "pm", "hull", "pl"}) {
      queries.variables()[name] = srhd::script::Value{};
    }
    queries.variables()["s0"] = srhd::script::Value::from_dword(s0);
    queries.variables()["pm"] = srhd::script::Value::from_dword(p_maloc);
    queries.variables()["hull"] = srhd::script::Value::from_dword(hull);
    queries.variables()["pl"] = srhd::script::Value::from_dword(player);
    queries.run();
    log_printf(
        "galaxy queries: find %d coalition %d dominator %d noland %d nojump %d "
        "hull %d pilot %d",
        queries.variable("f").as_dword() == p_none ? 1 : 0,
        queries.variable("c0").as_int(), queries.variable("c1").as_int(),
        queries.variable("nl").as_int(), queries.variable("nj").as_int(),
        queries.variable("ht").as_int(), queries.variable("pr").as_int());
  }

  // D36: space geometry.  Dist and Dist2Star over two ships, a planet on its
  // orbit and two stars.
  log_message("running space distances");
  {
    srhd::game::script_fun::ScriptFunState space_state;
    const std::uint32_t a = space_state.AddShip(u"SliceA");
    const std::uint32_t b = space_state.AddShip(u"SliceB");
    const std::uint32_t st0 = space_state.AddStar(u"DistA", 0, 0);
    const std::uint32_t st1 = space_state.AddStar(u"DistB", 30, 40);
    const std::uint32_t planet = space_state.AddPlanet(u"OrbitPlanet");
    space_state.PlanetFor(planet)->star = static_cast<std::int32_t>(st0);
    space_state.PlanetFor(planet)->orbit_radius = 100.0;
    space_state.PlanetFor(planet)->orbit_angle_degrees = 90.0;
    space_state.ShipFor(a)->x = 0;
    space_state.ShipFor(a)->y = 0;
    space_state.ShipFor(b)->x = 30;
    space_state.ShipFor(b)->y = 40;
    const auto space_builtins =
        srhd::game::script_fun::make_script_fun_builtins(space_state);
    srhd::script::Program dists(
        "d = Dist(a, b);\n"
        "dp = Dist(a, orb);\n"
        "dsq = Dist2Star(s0, s1);\n",
        space_builtins);
    for (const char* name : {"d", "dp", "dsq", "a", "b", "orb", "s0", "s1"}) {
      dists.variables()[name] = srhd::script::Value{};
    }
    dists.variables()["a"] = srhd::script::Value::from_dword(a);
    dists.variables()["b"] = srhd::script::Value::from_dword(b);
    dists.variables()["orb"] = srhd::script::Value::from_dword(planet);
    dists.variables()["s0"] = srhd::script::Value::from_dword(st0);
    dists.variables()["s1"] = srhd::script::Value::from_dword(st1);
    dists.run();
    log_printf("space distances: ship %d planet %d stars %d",
               dists.variable("d").as_int(), dists.variable("dp").as_int(),
               static_cast<int>(dists.variable("dsq").as_float()));
  }

  // D37: rank, pirate and prisoner status.
  log_message("running rank and pirate status");
  {
    srhd::game::script_fun::ScriptFunState rank_state;
    const std::uint32_t player = rank_state.AddShip(u"SliceRankPlayer");
    rank_state.player_ship = player;
    const std::uint32_t raider = rank_state.AddShip(u"SliceRaider");
    auto* raider_info = rank_state.ShipFor(raider);
    raider_info->type_id = srhd::game::script_fun::k_ship_type_pirate;
    raider_info->owner = srhd::game::script_fun::k_owner_pirate;
    raider_info->pirate_type = 2;
    raider_info->planet = 1;
    const auto rank_builtins =
        srhd::game::script_fun::make_script_fun_builtins(rank_state);
    srhd::script::Program ranks(
        "rk = ShipRank(pl);\n"
        "nrp = ShipNextRankPoints(pl);\n"
        "pt = PirateType(px);\n"
        "onside = ShipOnSidePirateClan(px);\n"
        "ShipJoinsClan(pl);\n"
        "clan = ShipInPirateClan(pl);\n"
        "term = ShipInPrison(px);\n"
        "PirateWin(3);\n"
        "win = PirateWin();\n",
        rank_builtins);
    for (const char* name :
         {"rk", "nrp", "pt", "onside", "clan", "term", "win", "pl", "px"}) {
      ranks.variables()[name] = srhd::script::Value{};
    }
    ranks.variables()["pl"] = srhd::script::Value::from_dword(player);
    ranks.variables()["px"] = srhd::script::Value::from_dword(raider);
    ranks.run();
    log_printf("rank pirate: rank %d next %d ptype %d onside %d clan %d prison %d win %d",
               ranks.variable("rk").as_int(), ranks.variable("nrp").as_int(),
               ranks.variable("pt").as_int(),
               ranks.variable("onside").as_dword(),
               ranks.variable("clan").as_dword(),
               ranks.variable("term").as_int(),
               ranks.variable("win").as_int());
  }

  // D38: holes.  HoleCreate2 seeds both endpoints from the unchanged
  // Galaxy.RandomState, so the positions match the original and both ends share
  // them.
  log_message("running holes");
  {
    srhd::game::script_fun::ScriptFunState holes_state;
    const std::uint32_t s1 = holes_state.AddStar(u"HoleA", 0, 0);
    const std::uint32_t s2 = holes_state.AddStar(u"HoleB", 100, 0);
    holes_state.turn = 10;
    const auto holes_builtins =
        srhd::game::script_fun::make_script_fun_builtins(holes_state);
    srhd::script::Program holes(
        "h = HoleCreate2(s1, s2, 'arc');\n"
        "n = GalaxyHoles();\n"
        "cnt = StarHoles(s1);\n"
        "x = HoleX1(h);\n"
        "t = HoleTurnCreate(h);\n"
        "m = HoleMap(h);\n",
        holes_builtins);
    for (const char* name : {"h", "n", "cnt", "x", "t", "m", "s1", "s2"}) {
      holes.variables()[name] = srhd::script::Value{};
    }
    holes.variables()["s1"] = srhd::script::Value::from_dword(s1);
    holes.variables()["s2"] = srhd::script::Value::from_dword(s2);
    holes.run();
    log_printf("holes: count %d touching %d x %d turn %d map %s",
               holes.variable("n").as_int(), holes.variable("cnt").as_int(),
               holes.variable("x").as_int(), holes.variable("t").as_int(),
               holes.variable("m").as_string().c_str());
  }

  // D39: ship orders.  ShipOrder/OrderFollowShip/OrderMove write the order fields
  // and ShipIsTakeoff/OrderObj/ShipTurnBeforeEndOrder read them.
  log_message("running ship orders");
  {
    srhd::game::script_fun::ScriptFunState order_state;
    const std::uint32_t player = order_state.AddShip(u"OrderPlayer");
    const std::uint32_t target = order_state.AddShip(u"OrderTarget");
    order_state.player_ship = player;
    auto* ship = order_state.ShipFor(player);
    ship->x = 0;
    ship->y = 0;
    ship->speed = 9;
    const auto order_builtins =
        srhd::game::script_fun::make_script_fun_builtins(order_state);
    srhd::script::Program orders(
        "ShipOrder(pl, 5);\n"
        "takeoff = ShipIsTakeoff(pl);\n"
        "OrderFollowShip(pl, px, 0, 0);\n"
        "follow = ShipOrder(pl);\n"
        "target = ShipOrderObj(pl);\n"
        "OrderMove(pl, 30, 40, 1);\n"
        "move = ShipOrder(pl);\n"
        "x = ShipOrder(pl, 'X');\n"
        "turn = ShipTurnBeforeEndOrder(pl);\n",
        order_builtins);
    for (const char* name :
         {"takeoff", "follow", "target", "move", "x", "turn", "pl", "px"}) {
      orders.variables()[name] = srhd::script::Value{};
    }
    orders.variables()["pl"] = srhd::script::Value::from_dword(player);
    orders.variables()["px"] = srhd::script::Value::from_dword(target);
    orders.run();
    log_printf("ship orders: takeoff %d follow %d target %d move %d x %d turn %d",
               orders.variable("takeoff").as_int(),
               orders.variable("follow").as_int(),
               orders.variable("target").as_dword(),
               orders.variable("move").as_int(),
               static_cast<int>(orders.variable("x").as_float()),
               orders.variable("turn").as_int());
  }

  // D40: skills, career status, statistics and the end-game state.
  log_message("running skills and stats");
  {
    srhd::game::script_fun::ScriptFunState stat_state;
    const std::uint32_t player = stat_state.AddShip(u"StatPlayer");
    stat_state.player_ship = player;
    const std::uint32_t star = stat_state.AddStar(u"StatStar", 0, 0);
    stat_state.stars[0].battle = 2;
    const auto stat_builtins =
        srhd::game::script_fun::make_script_fun_builtins(stat_state);
    srhd::script::Program stats(
        "ShipSkill(pl, 'Accuracy', 8);\n"
        "acc = ShipSkill(pl, 'Accuracy');\n"
        "ShipStatus(pl, 0, 2);\n"
        "cs = ShipStatus(pl, 0);\n"
        "ShipStatistic(pl, 0, 5);\n"
        "kills = ShipStatistic(pl, 0);\n"
        "battle = StarBattle(st);\n"
        "EndGame(4);\n",
        stat_builtins);
    for (const char* name : {"acc", "cs", "kills", "battle", "pl", "st"}) {
      stats.variables()[name] = srhd::script::Value{};
    }
    stats.variables()["pl"] = srhd::script::Value::from_dword(player);
    stats.variables()["st"] = srhd::script::Value::from_dword(star);
    stats.run();
    log_printf("skills: acc %d career %d kills %d battle %d end %d screen %d",
               stats.variable("acc").as_int(), stats.variable("cs").as_int(),
               stats.variable("kills").as_int(),
               stats.variable("battle").as_int(), stat_state.game_end_reason,
               stat_state.requested_screen);
  }

  // D42: planet advancement and economy.
  log_message("running planet advancement");
  {
    srhd::game::script_fun::ScriptFunState planet_state;
    const std::uint32_t star = planet_state.AddStar(u"AdvStar", 0, 0);
    planet_state.stars[0].control_faction = 0;
    const std::uint32_t low = planet_state.AddPlanet(u"AdvLow");
    planet_state.PlanetFor(low)->star = static_cast<std::int32_t>(star);
    planet_state.PlanetFor(low)->owner = 0;
    const std::uint32_t high = planet_state.AddPlanet(u"AdvHigh");
    planet_state.PlanetFor(high)->star = static_cast<std::int32_t>(star);
    planet_state.PlanetFor(high)->owner = 0;
    planet_state.PlanetFor(high)->invention_levels[0] = 10;  // score 70
    const auto planet_builtins =
        srhd::game::script_fun::make_script_fun_builtins(planet_state);
    srhd::script::Program planets(
        "adv = FindPlanetByAdvancement(100, 0);\n"
        "PlanetEco(pa, 2);\n"
        "eco = PlanetEco(pa);\n",
        planet_builtins);
    for (const char* name : {"adv", "eco", "pa"}) {
      planets.variables()[name] = srhd::script::Value{};
    }
    planets.variables()["pa"] = srhd::script::Value::from_dword(low);
    planets.run();
    log_printf("planet advancement: high %d eco %d",
               planets.variable("adv").as_dword() == high ? 1 : 0,
               planets.variable("eco").as_int());
  }

  // D43: StarListToTransitPlanetList rewrites a star list to each star's best
  // owned planet and sorts by the transit score.
  log_message("running star transit list");
  {
    srhd::game::script_fun::ScriptFunState transit_state;
    const std::uint32_t origin = transit_state.AddStar(u"TOrigin", 0, 0);
    const std::uint32_t destination = transit_state.AddStar(u"TDest", 100, 0);
    const std::uint32_t star_a = transit_state.AddStar(u"TA", 40, 0);
    const std::uint32_t star_b = transit_state.AddStar(u"TB", 60, 0);
    const std::uint32_t planet_a = transit_state.AddPlanet(u"TPA");
    transit_state.PlanetFor(planet_a)->star =
        static_cast<std::int32_t>(star_a);
    transit_state.PlanetFor(planet_a)->owner = 0;
    const std::uint32_t planet_b = transit_state.AddPlanet(u"TPB");
    transit_state.PlanetFor(planet_b)->star =
        static_cast<std::int32_t>(star_b);
    transit_state.PlanetFor(planet_b)->owner = 4;
    const auto transit_builtins =
        srhd::game::script_fun::make_script_fun_builtins(transit_state);
    srhd::script::Program transit(
        "list = newarray();\n"
        "ArrayAdd(list, a);\n"
        "ArrayAdd(list, b);\n"
        "ArrayAdd(list, o);\n"
        "ArrayAdd(list, d);\n"
        "n = StarListToTransitPlanetList(list, o, d, 100, 100, 100, 100, 100, "
        "50);\n"
        "first = list[0];\n",
        transit_builtins);
    for (const char* name : {"list", "n", "first", "a", "b", "o", "d"}) {
      transit.variables()[name] = srhd::script::Value{};
    }
    transit.variables()["a"] = srhd::script::Value::from_dword(star_a);
    transit.variables()["b"] = srhd::script::Value::from_dword(star_b);
    transit.variables()["o"] = srhd::script::Value::from_dword(origin);
    transit.variables()["d"] = srhd::script::Value::from_dword(destination);
    transit.run();
    log_printf("star transit: count %d bestlow %d",
               transit.variable("n").as_int(),
               transit.variable("first").as_dword() == planet_b ? 1 : 0);
  }

  // D44: constellation/sector bindings over host-seeded records.
  log_message("running constellations");
  {
    srhd::game::script_fun::ScriptFunState con_state;
    const std::uint32_t s0 = con_state.AddStar(u"ConStar0", 0, 0);
    const std::uint32_t s1 = con_state.AddStar(u"ConStar1", 10, 0);
    const std::uint32_t con_a = con_state.AddConstellation(u"Alpha");
    const std::uint32_t con_b = con_state.AddConstellation(u"Beta");
    con_state.AssignStarToConstellation(con_a, s0);
    con_state.AssignStarToConstellation(con_a, s1);
    con_state.ConstellationFor(con_a)->adjacent.push_back(con_b);
    con_state.ConstellationFor(con_a)->visible = true;
    const auto con_builtins =
        srhd::game::script_fun::make_script_fun_builtins(con_state);
    srhd::script::Program cons(
        "ns = GalaxySectors();\n"
        "t = StarToCon(s0);\n"
        "cs = ConStars(ca);\n"
        "near = ConNear(ca, cb);\n",
        con_builtins);
    for (const char* name : {"ns", "t", "cs", "near", "s0", "ca", "cb"}) {
      cons.variables()[name] = srhd::script::Value{};
    }
    cons.variables()["s0"] = srhd::script::Value::from_dword(s0);
    cons.variables()["ca"] = srhd::script::Value::from_dword(con_a);
    cons.variables()["cb"] = srhd::script::Value::from_dword(con_b);
    cons.run();
    log_printf("constellations: count %d members %d same %d near %d",
               cons.variable("ns").as_int(), cons.variable("cs").as_int(),
               cons.variable("t").as_dword() == con_a ? 1 : 0,
               cons.variable("near").as_int());
  }

  // D45: TruceBetweenShips clears the mutual enemy link and records the truce.
  log_message("running truce");
  {
    srhd::game::script_fun::ScriptFunState truce_state;
    const std::uint32_t player = truce_state.AddShip(u"TrucePlayer");
    truce_state.player_ship = player;
    const std::uint32_t e1 = truce_state.AddShip(u"TruceE1");
    const std::uint32_t e2 = truce_state.AddShip(u"TruceE2");
    truce_state.ShipFor(e1)->enemy_ship = e2;
    truce_state.ShipFor(e2)->enemy_ship = e1;
    const auto truce_builtins =
        srhd::game::script_fun::make_script_fun_builtins(truce_state);
    srhd::script::Program truce("TruceBetweenShips(a, b);\n", truce_builtins);
    truce.variables()["a"] = srhd::script::Value::from_dword(e1);
    truce.variables()["b"] = srhd::script::Value::from_dword(e2);
    truce.run();
    const auto* a = truce_state.ShipFor(e1);
    const auto* b = truce_state.ShipFor(e2);
    log_printf("truce: first %d second %d link %d",
               a != nullptr ? static_cast<int>(a->enemy_ship) : -1,
               b != nullptr ? static_cast<int>(b->enemy_ship) : -1,
               a != nullptr && a->truce_ship == e2 ? 1 : 0);
  }

  // D46: talk globals, wealth and partner listing.
  log_message("running talk and partners");
  {
    srhd::game::script_fun::ScriptFunState talk_state;
    const std::uint32_t player = talk_state.AddShip(u"TalkPlayer");
    talk_state.player_ship = player;
    const std::uint32_t ally = talk_state.AddShip(u"TalkAlly");
    talk_state.ShipFor(ally)->partner = player;
    talk_state.ShipFor(player)->wealth = 100;
    talk_state.talk_ship = ally;
    talk_state.talk_type = 3;
    const auto talk_builtins =
        srhd::game::script_fun::make_script_fun_builtins(talk_state);
    srhd::script::Program talk(
        "ts = GetTalkShip();\n"
        "tt = GetTalkType();\n"
        "w = ShipWealth(pl);\n"
        "n = ShipPartners(pl);\n",
        talk_builtins);
    for (const char* name : {"ts", "tt", "w", "n", "pl"}) {
      talk.variables()[name] = srhd::script::Value{};
    }
    talk.variables()["pl"] = srhd::script::Value::from_dword(player);
    talk.run();
    log_printf("talk partners: type %d wealth %d partners %d talk %d",
               talk.variable("tt").as_int(), talk.variable("w").as_int(),
               talk.variable("n").as_int(),
               talk.variable("ts").as_dword() == ally ? 1 : 0);
  }

  // D47: GameDateTxtByTurn formats the game calendar.
  log_message("running game date");
  {
    srhd::game::script_fun::ScriptFunState date_state;
    const auto date_builtins =
        srhd::game::script_fun::make_script_fun_builtins(date_state);
    srhd::script::Program dates("d = GameDateTxtByTurn(1000);\n", date_builtins);
    dates.variables()["d"] = srhd::script::Value{};
    dates.run();
    log_printf("game date: %s", dates.variable("d").as_string().c_str());
  }

  // D48: StartTextQuest queue and StateIs.
  log_message("running text quest and state");
  {
    srhd::game::script_fun::ScriptFunState tq_state;
    const std::uint32_t player = tq_state.AddShip(u"TQPlayer");
    tq_state.player_ship = player;
    tq_state.ShipFor(player)->script_state_name = u"MS_Begin_StarMap";
    const auto tq_builtins =
        srhd::game::script_fun::make_script_fun_builtins(tq_state);
    srhd::script::Program tq(
        "StartTextQuest('Prison');\n"
        "q = StartTextQuest();\n"
        "s = StateIs(pl, 'MS_Begin_StarMap');\n",
        tq_builtins);
    for (const char* name : {"q", "s", "pl"}) {
      tq.variables()[name] = srhd::script::Value{};
    }
    tq.variables()["pl"] = srhd::script::Value::from_dword(player);
    tq.run();
    log_printf("text quest: count %d state %d", tq.variable("q").as_int(),
               tq.variable("s").as_int());
  }

  // D49: BuildListOfQuestPossibleLocations over host-seeded constellations.
  log_message("running quest locations");
  {
    srhd::game::script_fun::ScriptFunState ql_state;
    const std::uint32_t origin = ql_state.AddStar(u"QLOrigin", 0, 0);
    const std::uint32_t c1 = ql_state.AddStar(u"QLC1", 10, 0);
    const std::uint32_t c2 = ql_state.AddStar(u"QLC2", 20, 0);
    ql_state.stars[1].control_faction =
        srhd::game::script_fun::k_star_faction_coalition;
    ql_state.stars[2].control_faction =
        srhd::game::script_fun::k_star_faction_coalition;
    const std::uint32_t con_a = ql_state.AddConstellation(u"QCA");
    const std::uint32_t con_b = ql_state.AddConstellation(u"QCB");
    ql_state.AssignStarToConstellation(con_a, c1);
    ql_state.AssignStarToConstellation(con_b, c2);
    ql_state.ConstellationFor(con_a)->visible = true;
    ql_state.ConstellationFor(con_b)->visible = true;
    const auto ql_builtins =
        srhd::game::script_fun::make_script_fun_builtins(ql_state);
    srhd::script::Program ql(
        "list = newarray();\n"
        "n = BuildListOfQuestPossibleLocations(list, s0, 0, 100);\n"
        "first = list[0];\n",
        ql_builtins);
    for (const char* name : {"list", "n", "first", "s0"}) {
      ql.variables()[name] = srhd::script::Value{};
    }
    ql.variables()["s0"] = srhd::script::Value::from_dword(origin);
    ql.run();
    log_printf("quest locations: count %d first %d", ql.variable("n").as_int(),
               ql.variable("first").as_dword() == c1 ? 1 : 0);
  }

  // D51: hull fragility over the tables loaded from Lang.dat.
  log_message("running hull fragility");
  {
    srhd::game::script_fun::ScriptFunState frag_state;
    frag_state.hull_fragility_tables = hull_tables;
    const std::uint32_t hull = frag_state.AddItemObject(
        srhd::game::script_fun::ScriptItemClass::kHull,
        static_cast<std::uint32_t>(srhd::game::script_fun::k_item_type_hull));
    frag_state.ItemObjectFor(hull)->hull_type = 1;
    frag_state.ItemObjectFor(hull)->level = 1;
    frag_state.ItemObjectFor(hull)->owner = 1;
    const auto frag_builtins =
        srhd::game::script_fun::make_script_fun_builtins(frag_state);
    srhd::script::Program frag("f = HullDamageSuspectibility(hull, 0);\n",
                               frag_builtins);
    frag.variables()["f"] = srhd::script::Value{};
    frag.variables()["hull"] = srhd::script::Value::from_dword(hull);
    frag.run();
    log_printf("hull fragility: suspect %d loaded %d",
               frag.variable("f").as_int(), hull_tables.has_value() ? 1 : 0);
  }

  // D52: achievements (inert), TalkByAI and the small ship accessors.
  log_message("running achievements and misc");
  {
    srhd::game::script_fun::ScriptFunState misc_state;
    const std::uint32_t player = misc_state.AddShip(u"MiscPlayer");
    misc_state.player_ship = player;
    misc_state.ShipFor(player)->home_planet = 7;
    misc_state.ShipFor(player)->group = 1;
    misc_state.ShipFor(player)->in_script = true;
    const auto misc_builtins =
        srhd::game::script_fun::make_script_fun_builtins(misc_state);
    srhd::script::Program misc(
        "GetAchievementHULL();\n"
        "a = TalkByAI();\n"
        "hp = GetShipHomePlanet(pl);\n"
        "g = ShipGroup(pl);\n"
        "ins = ShipInCurScript(pl);\n",
        misc_builtins);
    for (const char* name : {"a", "hp", "g", "ins", "pl"}) {
      misc.variables()[name] = srhd::script::Value{};
    }
    misc.variables()["pl"] = srhd::script::Value::from_dword(player);
    misc.run();
    log_printf("misc: talk %d home %d group %d inscript %d",
               misc.variable("a").as_int(), misc.variable("hp").as_dword(),
               misc.variable("g").as_int(), misc.variable("ins").as_int());
  }

  // D53: advance_ship_orders steps a move to arrival and OrderJumpHole wires a
  // hole jump.
  log_message("running order advance");
  {
    using srhd::game::script_fun::k_order_move;
    srhd::game::script_fun::ScriptFunState advance_state;
    const std::uint32_t player = advance_state.AddShip(u"AdvPlayer");
    advance_state.player_ship = player;
    auto* ship = advance_state.ShipFor(player);
    ship->x = 0;
    ship->y = 0;
    ship->speed = 10;
    ship->order = k_order_move;
    ship->order_destination_x = 30;
    ship->order_destination_y = 0;
    for (int step = 0; step < 3; ++step) {
      advance_state.advance_ship_orders();
    }
    const int moved_x = ship->x;
    const int cleared = ship->order == 0 ? 1 : 0;
    const std::uint32_t star = advance_state.AddStar(u"AdvStar", 0, 0);
    const std::uint32_t hole = advance_state.AddHole(star, 0);
    advance_state.HoleFor(hole)->position1_x = 40.0f;
    ship->star = static_cast<std::int32_t>(star);
    ship->speed = 10;
    const auto advance_builtins =
        srhd::game::script_fun::make_script_fun_builtins(advance_state);
    srhd::script::Program jump("OrderJumpHole(pl, h);\n", advance_builtins);
    jump.variables()["pl"] = srhd::script::Value::from_dword(player);
    jump.variables()["h"] = srhd::script::Value::from_dword(hole);
    jump.run();
    log_printf("order advance: x %d cleared %d jump %d data %d", moved_x, cleared,
               ship->order, ship->order_data);
  }

  log_message("running game script");
  {
    srhd::game::runtime::GalaxyRuntime runtime;
    runtime.galaxy.generation_seed = 12345;
    runtime.galaxy.random_state = 6789;
    runtime.galaxy.current_turn = 10;
    runtime.galaxy.star_count = 2;
    runtime.galaxy.war_delta_win = {1, 2, 3};
    runtime.sync_from_galaxy();

    srhd::game::script_host::ScriptHost host(runtime);
    host.run(R"code(
      function AdvanceTurns(limit) {
        int total = 0;
        for (int i = 0; i < limit; i = i + 1) {
          total = total + GetTurn() + 1;
        }
        result = total;
      }
      SetTurn(AdvanceTurns(3));
      SetWarDelta(0, 5);
      SetWarDelta(1, -2);
      SetWarDelta(2, 7);
      SetRandomState(123456);
    )code");

    const std::uint64_t hash_before = runtime.state_hash();
    const auto saved = runtime.save();
    runtime.load(saved);
    const std::uint64_t hash_after = runtime.state_hash();

    log_printf("script: turn %d war %d %d %d seed %u stars %u "
               "hash %u_%u roundtrip %d",
               runtime.galaxy.current_turn,
               runtime.galaxy.war_delta_win[0],
               runtime.galaxy.war_delta_win[1],
               runtime.galaxy.war_delta_win[2],
               runtime.galaxy.random_state,
               runtime.galaxy.star_count,
               static_cast<unsigned int>(hash_before >> 32),
               static_cast<unsigned int>(hash_before & 0xffffffffu),
               hash_before == hash_after ? 1 : 0);

    log_message("loading script definition");
    {
      const srhd::PackageReader scripts(data_root + "/DATA/scripts.pkg");
      const auto scr_bytes = scripts.read_file("DATA/Script/MS_PB.scr");
      const auto definition = srhd::game::script::LoadScriptDefinition(scr_bytes);
      log_printf("script definition: version %u vars %u stars %u places %u "
                 "items %u groups %u relations %u states %u dialogs %u "
                 "messages %u answers %u init_code %u turn_code %u",
                 definition.version,
                 static_cast<unsigned int>(definition.local_variables.size()),
                 static_cast<unsigned int>(definition.stars.size()),
                 static_cast<unsigned int>(definition.places.size()),
                 static_cast<unsigned int>(definition.items.size()),
                 static_cast<unsigned int>(definition.groups.size()),
                 static_cast<unsigned int>(definition.group_relations.size()),
                 static_cast<unsigned int>(definition.states.size()),
                 static_cast<unsigned int>(definition.dialogs.size()),
                 static_cast<unsigned int>(definition.dialog_messages.size()),
                 static_cast<unsigned int>(definition.dialog_answers.size()),
                 definition.init_code.empty() ? 0u : 1u,
                 definition.turn_code.empty() ? 0u : 1u);
    }

    log_message("running script engine");
    {
      // D8b: the script engine runs the turn code of a container and keeps
      // the scope of the script between the turns.
      const srhd::PackageReader scripts(data_root + "/DATA/scripts.pkg");
      srhd::game::script_engine::ScriptEngine engine;
      std::size_t started = 0;
      std::size_t ran = 0;
      for (const char* file : {"MS_PB.scr", "MS_Begin.scr"}) {
        const auto definition = srhd::game::script::LoadScriptDefinition(
            scripts.read_file("DATA/Script/" + std::string(file)));
        const std::size_t index = engine.start_script(
            definition, srhd::game::script_fun::ToUtf16(file));
        // A script without ships is dropped at the end of the turn, so the
        // slice binds one to keep the script in the list.
        engine.scripts()[index].ships.push_back(1);
        ++started;
      }
      ran = engine.run_turn_codes();
      log_printf("script engine: started %u ran %u left %u shared %u",
                 static_cast<unsigned int>(started),
                 static_cast<unsigned int>(ran),
                 static_cast<unsigned int>(engine.scripts().size()),
                 static_cast<unsigned int>(engine.state().shared_variables.size()));
    }

    log_message("scanning script containers");
    {
      const srhd::PackageReader scripts(data_root + "/DATA/scripts.pkg");
      const srhd::PackageEntry* directory = scripts.find_entry("DATA/Script");
      std::vector<const srhd::PackageEntry*> files;
      if (directory != nullptr) {
        for (const auto& entry : directory->children) {
          if (!entry.is_directory()) {
            files.push_back(&entry);
          }
        }
      }
      std::sort(files.begin(), files.end(),
                [](const srhd::PackageEntry* left,
                   const srhd::PackageEntry* right) {
                  return left->name < right->name;
                });

      std::size_t ok = 0;
      std::size_t failed = 0;
      std::size_t totals[9] = {};
      std::size_t code_bytes = 0;
      for (const auto* file : files) {
        try {
          const auto bytes = scripts.read_file("DATA/Script/" + file->name);
          const auto definition =
              srhd::game::script::LoadScriptDefinition(bytes);
          sample_memory(file->name.c_str());
          ++ok;
          totals[0] += definition.local_variables.size();
          totals[1] += definition.stars.size();
          totals[2] += definition.places.size();
          totals[3] += definition.items.size();
          totals[4] += definition.groups.size();
          totals[5] += definition.states.size();
          totals[6] += definition.dialogs.size();
          totals[7] += definition.dialog_messages.size();
          totals[8] += definition.dialog_answers.size();
          code_bytes += definition.init_code.size() + definition.turn_code.size();
          for (const auto& state : definition.states) {
            code_bytes += state.entry_code.size() + state.state_code.size();
          }
          for (const auto& dialog : definition.dialogs) {
            code_bytes += dialog.code.size();
          }
          for (const auto& message : definition.dialog_messages) {
            code_bytes += message.code.size();
          }
          for (const auto& answer : definition.dialog_answers) {
            code_bytes += answer.answer_code.size() + answer.action_code.size();
          }
          log_printf("script container: %s version %u vars %u stars %u "
                     "places %u items %u groups %u states %u dialogs %u "
                     "messages %u answers %u",
                     file->name.c_str(), definition.version,
                     static_cast<unsigned int>(definition.local_variables.size()),
                     static_cast<unsigned int>(definition.stars.size()),
                     static_cast<unsigned int>(definition.places.size()),
                     static_cast<unsigned int>(definition.items.size()),
                     static_cast<unsigned int>(definition.groups.size()),
                     static_cast<unsigned int>(definition.states.size()),
                     static_cast<unsigned int>(definition.dialogs.size()),
                     static_cast<unsigned int>(definition.dialog_messages.size()),
                     static_cast<unsigned int>(definition.dialog_answers.size()));
        } catch (const srhd::game::script::ScrError& error) {
          ++failed;
          log_printf("script container failed: %s %s", file->name.c_str(),
                     error.what());
        }
      }

      log_printf("script containers: files %u ok %u failed %u vars %u "
                 "stars %u places %u items %u groups %u states %u dialogs %u "
                 "messages %u answers %u code_bytes %u",
                 static_cast<unsigned int>(files.size()),
                 static_cast<unsigned int>(ok),
                 static_cast<unsigned int>(failed),
                 static_cast<unsigned int>(totals[0]),
                 static_cast<unsigned int>(totals[1]),
                 static_cast<unsigned int>(totals[2]),
                 static_cast<unsigned int>(totals[3]),
                 static_cast<unsigned int>(totals[4]),
                 static_cast<unsigned int>(totals[5]),
                 static_cast<unsigned int>(totals[6]),
                 static_cast<unsigned int>(totals[7]),
                 static_cast<unsigned int>(totals[8]),
                 static_cast<unsigned int>(code_bytes));
    }

    sample_memory("containers_scanned");
    log_message("running mission scripts");
    {
      const srhd::PackageReader scripts(data_root + "/DATA/scripts.pkg");
      const srhd::PackageEntry* directory = scripts.find_entry("DATA/Script");
      std::vector<std::string> missions;
      if (directory != nullptr) {
        for (const auto& entry : directory->children) {
          if (!entry.is_directory() && entry.name.compare(0, 3, "MS_") == 0) {
            missions.push_back(entry.name);
          }
        }
      }
      std::sort(missions.begin(), missions.end());

      MissionRunStats totals;
      std::size_t failed = 0;
      for (const auto& name : missions) {
        MissionRunStats stats;
        try {
          run_container_scripts(scripts, name,
                                runtime.turn_state.current_turn, micro_modules,
                                weapon_infos, stats);
        } catch (const srhd::script::ScriptError& error) {
          ++failed;
          log_printf("mission script failed: %s %s", name.c_str(),
                     error.what());
          continue;
        } catch (const srhd::game::script::ScrError& error) {
          ++failed;
          log_printf("mission script failed: %s %s", name.c_str(),
                     error.what());
          continue;
        }
        totals.stars += stats.stars;
        totals.states_total += stats.states_total;
        totals.states_executed += stats.states_executed;
        totals.codes_total += stats.codes_total;
        totals.codes_executed += stats.codes_executed;
        totals.tips += stats.tips;
        totals.sounds += stats.sounds;
        totals.dialog += stats.dialog;
        totals.calls += stats.calls;
        log_printf("mission script: %s ships %u stars %u states %u/%u "
                   "codes %u/%u tips %u sounds %u dialog %u calls %u",
                   name.c_str(),
                   static_cast<unsigned int>(stats.ships),
                   static_cast<unsigned int>(stats.stars),
                   static_cast<unsigned int>(stats.states_executed),
                   static_cast<unsigned int>(stats.states_total),
                   static_cast<unsigned int>(stats.codes_executed),
                   static_cast<unsigned int>(stats.codes_total),
                   static_cast<unsigned int>(stats.tips),
                   static_cast<unsigned int>(stats.sounds),
                   static_cast<unsigned int>(stats.dialog),
                   static_cast<unsigned int>(stats.calls));
      }

      log_printf("mission scripts: files %u ok %u failed %u stars %u "
                 "states %u/%u codes %u/%u tips %u sounds %u dialog %u "
                 "calls %u",
                 static_cast<unsigned int>(missions.size()),
                 static_cast<unsigned int>(missions.size() - failed),
                 static_cast<unsigned int>(failed),
                 static_cast<unsigned int>(totals.stars),
                 static_cast<unsigned int>(totals.states_executed),
                 static_cast<unsigned int>(totals.states_total),
                 static_cast<unsigned int>(totals.codes_executed),
                 static_cast<unsigned int>(totals.codes_total),
                 static_cast<unsigned int>(totals.tips),
                 static_cast<unsigned int>(totals.sounds),
                 static_cast<unsigned int>(totals.dialog),
                 static_cast<unsigned int>(totals.calls));
    }
  }

    sample_memory("missions_complete");
    srhd::render::GxmRenderer renderer;
    sample_memory("renderer_ready");

    // U1/U3: compose a 960x544 frame on the CPU with HUD panels and bitmap text.
    srhd::ui::HudModel hud;
    hud.turn = 33;
    hud.money = 12345;
    hud.stars = 73;
    hud.alert = true;
    const srhd::ui::Overlay overlay = srhd::ui::build_hud(hud);
    log_message("building hud overlay");
    log_printf("ui overlay: panels %u",
               static_cast<unsigned int>(overlay.panels.size()));

    // U4: build inventory/shop/map screens from a small script galaxy.
    srhd::game::script_fun::ScriptFunState ui_state;
    if (equipment_config.has_value()) {
      ui_state.equipment = *equipment_config;
    }
    ui_state.weapon_templates = weapon_infos;
    const std::uint32_t ui_star_a = ui_state.AddStar(u"Alpha", 10, 20);
    ui_state.AddStar(u"Beta", 40, 55);
    ui_state.AddStar(u"Gamma", 90, 30);
    const std::uint32_t ui_planet = ui_state.AddPlanet(u"Shop");
    srhd::game::script_fun::PlanetInfo* ui_info =
        ui_state.PlanetFor(ui_planet);
    ui_info->star = static_cast<std::int32_t>(ui_star_a);
    ui_info->owner = srhd::game::script_fun::k_owner_human;
    ui_info->race = 2;
    ui_info->random_state = 424242;
    ui_info->invention_levels.fill(3);
    ui_state.generate_equipment_shop(*ui_info);
    const std::uint32_t ui_ship_handle = ui_state.AddShip(u"Player");
    srhd::game::script_fun::ShipInfo* ui_ship =
        ui_state.ShipFor(ui_ship_handle);
    ui_ship->slot_counts = ui_state.equipment.k_default_hull_slot_counts;
    ui_ship->money = 100000;
    ui_state.buy_equipment_at_planet(*ui_ship, *ui_info);

    const auto item_label = [](const srhd::game::script_fun::ScriptItemObject& item) {
      const char* name = "ITEM";
      switch (static_cast<std::int32_t>(item.item_type)) {
        case srhd::game::script_fun::k_item_type_hull: name = "HULL"; break;
        case srhd::game::script_fun::k_item_type_fuel_tanks: name = "FUEL"; break;
        case srhd::game::script_fun::k_item_type_engine: name = "ENGINE"; break;
        case srhd::game::script_fun::k_item_type_radar: name = "RADAR"; break;
        case srhd::game::script_fun::k_item_type_scaner: name = "SCANER"; break;
        case srhd::game::script_fun::k_item_type_repair_robot: name = "REPAIR"; break;
        case srhd::game::script_fun::k_item_type_cargo_hook: name = "HOOK"; break;
        case srhd::game::script_fun::k_item_type_def_generator: name = "DEF"; break;
        default: name = "WEAPON"; break;
      }
      return std::string(name) + " " + std::to_string(item.weight) + " C" +
             std::to_string(item.cost);
    };
    std::vector<std::string> inventory_rows;
    std::vector<std::uint32_t> inventory_handles;
    for (const std::uint32_t handle : ui_ship->inventory) {
      if (const auto* item = ui_state.ItemObjectFor(handle)) {
        inventory_rows.push_back(item_label(*item));
        inventory_handles.push_back(handle);
      }
    }
    std::vector<std::string> shop_rows;
    std::vector<std::uint32_t> shop_handles;
    for (const std::uint32_t handle : ui_info->equipment_shop) {
      if (const auto* item = ui_state.ItemObjectFor(handle)) {
        shop_rows.push_back(item_label(*item));
        shop_handles.push_back(handle);
      }
    }
    std::vector<std::string> map_rows;
    for (const auto& star : ui_state.stars) {
      map_rows.push_back("STAR " + std::to_string(star.id) + " " +
                         std::to_string(star.x) + "," +
                         std::to_string(star.y));
    }
    std::vector<srhd::ui::Screen> screens{
        srhd::ui::make_list_screen("INVENTORY", inventory_rows),
        srhd::ui::make_list_screen("SHOP", shop_rows),
        srhd::ui::make_list_screen("MAP", map_rows),
    };
    srhd::resources::ConfigTree layout_tree;
    layout_tree.parse_text(
        "Layout {\n"
        "  Badge {\n"
        "    X = 760\n"
        "    Y = 56\n"
        "    W = 180\n"
        "    H = 40\n"
        "    Color = 32,52,72\n"
        "  }\n"
        "  Ready {\n"
        "    Text = READY\n"
        "    X = 772\n"
        "    Y = 66\n"
        "    Color = 255,240,140\n"
        "  }\n"
        "}\n");
    const srhd::ui::Layout layout = srhd::ui::load_layout(layout_tree);
    log_printf("ui layout: elements %u",
               static_cast<unsigned int>(layout.elements.size()));

    std::vector<srhd::slice::Image> screen_bases;
    for (std::size_t index = 0; index < 3; ++index) {
      srhd::slice::Image base = srhd::ui::compose_screen(image);
      srhd::ui::draw_overlay(base, overlay);
      const srhd::ui::Color white{255, 255, 255, 255};
      srhd::ui::draw_text(base, "TURN 33  CR 12345  STARS 73", 16, 12, 2,
                          white);
      srhd::ui::draw_layout(base, layout);
      if (main_layout.has_value()) {
        srhd::ui::draw_layout(base, *main_layout);
      }
      screen_bases.push_back(std::move(base));
    }
    std::size_t ui_screen = 0;
    int ui_selected = 0;
    const auto render_screen = [&](std::size_t index, int selected, int cx,
                                   int cy, int hover) {
      srhd::slice::Image frame = screen_bases[index];
      srhd::ui::draw_screen(frame, screens[index], selected, 16, 84);
      if (hover >= 0 && main_layout.has_value() &&
          static_cast<std::size_t>(hover) < main_layout->elements.size()) {
        const srhd::ui::LayoutElement& element =
            main_layout->elements[static_cast<std::size_t>(hover)];
        srhd::ui::fill_rect(frame, element.x + element.w / 2 - 3,
                            element.y + element.h / 2 - 3, 6, 6,
                            srhd::ui::Color{255, 220, 80, 255});
      }
      srhd::ui::fill_rect(frame, cx - 2, cy - 2, 4, 4,
                          srhd::ui::Color{255, 255, 255, 255});
      const srhd::slice::TextureHandle handle = renderer.upload(frame);
      if (handle == srhd::slice::kInvalidTexture) {
        throw std::runtime_error("texture upload failed");
      }
      return handle;
    };
    int cursor_x = 480;
    int cursor_y = 272;
    int hovered = main_layout.has_value()
                      ? srhd::ui::hit_test(*main_layout, cursor_x, cursor_y)
                      : -1;
    srhd::slice::TextureHandle ui_texture =
        render_screen(0, 0, cursor_x, cursor_y, hovered);
    const unsigned int inventory_count =
        static_cast<unsigned int>(screens[0].rows.size());
    const unsigned int shop_count =
        static_cast<unsigned int>(screens[1].rows.size());
    const unsigned int map_count =
        static_cast<unsigned int>(screens[2].rows.size());
    log_printf("ui screens: 3 inventory %u shop %u map %u", inventory_count,
               shop_count, map_count);
    {
      srhd::ui::input::ScreenRegistry ui_registry;
      using srhd::ui::input::GameScreenId;
      ui_registry.register_screen(GameScreenId::kHangar);
      ui_registry.register_screen(GameScreenId::kEquipmentShop);
      ui_registry.register_screen(GameScreenId::kStarMap);
      srhd::ui::input::ScreenState loop_state;
      loop_state.requested = GameScreenId::kHangar;
      const auto visits = srhd::ui::input::run_main_screen_state_loop(
          ui_registry, loop_state,
          [](srhd::ui::input::ScreenLoop& loop,
             srhd::ui::input::ScreenState& current) {
            using srhd::ui::input::GameScreenId;
            switch (loop.id) {
              case GameScreenId::kHangar:
                current.requested = GameScreenId::kEquipmentShop;
                break;
              case GameScreenId::kEquipmentShop:
                current.requested = GameScreenId::kStarMap;
                break;
              default:
                current.exit_screen_loop = true;
                break;
            }
          });
      log_printf("ui loop: visits %u",
                 static_cast<unsigned int>(visits.size()));
    }
    // U14: a real GI image from the bundled mainmenu package.
    srhd::slice::TextureHandle art_texture = srhd::slice::kInvalidTexture;
    int art_w = 0;
    int art_h = 0;
    try {
      srhd::PackageReader art_package(data_root + "/DATA/mainmenu.pkg");
      const auto art_bytes =
          art_package.read_file("DATA/FormMain3/2Ship1.gi");
      const auto art_image = srhd::assets::decode_gi(art_bytes);
      art_w = static_cast<int>(art_image.width);
      art_h = static_cast<int>(art_image.height);
      art_texture = renderer.upload(art_image);
    } catch (const std::exception& error) {
      log_printf("ui art failed: %s", error.what());
    }
    log_printf("ui art: %d x %d", art_w, art_h);

    // U15: real HUD button art from the bundled english.pkg (FormMain2/3...).
    struct ButtonArt {
      srhd::slice::TextureHandle texture = srhd::slice::kInvalidTexture;
      float x = 0.0f;
      float y = 0.0f;
      float w = 0.0f;
      float h = 0.0f;
    };
    std::vector<ButtonArt> button_art;
    if (main_layout.has_value()) {
      try {
        srhd::PackageReader art_package(data_root + "/DATA/english.pkg");
        for (const srhd::ui::LayoutElement& element : main_layout->elements) {
          if (element.image.empty()) {
            continue;
          }
          const std::string path = srhd::ui::bm_to_package_path(element.image);
          if (path.empty()) {
            continue;
          }
          try {
            std::vector<std::uint8_t> bytes;
            try {
              bytes = art_package.read_file(path);
            } catch (const std::exception&) {
              bytes = read_loose_file(data_root + "/" + path);
            }
            if (bytes.empty()) {
              // Some Bm names omit the "2" prefix of the file (e.g.
              // Bm.FormMods.ModsN -> DATA/FormMods/2ModsN.gi).
              const std::size_t slash = path.find_last_of('/');
              if (slash != std::string::npos) {
                std::string alternate = path;
                alternate.insert(slash + 1, "2");
                try {
                  bytes = art_package.read_file(alternate);
                } catch (const std::exception&) {
                  bytes = read_loose_file(data_root + "/" + alternate);
                }
              }
            }
            if (bytes.empty()) {
              continue;
            }
            const auto button_image = srhd::assets::decode_gi(bytes);
            const auto texture = renderer.upload(button_image);
            if (texture != srhd::slice::kInvalidTexture) {
              button_art.push_back(ButtonArt{texture,
                                             static_cast<float>(element.x),
                                             static_cast<float>(element.y),
                                             static_cast<float>(element.w),
                                             static_cast<float>(element.h)});
            }
          } catch (const std::exception&) {
            // One missing entry does not stop the other buttons loading.
          }
        }
      } catch (const std::exception&) {
        // A missing package leaves the control rectangles in place.
      }
    }
    log_printf("ui button art: %u",
               static_cast<unsigned int>(button_art.size()));

    // A1: load and parse an arcade map from DATA/arcade.pkg.
    try {
      srhd::PackageReader arcade_package(data_root + "/DATA/arcade.pkg");
      const auto map_bytes =
          arcade_package.read_file("DATA/ABMap/2Stars.map");
      srhd::game::arcade::ArcadeMap arcade_map;
      if (srhd::game::arcade::parse_arcade_map(map_bytes, arcade_map)) {
        log_printf(
            "arcade map: version %u points %u lines %u zones %u links %u "
            "polys %u",
            static_cast<unsigned int>(arcade_map.version),
            static_cast<unsigned int>(arcade_map.points.size()),
            static_cast<unsigned int>(arcade_map.lines.size()),
            static_cast<unsigned int>(arcade_map.zones.size()),
            static_cast<unsigned int>(arcade_map.zone_links.size()),
            static_cast<unsigned int>(arcade_map.polygons.size()));
        // A4: perspective projection of the arcade sphere (ab_Global).
        srhd::slice::Image& map_base = screen_bases[2];
        const auto& colors = arcade_map.color_buffer;
        const double radius = arcade_map.sphere_radius > 0.0f
                                  ? static_cast<double>(arcade_map.sphere_radius)
                                  : 1000.0;
        const double camera_distance = radius + 1300.0;
        const double near_depth = camera_distance - radius - 100.0;
        const double far_depth = camera_distance + radius + 100.0;
        const double cot_fov = 1.0 / std::tan(88.0 * 3.14159265358979323846 / 360.0);
        const double projection_scale = 960.0;
        const auto project = [&](const srhd::game::arcade::ArcadePoint& point,
                                 int& x, int& y) {
          const double lon = point.longitude * 3.14159265358979323846 / 180.0;
          const double polar =
              point.polar_angle * 3.14159265358979323846 / 180.0;
          const double sin_polar = std::sin(polar);
          const double wx = radius * std::sin(lon) * sin_polar;
          const double wy = -radius * std::cos(polar);
          const double wz = -radius * std::cos(lon) * sin_polar;
          if (wz >= 0.0) {
            return false;  // back hemisphere
          }
          const double zv = camera_distance + wz;
          if (zv <= near_depth || zv > far_depth) {
            return false;
          }
          const double px = projection_scale * cot_fov * wx / zv;
          const double py = projection_scale * cot_fov * wy / zv;
          x = static_cast<int>(std::lround(480.0 + px));
          y = static_cast<int>(std::lround(272.0 - py));
          return true;
        };
        const auto draw_line = [&](int x1, int y1, int x2, int y2,
                                   const srhd::ui::Color& color) {
          int dx = x2 > x1 ? x2 - x1 : x1 - x2;
          int sx = x1 < x2 ? 1 : -1;
          int dy = y2 > y1 ? y1 - y2 : y2 - y1;
          const int sy = y1 < y2 ? 1 : -1;
          int err = dx + dy;
          while (true) {
            srhd::ui::fill_rect(map_base, x1, y1, 1, 1, color);
            if (x1 == x2 && y1 == y2) {
              break;
            }
            const int e2 = 2 * err;
            if (e2 >= dy) {
              err += dy;
              x1 += sx;
            }
            if (e2 <= dx) {
              err += dx;
              y1 += sy;
            }
          }
        };
        const auto color_at = [&](std::int32_t offset) {
          srhd::ui::Color color{200, 220, 120, 255};
          if (offset >= 0 &&
              static_cast<std::size_t>(offset) + 4 <= colors.size()) {
            const std::size_t at = static_cast<std::size_t>(offset);
            color = srhd::ui::Color{colors[at], colors[at + 1], colors[at + 2],
                                    colors[at + 3]};
          }
          return color;
        };

        int arcade_polys = 0;
        for (const srhd::game::arcade::ArcadePolygon& polygon :
             arcade_map.polygons) {
          int xs[3];
          int ys[3];
          bool visible = true;
          for (std::size_t corner = 0; corner < 3; ++corner) {
            if (!project(
                    arcade_map.points[static_cast<std::size_t>(
                        polygon.points[corner])],
                    xs[corner], ys[corner])) {
              visible = false;
              break;
            }
          }
          if (!visible) {
            continue;
          }
          const srhd::ui::Color color = color_at(polygon.color_offsets[0]);
          draw_line(xs[0], ys[0], xs[1], ys[1], color);
          draw_line(xs[1], ys[1], xs[2], ys[2], color);
          draw_line(xs[2], ys[2], xs[0], ys[0], color);
          ++arcade_polys;
        }

        int arcade_lines = 0;
        for (const srhd::game::arcade::ArcadeLine& line : arcade_map.lines) {
          if (!line.visible) {
            continue;
          }
          int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
          if (!project(arcade_map.points[static_cast<std::size_t>(line.first)],
                       x1, y1) ||
              !project(arcade_map.points[static_cast<std::size_t>(line.last)],
                       x2, y2)) {
            continue;
          }
          draw_line(x1, y1, x2, y2, color_at(line.first_color));
          ++arcade_lines;
        }
        log_printf("arcade render: lines %d polys %d", arcade_lines,
                   arcade_polys);

        // A9b49: one HSAI asset and LRU frame cache shared by all ships.
        std::vector<std::uint8_t> arcade_ship_bytes;
        std::vector<std::uint8_t> arcade_enemy_bytes;
        std::vector<std::uint8_t> arcade_ruins_bytes;
        auto read_sheet = [&](const char* name) {
          std::ifstream file(data_root + "/DATA/Ship/" + name,
                             std::ios::binary);
          return std::vector<std::uint8_t>(
              std::istreambuf_iterator<char>(file),
              std::istreambuf_iterator<char>());
        };
        arcade_ship_bytes = read_sheet("x0.hai");
        arcade_enemy_bytes = read_sheet("x1.hai");
        arcade_ruins_bytes = read_sheet("x2.hai");
        srhd::game::arcade::HsaiFile arcade_ship_file;
        srhd::game::arcade::HsaiFile arcade_enemy_file;
        srhd::game::arcade::HsaiFile arcade_ruins_file;
        srhd::game::arcade::HsaiFrameCache arcade_ship_cache;
        const bool arcade_ship_ok =
            srhd::game::arcade::parse_hsai(arcade_ship_bytes, arcade_ship_file);
        const bool arcade_enemy_ok =
            srhd::game::arcade::parse_hsai(arcade_enemy_bytes,
                                           arcade_enemy_file);
        const bool arcade_ruins_ok =
            srhd::game::arcade::parse_hsai(arcade_ruins_bytes,
                                           arcade_ruins_file);
        if (arcade_ship_ok || arcade_enemy_ok || arcade_ruins_ok) {
          arcade_ship_cache.set_loader(
              [&](const std::string& key, int index,
                  srhd::slice::Image& out) {
                if (key == "x1.hai") {
                  return arcade_enemy_ok &&
                         srhd::game::arcade::decode_hsai_frame(
                             arcade_enemy_bytes, arcade_enemy_file, index, out);
                }
                if (key == "x2.hai") {
                  return arcade_ruins_ok &&
                         srhd::game::arcade::decode_hsai_frame(
                             arcade_ruins_bytes, arcade_ruins_file, index, out);
                }
                return arcade_ship_ok &&
                       srhd::game::arcade::decode_hsai_frame(
                           arcade_ship_bytes, arcade_ship_file, index, out);
              });
        }
        {
          srhd::slice::Image enemy_frame;
          if (arcade_enemy_ok &&
              arcade_ship_cache.get("x1.hai", 1, enemy_frame)) {
            log_printf("arcade ship hsai x1: %u x %u", enemy_frame.width,
                       enemy_frame.height);
          } else {
            log_printf("arcade ship hsai x1: none");
          }
          srhd::slice::Image ruins_frame;
          if (arcade_ruins_ok &&
              arcade_ship_cache.get("x2.hai", 1, ruins_frame)) {
            log_printf("arcade ship hsai x2: %u x %u", ruins_frame.width,
                       ruins_frame.height);
          } else {
            log_printf("arcade ship hsai x2: none");
          }
        }

        // A5: spawn a ship from a zone and run a few deterministic ticks.
        srhd::game::arcade::WorldConfig world_config;
        world_config.sphere_radius =
            arcade_map.sphere_radius > 0.0f
                ? static_cast<double>(arcade_map.sphere_radius)
                : 1000.0;
        srhd::game::arcade::World world(world_config);
        srhd::game::arcade::Ship ship;
        ship.is_player = true;
        ship.turn_speed = 3.3;
        ship.max_speed = 11.0;
        for (const auto& zone : arcade_map.zones) {
          if (zone.kind == 1) {
            ship.state.longitude = zone.longitude;
            ship.state.polar = zone.polar_angle;
            break;
          }
        }
        ship.thrust = 2.5;
        srhd::game::arcade::Weapon weapon;
        weapon.ammo = 10;
        weapon.max_ammo = 10;
        weapon.last_fire_tick = -weapon.fire_interval_ticks;
        weapon.projectile_speed = 1.0;
        weapon.turn_speed = 4.0;
        ship.weapons.push_back(weapon);
        ship.gravity_enabled = true;
        ship.zone_damage_enabled = true;
        ship.wall_collision_enabled = true;
        world.set_zones(arcade_map.zones);
        world.set_stop_map(arcade_map.points, arcade_map.lines);
        world.ships().push_back(ship);
        world.fire(0);
        for (int i = 0; i < 10; ++i) {
          world.ships()[0].turn_input = (i < 5) ? 100.0 : -100.0;
          world.step();
        }
        const auto& ticked = world.ships()[0];
        {
          int visual[4] = {0, 0, 0, 0};
          for (const auto& ship : world.ships()) {
            bool attacking = false;
            for (const auto& weapon : ship.weapons) {
              if (weapon.last_fire_tick + 10 >= world.tick()) {
                attacking = true;
              }
            }
            const double speed =
                std::sqrt(ship.velocity_x * ship.velocity_x +
                          ship.velocity_y * ship.velocity_y);
            const auto state = srhd::game::arcade::ship_visual_state(
                ship.alive, attacking, ship.disrupt_until_tick > world.tick(),
                speed);
            ++visual[static_cast<int>(state)];
          }
          log_printf("arcade ship visual: idle %d thrust %d attack %d hit %d",
                     visual[0], visual[1], visual[2], visual[3]);
          srhd::game::arcade::ArcadeCamera sprite_camera;
          sprite_camera.longitude = world.ships()[0].state.longitude;
          sprite_camera.polar = world.ships()[0].state.polar;
          sprite_camera.distance = world_config.sphere_radius + 1300.0;
          int drawn = 0;
          int last_frame = -1;
          int last_rotation = 0;
          int last_scale_percent = 100;
          srhd::game::arcade::SphericalState camera_state;
          camera_state.longitude = sprite_camera.longitude;
          camera_state.polar = sprite_camera.polar;
          srhd::game::arcade::SphericalState screen_up_state = camera_state;
          screen_up_state.polar -= 1.0;
          const double screen_up_bearing =
              srhd::game::arcade::bearing_to(camera_state, screen_up_state);
          if (arcade_ship_ok) {
            for (const auto& ship : world.ships()) {
              bool attacking = false;
              for (const auto& weapon : ship.weapons) {
                if (weapon.last_fire_tick + 10 >= world.tick()) {
                  attacking = true;
                }
              }
              const double speed =
                  std::sqrt(ship.velocity_x * ship.velocity_x +
                            ship.velocity_y * ship.velocity_y);
              const auto state = srhd::game::arcade::ship_visual_state(
                  ship.alive, attacking,
                  ship.disrupt_until_tick > world.tick(), speed);
              last_frame = srhd::game::arcade::ship_sprite_frame(
                  state, world.tick(), 0);
              srhd::slice::Image sprite;
              if (last_frame < 0 ||
                  !arcade_ship_cache.get("x0.hai", last_frame, sprite)) {
                continue;
              }
              double sx = 0.0;
              double sy = 0.0;
              double sprite_depth = 0.0;
              if (srhd::game::arcade::project_point_depth(
                      sprite_camera, ship.state.longitude, ship.state.polar,
                      world_config.sphere_radius, sx, sy, sprite_depth)) {
                const double sprite_scale =
                    srhd::game::arcade::sprite_scale_for_depth(
                        sprite_depth, sprite_camera.distance);
                last_scale_percent =
                    static_cast<int>(std::lround(sprite_scale * 100.0));
                const double travel = srhd::game::arcade::ship_sprite_angle(
                    ship.state.bearing, ship.velocity_x, ship.velocity_y);
                last_rotation = static_cast<int>(std::lround(
                    srhd::game::arcade::relative_sprite_angle(
                        travel, screen_up_bearing))) %
                                360;
                srhd::ui::blit_sprite_rotated(
                    screen_bases[2], sprite,
                    static_cast<int>(std::lround(sx)),
                    static_cast<int>(std::lround(sy)), sprite_scale,
                    static_cast<double>(last_rotation), 1.0);
                ++drawn;
              }
            }
          }
          log_printf("arcade ship sprites: drawn %d frame %d", drawn,
                     last_frame);
          const auto pivot = srhd::game::arcade::centered_sprite(0, 0, 128, 128);
          log_printf("arcade sprite pivot: %d %d", pivot.x, pivot.y);
          log_printf("arcade sprite rotation: %d", last_rotation);
          log_printf("arcade sprite screen up: %d",
                     static_cast<int>(std::lround(screen_up_bearing)) % 360);
          log_printf("arcade sprite scale: %d%%", last_scale_percent);
        }
        log_printf("arcade world: tick %d lon %d polar %d speed %d hp %d shots %u",
                   world.tick(),
                   static_cast<int>(std::lround(ticked.state.longitude)),
                   static_cast<int>(std::lround(ticked.state.polar)),
                   static_cast<int>(std::lround(std::sqrt(
                       ticked.velocity_x * ticked.velocity_x +
                       ticked.velocity_y * ticked.velocity_y))),
                   static_cast<int>(std::lround(ticked.health)),
                   static_cast<unsigned int>(world.projectiles().size()));

        if (!world.ships().empty() && !world.ships()[0].weapons.empty()) {
          const auto& weapon = world.ships()[0].weapons[0];
          const int percent = static_cast<int>(
              srhd::game::arcade::weapon_charge(weapon.ammo,
                                                weapon.max_ammo) *
              100.0);
          log_printf("arcade weapon charge: %d%% ammo %d/%d", percent,
                     weapon.ammo, weapon.max_ammo);
        }
        // A9a: spawn player + three AI and run a short playable loop.
        srhd::game::arcade::World loop_world(world_config);
        loop_world.spawn_demo(arcade_map.zones, 42u);
        if (!loop_world.ships().empty()) {
          loop_world.ships()[0].max_shield = 100.0;
          loop_world.ships()[0].shield = 73.0;
          loop_world.ships()[0].shield_regen = 1.0;
          loop_world.ships()[0].shield_regen_delay = 5;
        }
        for (int i = 0; i < 100; ++i) {
          loop_world.step();
        }
        log_printf("arcade loop: ships %u hostiles %d objective %d hp %d",
                   static_cast<unsigned int>(loop_world.ships().size()),
                   loop_world.hostiles_alive(0),
                   static_cast<int>(loop_world.objective()),
                   static_cast<int>(std::lround(
                       loop_world.ships().empty()
                           ? 0.0
                           : loop_world.ships()[0].health)));
        {
          srhd::game::arcade::World calm_world(world_config);
          srhd::game::arcade::Ship calm;
          calm.alive = true;
          calm.is_player = true;
          calm.team = 0;
          calm.health = 200.0;
          calm.shield = 10.0;
          calm.max_shield = 100.0;
          calm.shield_regen = 5.0;
          calm.shield_regen_out_of_combat_only = true;
          calm_world.ships().push_back(calm);
          calm_world.step();
          calm_world.step();
          log_printf("arcade shield calm: %d",
                     static_cast<int>(std::lround(calm_world.ships()[0].shield)));
        }
        {
          srhd::game::arcade::World zone_world(world_config);
          srhd::game::arcade::ArcadeZone zone;
          zone.longitude = 0.0f;
          zone.polar_angle = 90.0f;
          zone.radius_degrees = 20.0f;
          zone.damage_per_tick = 15;
          zone_world.set_zones({zone});
          srhd::game::arcade::Ship zoned;
          zoned.alive = true;
          zoned.health = 200.0;
          zoned.shield = 40.0;
          zoned.max_shield = 40.0;
          zoned.zone_damage_enabled = true;
          zoned.state.longitude = 0.0;
          zoned.state.polar = 90.0;
          zone_world.ships().push_back(zoned);
          zone_world.step();
          log_printf("arcade shield zone: %d",
                     static_cast<int>(std::lround(
                         zone_world.ships()[0].shield)));
        }
        {
          srhd::game::arcade::World recharge_world(world_config);
          srhd::game::arcade::Ship gunner;
          gunner.alive = true;
          srhd::game::arcade::Weapon gun;
          gun.ammo = 5;
          gun.max_ammo = 10;
          gun.recharge_interval_ticks = 5;
          gun.last_recharge_tick = 0;
          gunner.weapons.push_back(gun);
          recharge_world.ships().push_back(gunner);
          for (int i = 0; i < 6; ++i) {
            recharge_world.step();
          }
          log_printf("arcade ammo recharge: %d",
                     recharge_world.ships()[0].weapons[0].ammo);
        }
        {
          srhd::game::arcade::World calm_ammo_world(world_config);
          srhd::game::arcade::Ship gunner;
          gunner.alive = true;
          gunner.team = 0;
          srhd::game::arcade::Weapon gun;
          gun.ammo = 5;
          gun.max_ammo = 10;
          gun.recharge_interval_ticks = 1;
          gun.recharge_out_of_combat_only = true;
          gunner.weapons.push_back(gun);
          srhd::game::arcade::Ship foe;
          foe.alive = true;
          foe.team = 1;
          foe.health = 50.0;
          calm_ammo_world.ships().push_back(gunner);
          calm_ammo_world.ships().push_back(foe);
          for (int i = 0; i < 3; ++i) {
            calm_ammo_world.step();
          }
          calm_ammo_world.ships()[1].alive = false;
          calm_ammo_world.ships()[1].health = 0.0;
          calm_ammo_world.step();
          log_printf("arcade ammo calm: %d",
                     calm_ammo_world.ships()[0].weapons[0].ammo);
        }
        log_printf("arcade shield sim: %d delay %d",
                   static_cast<int>(std::lround(
                       loop_world.ships().empty()
                           ? 0.0
                           : loop_world.ships()[0].shield)),
                   loop_world.ships().empty()
                       ? 0
                       : loop_world.ships()[0].shield_regen_delay);

        // A9b1: follow camera on the player, ship markers and HUD on the map.
        srhd::game::arcade::ArcadeCamera camera;
        camera.longitude = loop_world.ships()[0].state.longitude;
        camera.polar = loop_world.ships()[0].state.polar;
        camera.distance = world_config.sphere_radius + 1300.0;
        // A9b57: one depth buffer shared by the sprite pass and the map cache.
        std::vector<float> arcade_depth(
            static_cast<std::size_t>(screen_bases[2].width) *
                screen_bases[2].height,
            0.0f);
        // A9b2: reproject the map lines under the follow camera.
        srhd::slice::Image& map_view = screen_bases[2];
        srhd::ui::fill_rect(map_view, 0, 0, 960, 544,
                            srhd::ui::Color{8, 10, 16, 255});
        int camera_lines = 0;
        for (const srhd::game::arcade::ArcadeLine& line : arcade_map.lines) {
          if (!line.visible) {
            continue;
          }
          const auto& pa = arcade_map.points[static_cast<std::size_t>(line.first)];
          const auto& pb = arcade_map.points[static_cast<std::size_t>(line.last)];
          double ax = 0.0, ay = 0.0, bx = 0.0, by = 0.0;
          if (!srhd::game::arcade::project_point(
                  camera, pa.longitude, pa.polar_angle,
                  world_config.sphere_radius, ax, ay) ||
              !srhd::game::arcade::project_point(
                  camera, pb.longitude, pb.polar_angle,
                  world_config.sphere_radius, bx, by)) {
            continue;
          }
          draw_line(static_cast<int>(std::lround(ax)),
                    static_cast<int>(std::lround(ay)),
                    static_cast<int>(std::lround(bx)),
                    static_cast<int>(std::lround(by)),
                    color_at(line.first_color));
          ++camera_lines;
        }
        {
          srhd::game::arcade::SphericalState camera_state;
          camera_state.longitude = camera.longitude;
          camera_state.polar = camera.polar;
          srhd::game::arcade::SphericalState screen_up_state = camera_state;
          screen_up_state.polar -= 1.0;
          const double screen_up =
              srhd::game::arcade::bearing_to(camera_state, screen_up_state);
          int demo_drawn = 0;
          int demo_frame = -1;
          int demo_depth_rejected = 0;
          int demo_depth_tested = 0;
          std::vector<float>& sprite_depth = arcade_depth;
          {
            srhd::slice::Image depth_target;
            depth_target.width = screen_bases[2].width;
            depth_target.height = screen_bases[2].height;
            depth_target.stride_bytes = depth_target.width * 4;
            depth_target.pixels.assign(
                static_cast<std::size_t>(depth_target.width) *
                    depth_target.height * 4,
                0);
            srhd::game::arcade::MapRasterOptions depth_options;
            depth_options.radius = 1000.0;
            depth_options.include_polygons = true;
            depth_options.depth_test = true;
            srhd::game::arcade::MapRasterStats depth_stats;
            srhd::game::arcade::rasterize_map(depth_target, arcade_map, camera,
                                              depth_options, depth_stats,
                                              sprite_depth);
          }
          if (arcade_ship_ok) {
            struct DemoSprite {
              double depth;
              srhd::slice::Image image;
              int x;
              int y;
              double scale;
              double rotation;
              double health;
              double max_health;
              double shield;
              double max_shield;
            };
            std::vector<DemoSprite> sprites;
            for (const auto& ship : loop_world.ships()) {
              bool attacking = false;
              for (const auto& weapon : ship.weapons) {
                if (weapon.last_fire_tick + 10 >= loop_world.tick()) {
                  attacking = true;
                }
              }
              const double speed =
                  std::sqrt(ship.velocity_x * ship.velocity_x +
                            ship.velocity_y * ship.velocity_y);
              const auto state = srhd::game::arcade::ship_visual_state(
                  ship.alive, attacking,
                  ship.disrupt_until_tick > loop_world.tick(), speed);
              demo_frame = srhd::game::arcade::ship_sprite_frame(
                  state, loop_world.tick(), 0);
              DemoSprite sprite;
              if (demo_frame < 0 ||
                  !arcade_ship_cache.get("x0.hai", demo_frame,
                                         sprite.image)) {
                continue;
              }
              double sx = 0.0;
              double sy = 0.0;
              if (!srhd::game::arcade::project_point_depth(
                      camera, ship.state.longitude, ship.state.polar,
                      world_config.sphere_radius, sx, sy, sprite.depth)) {
                continue;
              }
              sprite.x = static_cast<int>(std::lround(sx));
              sprite.y = static_cast<int>(std::lround(sy));
              sprite.scale = srhd::game::arcade::sprite_scale_for_depth(
                  sprite.depth, camera.distance);
              const double travel = srhd::game::arcade::ship_sprite_angle(
                  ship.state.bearing, ship.velocity_x, ship.velocity_y);
              sprite.rotation =
                  srhd::game::arcade::relative_sprite_angle(travel, screen_up);
              sprite.health = ship.health;
              sprite.max_health = ship.max_health;
              sprite.shield = ship.shield;
              sprite.max_shield = ship.max_shield;
              sprites.push_back(sprite);
            }
            std::vector<double> depths;
            depths.reserve(sprites.size());
            for (const auto& sprite : sprites) {
              depths.push_back(sprite.depth);
            }
            const std::vector<int> order =
                srhd::game::arcade::sprite_draw_order(depths);
            for (const int index : order) {
              const DemoSprite& sprite = sprites[static_cast<std::size_t>(index)];
              demo_depth_rejected += srhd::ui::blit_sprite_rotated_depth(
                  screen_bases[2], sprite.image, sprite_depth, sprite.x,
                  sprite.y, sprite.scale, sprite.rotation,
                  1.0 / sprite.depth, 1.0, &demo_depth_tested);
              ++demo_drawn;
            }
            log_printf("arcade sprite order: %d first %d",
                       static_cast<int>(order.size()),
                       order.empty() ? -1 : order.front());
            log_printf("arcade sprite depth: tests %d rejected %d",
                       demo_depth_tested, demo_depth_rejected);
            int hull_bars = 0;
            int hull_bar_width = 0;
            for (const auto& sprite : sprites) {
              const int base_width =
                  std::max(8, static_cast<int>(std::lround(32.0 *
                                                           sprite.scale)));
              const int base_height =
                  std::max(2, static_cast<int>(std::lround(3.0 * sprite.scale)));
              const int bar_width = srhd::game::arcade::health_bar_width(
                  sprite.health, sprite.max_health, base_width);
              const int bar_x = sprite.x - base_width / 2;
              const int bar_y = sprite.y -
                                static_cast<int>(std::lround(12.0 *
                                                             sprite.scale));
              hull_bar_width = base_width;
              srhd::ui::fill_rect(screen_bases[2], bar_x, bar_y, base_width,
                                  base_height,
                                  srhd::ui::Color{40, 40, 40, 255});
              if (bar_width > 0) {
                const srhd::ui::Color color =
                    sprite.health >= sprite.max_health * 0.5
                        ? srhd::ui::Color{80, 220, 80, 255}
                        : srhd::ui::Color{230, 80, 60, 255};
                srhd::ui::fill_rect(screen_bases[2], bar_x, bar_y, bar_width,
                                    base_height, color);
              }
              ++hull_bars;
            }
            log_printf("arcade hull bars: %d width %d", hull_bars,
                       hull_bar_width);
            int shield_bars = 0;
            for (const auto& sprite : sprites) {
              if (sprite.max_shield <= 0.0) {
                continue;
              }
              const int base_width =
                  std::max(8, static_cast<int>(std::lround(32.0 *
                                                           sprite.scale)));
              const int base_height =
                  std::max(1, static_cast<int>(std::lround(2.0 * sprite.scale)));
              const int bar_x = sprite.x - base_width / 2;
              const int bar_y =
                  sprite.y -
                  static_cast<int>(std::lround(12.0 * sprite.scale)) -
                  base_height - 1;
              const int shield_width = srhd::game::arcade::health_bar_width(
                  sprite.shield, sprite.max_shield, base_width);
              srhd::ui::fill_rect(screen_bases[2], bar_x, bar_y, base_width,
                                  base_height,
                                  srhd::ui::Color{30, 30, 60, 255});
              if (shield_width > 0) {
                srhd::ui::fill_rect(screen_bases[2], bar_x, bar_y, shield_width,
                                    base_height,
                                    srhd::ui::Color{80, 180, 240, 255});
              }
              ++shield_bars;
            }
            log_printf("arcade shield bars: %d", shield_bars);
          }
          log_printf("arcade ship sprites demo: drawn %d frame %d", demo_drawn,
                     demo_frame);
          log_printf("arcade ship cache: hits %d misses %d evict %d",
                     arcade_ship_cache.stats().hits,
                     arcade_ship_cache.stats().misses,
                     arcade_ship_cache.stats().evictions);
        }
        int markers = 0;
        for (const srhd::game::arcade::Ship& ship : loop_world.ships()) {
          double sx = 0.0;
          double sy = 0.0;
          if (!ship.alive ||
              !srhd::game::arcade::project_point(
                  camera, ship.state.longitude, ship.state.polar,
                  world_config.sphere_radius, sx, sy)) {
            continue;
          }
          ++markers;
          const srhd::ui::Color color =
              ship.is_player ? srhd::ui::Color{255, 255, 255, 255}
                             : srhd::ui::Color{220, 60, 60, 255};
          const int mx = static_cast<int>(std::lround(sx));
          const int my = static_cast<int>(std::lround(sy));
          srhd::ui::fill_rect(screen_bases[2], mx - 2, my - 2, 5, 5, color);
          const double fraction =
              ship.max_health > 0.0
                  ? std::max(0.0, std::min(1.0, ship.health / ship.max_health))
                  : 0.0;
          srhd::ui::fill_rect(screen_bases[2], mx - 10, my - 8, 20, 3,
                              srhd::ui::Color{30, 40, 120, 255});
          srhd::ui::fill_rect(
              screen_bases[2], mx - 10, my - 8,
              static_cast<int>(std::lround(20.0 * fraction)), 3,
              srhd::ui::Color{200, 40, 40, 255});
        }
        int offscreen = 0;
        for (const srhd::game::arcade::Ship& ship : loop_world.ships()) {
          if (!ship.alive || ship.is_player) {
            continue;
          }
          double ex = 0.0;
          double ey = 0.0;
          if (!srhd::game::arcade::offscreen_anchor(
                  camera, ship.state.longitude, ship.state.polar, 30.0, ex, ey)) {
            continue;
          }
          srhd::ui::fill_rect(screen_bases[2],
                              static_cast<int>(std::lround(ex)) - 2,
                              static_cast<int>(std::lround(ey)) - 2, 4, 4,
                              srhd::ui::Color{220, 60, 60, 255});
          ++offscreen;
        }
        const auto player = std::find_if(
            loop_world.ships().begin(), loop_world.ships().end(),
            [](const auto& ship) { return ship.is_player; });
        if (player != loop_world.ships().end()) {
          // A9b68: HUD text per the A9 design (HP x/max, HOSTILES, objective).
          const int hostiles = loop_world.hostiles_alive(player->team);
          const std::string hp_line =
              "HP " + std::to_string(std::lround(player->health)) + "/" +
              std::to_string(std::lround(player->max_health));
          const std::string hostiles_line = "HOSTILES " + std::to_string(hostiles);
          const char* state_line = "ACTIVE";
          srhd::ui::Color state_color{80, 200, 90, 255};
          switch (loop_world.objective()) {
            case srhd::game::arcade::ObjectiveKind::kVictory:
              state_line = "VICTORY";
              state_color = srhd::ui::Color{220, 200, 60, 255};
              break;
            case srhd::game::arcade::ObjectiveKind::kReachedExit:
              state_line = "EXIT REACHED";
              state_color = srhd::ui::Color{80, 140, 230, 255};
              break;
            case srhd::game::arcade::ObjectiveKind::kDefeat:
              state_line = "DEFEAT";
              state_color = srhd::ui::Color{220, 70, 60, 255};
              break;
            case srhd::game::arcade::ObjectiveKind::kActive:
              break;
          }
          srhd::ui::draw_text(screen_bases[2], hp_line, 12, 12, 1,
                              srhd::ui::Color{255, 255, 255, 255});
          srhd::ui::draw_text(screen_bases[2], hostiles_line, 12, 24, 1,
                              srhd::ui::Color{230, 90, 80, 255});
          srhd::ui::draw_text(screen_bases[2], state_line, 12, 36, 1,
                              state_color);
          log_printf("arcade hud: hp %d/%d hostiles %d state %s",
                     static_cast<int>(std::lround(player->health)),
                     static_cast<int>(std::lround(player->max_health)),
                     hostiles, state_line);
          if (!player->weapons.empty()) {
            const auto& weapon = player->weapons.front();
            const double charge = srhd::game::arcade::weapon_charge(
                weapon.ammo, weapon.max_ammo);
            constexpr int hud_height = 40;
            constexpr int hud_x = 920;
            constexpr int hud_y = 480;
            srhd::ui::fill_rect(screen_bases[2], hud_x, hud_y, 12, hud_height,
                                srhd::ui::Color{30, 30, 30, 255});
            const int fill_height =
                static_cast<int>(std::lround(charge * hud_height));
            if (fill_height > 0) {
              srhd::ui::fill_rect(screen_bases[2], hud_x,
                                  hud_y + hud_height - fill_height, 12,
                                  fill_height, srhd::ui::Color{220, 190, 70, 255});
            }
            log_printf("arcade weapon hud: %d%%", static_cast<int>(charge * 100.0));
          }
        }
        log_printf("arcade offscreen: %d", offscreen);
        log_printf("arcade markers: ships %u visible %d",
                   static_cast<unsigned int>(loop_world.ships().size()),
                   markers);

        srhd::game::arcade::ZoneGraph zone_graph;
        zone_graph.build(arcade_map.zones, arcade_map.zone_links,
                         world_config.sphere_radius);
        int nav_hop = -1;
        if (!arcade_map.zone_links.empty()) {
          const auto& first_link = arcade_map.zone_links.front();
          nav_hop = zone_graph.next_hop(first_link.first, first_link.last);
        }
        log_printf("arcade nav: zones %d hop %d", zone_graph.zone_count(),
                   nav_hop);
        log_printf("arcade exit: objective %d reward %d",
                   static_cast<int>(loop_world.objective()),
                   srhd::game::arcade::World::reward_tier(7u));
        {
          srhd::game::arcade::SimpleRewardFactory reward_factory;
          srhd::game::arcade::RewardInput reward_input;
          reward_input.living_enemies = loop_world.hostiles_alive(0);
          reward_input.danger = 60;
          srhd::game::arcade::RewardItem reward_item;
          if (reward_factory.make(reward_input, 7u, reward_item)) {
            log_printf("arcade reward: class %d size %d level %d cost %d",
                       static_cast<int>(reward_item.item_class),
                       reward_item.size, reward_item.level, reward_item.cost);
            srhd::game::script_fun::ScriptFunState delivery_state;
            const std::uint32_t delivery_ship = delivery_state.AddShip(u"Player");
            const srhd::game::arcade::RewardDelivery delivery =
                srhd::game::arcade::deliver_reward(delivery_state, delivery_ship,
                                                   reward_item);
            log_printf("arcade deliver: ok %d money %d items %u",
                       delivery.delivered ? 1 : 0, delivery.money,
                       static_cast<unsigned int>(
                           delivery_state.ShipFor(delivery_ship)->inventory.size()));
          } else {
            log_printf("arcade reward: none");
          }
        }
        log_printf("arcade phase: %d exit %d",
                   static_cast<int>(loop_world.phase()),
                   static_cast<int>(loop_world.exit_reason()));
        {
          srhd::game::arcade::ArcadeSession session(loop_world);
          session.tick();
          log_printf("arcade session: phase %d",
                     static_cast<int>(session.phase()));
        }
        const int ai_maneuver =
            loop_world.ships().size() > 1
                ? static_cast<int>(loop_world.ships()[1].maneuver)
                : -1;
        log_printf("arcade ai: maneuver %d", ai_maneuver);
        if (loop_world.ships().size() > 1) {
          const auto& ai_ship = loop_world.ships()[1];
          const auto as_int = [](double value) {
            return value < 1e9 ? static_cast<int>(std::lround(value)) : -1;
          };
          log_printf("arcade avoid: fwd %d left %d right %d",
                     as_int(ai_ship.obstacle_forward),
                     as_int(ai_ship.obstacle_left),
                     as_int(ai_ship.obstacle_right));
        }
        srhd::game::arcade::CameraTransition camera_transition;
        int camera_steps = 0;
        while (!camera_transition.zoom_out(21000.0) && camera_steps < 100000) {
          ++camera_steps;
        }
        log_printf("arcade camera: steps %d d %d", camera_steps,
                   static_cast<int>(std::lround(camera_transition.distance)));
        {
          srhd::game::arcade::World respawn_world;
          respawn_world.spawn_demo(arcade_map.zones, 42u);
          respawn_world.step();
          respawn_world.kill_ship(1);
          respawn_world.respawn(99u);
          log_printf("arcade respawn: ships %u phase %d projectiles %u",
                     static_cast<unsigned int>(respawn_world.ships().size()),
                     static_cast<int>(respawn_world.phase()),
                     static_cast<unsigned int>(
                         respawn_world.projectiles().size()));
        }
        {
          srhd::slice::Image cache_base;
          cache_base.width = 960;
          cache_base.height = 544;
          cache_base.stride_bytes = 960 * 4;
          cache_base.pixels.assign(960 * 544 * 4, 0);
          srhd::game::arcade::ArcadeMapCache map_cache;
          map_cache.adopt_base(std::move(cache_base));
          const srhd::game::arcade::MapCacheCamera cache_camera{
              camera.longitude, camera.polar};
          srhd::game::arcade::MapRasterStats raster_stats;
          const auto cache_rebuild = [&](srhd::slice::Image& image) {
            srhd::game::arcade::MapRasterOptions raster_options;
            raster_options.radius = 1000.0;
            raster_options.include_polygons = true;
            raster_options.include_polygon_outlines = true;
            raster_options.depth_test = true;
            raster_options.depth_test_lines = true;
            srhd::game::arcade::rasterize_map(image, arcade_map, camera,
                                              raster_options, raster_stats,
                                              arcade_depth);
          };
          map_cache.refresh(cache_camera, 900.0, true, cache_rebuild);
          log_printf("arcade raster: segments %d culled %d pixels %d",
                     raster_stats.segments, raster_stats.culled,
                     raster_stats.pixels);
          log_printf("arcade raster polys: %d culled %d pixels %d",
                     raster_stats.polygons, raster_stats.culled_polygons,
                     raster_stats.polygon_pixels);
          log_printf("arcade raster outlines: %d pixels %d",
                     raster_stats.polygon_outlines,
                     raster_stats.outline_pixels);
          log_printf("arcade raster line depth: rejected %d",
                     raster_stats.line_depth_rejected);
          log_printf("arcade raster depth: tests %d rejected %d bytes %u",
                     raster_stats.depth_tests, raster_stats.depth_rejected,
                     static_cast<unsigned>(cache_base.width) * 4u *
                         cache_base.height);
          map_cache.refresh(cache_camera, 900.0, true, cache_rebuild);
          struct CacheSink : srhd::game::arcade::MapTextureSink {
            explicit CacheSink(srhd::render::GxmRenderer& renderer)
                : renderer(renderer) {}
            srhd::render::GxmRenderer& renderer;
            srhd::slice::TextureHandle handle = srhd::slice::kInvalidTexture;
            int uploads = 0;
            int updates = 0;
            bool upload_texture(const srhd::slice::Image& image) override {
              handle = renderer.upload(image);
              if (handle == srhd::slice::kInvalidTexture) {
                return false;
              }
              ++uploads;
              return true;
            }
            bool update_texture(const srhd::slice::Image& image) override {
              if (!renderer.update(handle, image)) {
                return false;
              }
              ++updates;
              return true;
            }
          } cache_sink(renderer);
          map_cache.publish(cache_sink);
          map_cache.publish(cache_sink);
          const auto& cache_stats = map_cache.stats();
          log_printf("arcade map cache: rebuilds %d uploads %d updates %d "
                     "reuse %d",
                     cache_stats.rebuilds, cache_sink.uploads,
                     cache_sink.updates, cache_stats.updates);
        }
        loop_world.kill_ship(1);
        const auto drops = loop_world.take_rewards();
        log_printf("arcade rewards: %u kind %d",
                   static_cast<unsigned int>(drops.size()),
                   drops.empty()
                       ? -1
                       : static_cast<int>(drops.front().kind));
        srhd::game::arcade::ArcadeJourney journey;
        journey.build(arcade_map.zones, arcade_map.zone_links);
        int journey_next = -1;
        int journey_battle = 0;
        if (!arcade_map.zone_links.empty()) {
          const int from = arcade_map.zone_links.front().first;
          journey_next = journey.next_space(from);
          if (journey_next >= 0) {
            journey_battle = srhd::game::arcade::ArcadeJourney::should_enter_battle(
                                 journey.danger(journey_next), 7u)
                                 ? 1
                                 : 0;
          }
        }
        log_printf("arcade journey: next %d battle %d", journey_next,
                   journey_battle);
        try {
          srhd::PackageReader gai_package(data_root + "/DATA/arcade.pkg");
          const auto gai_bytes = gai_package.read_file("DATA/AB/EXPL0_F.GAI");
          srhd::game::arcade::GaiFile gai;
          if (srhd::game::arcade::parse_gai(gai_bytes, gai)) {
            log_printf("arcade gai: frames %u seq %u",
                       static_cast<unsigned int>(gai.frames.size()),
                       static_cast<unsigned int>(gai.sequences.size()));
            log_printf("arcade compose: required %d",
                       srhd::game::arcade::gai_requires_compose(gai) ? 1 : 0);
            srhd::game::arcade::GaiFrameCache gai_cache;
            gai_cache.set_loader(
                [&](const std::string&, int index,
                    srhd::game::arcade::GaiFrameImage& frame) {
                  return srhd::game::arcade::decode_gai_frame(
                      gai_bytes, gai, index, frame);
                });
            srhd::game::arcade::GaiFrameImage gai_frame;
            gai_cache.get("EXPL0_F.GAI", 1, gai_frame);
            gai_cache.get("EXPL0_F.GAI", 1, gai_frame);
            log_printf("arcade gai cache: hits %d misses %d evict %d",
                       gai_cache.stats().hits, gai_cache.stats().misses,
                       gai_cache.stats().evictions);
            {
              const srhd::game::arcade::GaiAnimClip clip =
                  srhd::game::arcade::make_gai_anim_clip(gai.sequences[0]);
              using srhd::game::arcade::GaiAnimMode;
              log_printf("arcade anim: f0 %d f7 %d f11 %d loop %d once %d",
                         srhd::game::arcade::gai_anim_source_frame(
                             clip, GaiAnimMode::kLoop, 0),
                         srhd::game::arcade::gai_anim_source_frame(
                             clip, GaiAnimMode::kLoop, 7),
                         srhd::game::arcade::gai_anim_source_frame(
                             clip, GaiAnimMode::kLoop, 11),
                         srhd::game::arcade::gai_anim_source_frame(
                             clip, GaiAnimMode::kLoop, 21),
                         srhd::game::arcade::gai_anim_source_frame(
                             clip, GaiAnimMode::kOnce, 21));
              srhd::game::arcade::ShipAnimState states[4];
              for (int i = 0; i < 4; ++i) {
                states[i].asset = i + 1;
                states[i].start_tick = i;
              }
              log_printf("arcade ship anim: %d %d %d %d",
                         srhd::game::arcade::ship_anim_frame(states[0], clip, 5),
                         srhd::game::arcade::ship_anim_frame(states[1], clip, 5),
                         srhd::game::arcade::ship_anim_frame(states[2], clip, 5),
                         srhd::game::arcade::ship_anim_frame(states[3], clip, 5));
            }
            if (gai_frame.present) {
              log_printf("arcade gai frame: %u x %u",
                         gai_frame.image.width, gai_frame.image.height);
              log_printf("arcade gai origin: %d,%d", gai_frame.origin_x,
                         gai_frame.origin_y);
              srhd::ui::blit_sprite(screen_bases[2], gai_frame.image, 470, 262,
                                    3.0, 1.0);
              log_printf("arcade blit: %u x %u", gai_frame.image.width,
                         gai_frame.image.height);
            } else {
              log_printf("arcade gai frame: none");
            }
            {
              const srhd::game::arcade::ShipAssetKey key =
                  srhd::game::arcade::select_ship_asset(
                      srhd::game::arcade::ShipAssetRole::kPlayerFront);
              log_printf("arcade ship asset: %s:%s", key.package.c_str(),
                         key.path.c_str());
              const auto ship_bytes =
                  gai_package.read_file("DATA/AB/W01_F.GAI");
              srhd::game::arcade::GaiFile ship_gai;
              srhd::game::arcade::GaiFrameImage ship_frame;
              if (srhd::game::arcade::parse_gai(ship_bytes, ship_gai) &&
                  srhd::game::arcade::decode_gai_frame(ship_bytes, ship_gai, 0,
                                                       ship_frame) &&
                  ship_frame.present) {
                srhd::ui::blit_sprite(screen_bases[2], ship_frame.image, 20,
                                      20, 2.0, 1.0);
                log_printf("arcade ship sprite: %u x %u",
                           ship_frame.image.width, ship_frame.image.height);
              } else {
                log_printf("arcade ship sprite: none");
              }
            }
          } else {
            log_printf("arcade gai: parse failed");
          }
          try {
            std::vector<std::uint8_t> hsai_bytes;
            {
              std::ifstream file(data_root + "/DATA/Ship/x0.hai",
                                 std::ios::binary);
              hsai_bytes.assign(std::istreambuf_iterator<char>(file),
                                std::istreambuf_iterator<char>());
            }
            if (hsai_bytes.empty()) {
              srhd::PackageReader ships_package(data_root +
                                                "/DATA/ships.pkg");
              hsai_bytes = ships_package.read_file("DATA/Ship/x0.hai");
            }
            srhd::game::arcade::HsaiFile hsai;
            srhd::slice::Image hsai_frame;
            if (srhd::game::arcade::parse_hsai(hsai_bytes, hsai) &&
                srhd::game::arcade::decode_hsai_frame(hsai_bytes, hsai, 1,
                                                      hsai_frame)) {
              srhd::ui::blit_sprite(screen_bases[2], hsai_frame, 40, 40, 1.0,
                                    1.0);
              log_printf("arcade hsai: frames %u frame %u x %u",
                         hsai.frame_count, hsai_frame.width,
                         hsai_frame.height);
              const auto hsai_clip =
                  srhd::game::arcade::make_hsai_anim_clip(hsai, 40, 16);
              log_printf("arcade hsai anim: f0 %d f4 %d loop %d once %d",
                         srhd::game::arcade::hsai_anim_source_frame(
                             hsai_clip,
                             srhd::game::arcade::HsaiAnimMode::kLoop, 0),
                         srhd::game::arcade::hsai_anim_source_frame(
                             hsai_clip,
                             srhd::game::arcade::HsaiAnimMode::kLoop, 4),
                         srhd::game::arcade::hsai_anim_source_frame(
                             hsai_clip,
                             srhd::game::arcade::HsaiAnimMode::kLoop, 13),
                         srhd::game::arcade::hsai_anim_source_frame(
                             hsai_clip,
                             srhd::game::arcade::HsaiAnimMode::kOnce, 12));
              srhd::game::arcade::HsaiFrameCache hsai_cache;
              hsai_cache.set_loader(
                  [&](const std::string&, int index, srhd::slice::Image& out) {
                    return srhd::game::arcade::decode_hsai_frame(
                        hsai_bytes, hsai, index, out);
                  });
              srhd::slice::Image cached_frame;
              hsai_cache.get("x0.hai", 1, cached_frame);
              hsai_cache.get("x0.hai", 1, cached_frame);
              log_printf("arcade hsai cache: hits %d misses %d",
                         hsai_cache.stats().hits, hsai_cache.stats().misses);
              const auto idle_range = srhd::game::arcade::ship_anim_range(
                  srhd::game::arcade::ShipVisualState::kIdle);
              const auto thrust_range = srhd::game::arcade::ship_anim_range(
                  srhd::game::arcade::ShipVisualState::kThrust);
              const auto attack_range = srhd::game::arcade::ship_anim_range(
                  srhd::game::arcade::ShipVisualState::kAttack);
              const auto hit_range = srhd::game::arcade::ship_anim_range(
                  srhd::game::arcade::ShipVisualState::kHit);
              const auto attack_clip =
                  srhd::game::arcade::make_ship_hsai_clip(
                      hsai, srhd::game::arcade::ShipVisualState::kAttack, 40,
                      16);
              log_printf(
                  "arcade ship states: idle %d thrust %d attack %d hit %d "
                  "once %d",
                  idle_range.first_frame, thrust_range.first_frame,
                  attack_range.first_frame, hit_range.first_frame,
                  srhd::game::arcade::hsai_anim_source_frame(
                      attack_clip, srhd::game::arcade::HsaiAnimMode::kOnce,
                      attack_clip.total_ticks));
            } else {
              log_printf("arcade hsai: none");
            }
          } catch (const std::exception&) {
            log_printf("arcade hsai: none");
          }
          try {
            srhd::PackageReader menu_package(data_root + "/DATA/mainmenu.pkg");
            const auto base_gai_bytes = menu_package.read_file(
                "DATA/FormMain3/2GaalShip.gai");
            const auto base_gi_bytes = menu_package.read_file(
                "DATA/FormMain3/2GaalShip.gi");
            srhd::game::arcade::GaiFile base_gai;
            srhd::game::arcade::GaiComposeBase base;
            srhd::game::arcade::GaiBaseCache base_cache;
            base_cache.set_loader(
                [&](const std::string&, srhd::game::arcade::GaiComposeBase& out) {
                  return srhd::game::arcade::decode_gai_base(
                      base_gi_bytes, base_gai, out);
                });
            const std::string base_key = "mainmenu.pkg:2GaalShip";
            if (srhd::game::arcade::parse_gai(base_gai_bytes, base_gai) &&
                base_cache.get(base_key, base)) {
              srhd::game::arcade::GaiComposeState compose_state;
              srhd::slice::Image composed;
              const int last =
                  static_cast<int>(base_gai.sequences[0].frames.size()) - 1;
              const auto status = srhd::game::arcade::compose_gai_frame(
                  compose_state, base_gai, base_gai_bytes, base, 0, last,
                  composed);
              log_printf(
                  "arcade compose base: required %d base %u x %u canvas %u x "
                  "%u status %d",
                  srhd::game::arcade::gai_requires_compose(base_gai) ? 1 : 0,
                  base.image.width, base.image.height, composed.width,
                  composed.height, static_cast<int>(status));
              srhd::game::arcade::GaiComposeBase cached_base;
              base_cache.get(base_key, cached_base);
              log_printf("arcade compose cache: hits %d misses %d evict %d",
                         base_cache.stats().hits, base_cache.stats().misses,
                         base_cache.stats().evictions);
            } else {
              log_printf("arcade compose base: none");
            }
            if (srhd::game::arcade::compose_optin_enabled(
                    data_root, std::getenv("SRHD_ARCADE_COMPOSE"))) {
              const auto optin_gai_bytes =
                  menu_package.read_file("DATA/FormMain3/2Ship1.gai");
              const auto optin_gi_bytes =
                  menu_package.read_file("DATA/FormMain3/2Ship1.gi");
              srhd::game::arcade::GaiFile optin_gai;
              srhd::game::arcade::GaiComposeBase optin_base;
              if (srhd::game::arcade::parse_gai(optin_gai_bytes, optin_gai) &&
                  srhd::game::arcade::decode_gai_base(optin_gi_bytes, optin_gai,
                                                      optin_base)) {
                srhd::game::arcade::GaiComposeState optin_state;
                srhd::slice::Image optin_canvas;
                const int last =
                    static_cast<int>(optin_gai.sequences[0].frames.size()) - 1;
                const auto optin_status =
                    srhd::game::arcade::compose_gai_frame(
                        optin_state, optin_gai, optin_gai_bytes, optin_base, 0,
                        last, optin_canvas);
                log_printf(
                    "arcade compose optin: 2Ship1 base %u x %u canvas %u x %u "
                    "status %d",
                    optin_base.image.width, optin_base.image.height,
                    optin_canvas.width, optin_canvas.height,
                    static_cast<int>(optin_status));
              } else {
                log_printf("arcade compose optin: none");
              }
            }
          } catch (const std::exception&) {
            log_printf("arcade compose base: none");
          }
        } catch (const std::exception& error) {
          log_printf("arcade gai: load failed %s", error.what());
        }
      } else {
        log_printf("arcade map: parse failed");
      }
    } catch (const std::exception& error) {
      log_printf("arcade map: load failed %s", error.what());
    }

    const std::uint64_t load_us = sceKernelGetProcessTimeWide() - start_us;
    log_message("entering frame loop");
    SceCtrlData pad{};
    std::deque<PerfSample> samples;
    std::uint64_t frame_count = 0;
    std::uint64_t previous_frame_start_us = 0;

    std::uint64_t min_frame_us = 0;
    std::uint64_t max_frame_us = 0;
    bool cross_was_down = false;
    while (true) {
      sceCtrlReadBufferPositive(0, &pad, 1);
      if ((pad.buttons & SCE_CTRL_START) != 0 ||
          (perf_limit != 0 && frame_count >= perf_limit)) {
        break;
      }
      const std::uint64_t frame_start_us = sceKernelGetProcessTimeWide();
      srhd::ui::MenuState ui_menu{static_cast<int>(ui_screen), ui_selected};
      const auto pad_key = [](std::uint32_t buttons) {
        using srhd::ui::input::TranslateVitaButton;
        using srhd::ui::input::VitaButton;
        if ((buttons & SCE_CTRL_UP) != 0) {
          return TranslateVitaButton(VitaButton::kDPadUp);
        }
        if ((buttons & SCE_CTRL_DOWN) != 0) {
          return TranslateVitaButton(VitaButton::kDPadDown);
        }
        if ((buttons & SCE_CTRL_LEFT) != 0) {
          return TranslateVitaButton(VitaButton::kDPadLeft);
        }
        if ((buttons & SCE_CTRL_RIGHT) != 0) {
          return TranslateVitaButton(VitaButton::kDPadRight);
        }
        return srhd::ui::input::VirtualKey::kNone;
      };
      bool ui_changed = false;
      const int row_count =
          static_cast<int>(screens[ui_screen].rows.size());
      if (srhd::ui::apply_menu_key(ui_menu, pad_key(pad.buttons), row_count,
                                   3)) {
        ui_screen = static_cast<std::size_t>(ui_menu.screen);
        ui_selected = ui_menu.selected;
        ui_changed = true;
      }
      const bool cross_down = (pad.buttons & SCE_CTRL_CROSS) != 0;
      const bool click_edge = cross_down && !cross_was_down;
      bool click_handled = false;
      if (click_edge && hovered >= 0 && main_layout.has_value() &&
          static_cast<std::size_t>(hovered) < main_layout->elements.size()) {
        const int target = srhd::ui::control_screen(
            main_layout->elements[static_cast<std::size_t>(hovered)].name);
        if (target >= 0) {
          ui_screen = static_cast<std::size_t>(target);
          ui_selected = 0;
          ui_changed = true;
          click_handled = true;
        }
      }
      if (click_edge && !click_handled && ui_screen == 2 && ui_selected >= 0 &&
          static_cast<std::size_t>(ui_selected) < ui_state.stars.size()) {
        const auto confirm = srhd::ui::input::TranslateVitaButton(
            srhd::ui::input::VitaButton::kCross);
        if (confirm == srhd::ui::input::VirtualKey::kReturn) {
          // Entering the selected star drops into the ship/inventory screen.
          ui_screen = 0;
          ui_selected = 0;
          ui_changed = true;
          click_handled = true;
        }
      }
      if (click_edge && !click_handled && ui_screen == 1 &&
          ui_selected >= 0 &&
          static_cast<std::size_t>(ui_selected) < shop_handles.size()) {
        const auto confirm = srhd::ui::input::TranslateVitaButton(
            srhd::ui::input::VitaButton::kCross);
        if (confirm == srhd::ui::input::VirtualKey::kReturn) {
          const std::uint32_t offer = shop_handles[static_cast<std::size_t>(
              ui_selected)];
          if (ui_state.buy_one_offer(*ui_ship, *ui_info, offer)) {
            shop_handles.erase(shop_handles.begin() + ui_selected);
            shop_rows.erase(shop_rows.begin() + ui_selected);
            screens[1] = srhd::ui::make_list_screen("SHOP", shop_rows);
            if (ui_selected >= static_cast<int>(screens[1].rows.size())) {
              ui_selected = screens[1].rows.empty()
                                ? 0
                                : static_cast<int>(screens[1].rows.size()) - 1;
            }
            ui_changed = true;
          }
        }
      }
      if (click_edge && !click_handled && ui_screen == 0 && ui_selected >= 0 &&
          static_cast<std::size_t>(ui_selected) < inventory_handles.size()) {
        const auto confirm = srhd::ui::input::TranslateVitaButton(
            srhd::ui::input::VitaButton::kCross);
        if (confirm == srhd::ui::input::VirtualKey::kReturn) {
          const std::uint32_t dropped = inventory_handles[static_cast<std::size_t>(
              ui_selected)];
          for (std::size_t k = 0; k < ui_ship->inventory.size(); ++k) {
            if (ui_ship->inventory[k] == dropped) {
              ui_ship->inventory.erase(ui_ship->inventory.begin() + k);
              break;
            }
          }
          if (auto* item = ui_state.ItemObjectFor(dropped)) {
            item->freed = true;
          }
          inventory_handles.erase(inventory_handles.begin() + ui_selected);
          inventory_rows.erase(inventory_rows.begin() + ui_selected);
          screens[0] = srhd::ui::make_list_screen("INVENTORY", inventory_rows);
          if (ui_selected >= static_cast<int>(screens[0].rows.size())) {
            ui_selected = screens[0].rows.empty()
                              ? 0
                              : static_cast<int>(screens[0].rows.size()) - 1;
          }
          ui_changed = true;
        }
      }
      cross_was_down = cross_down;
      const int analog_x = static_cast<int>(pad.rx) - 128;
      const int analog_y = static_cast<int>(pad.ry) - 128;
      if (analog_x > 24 || analog_x < -24) {
        cursor_x += analog_x > 0 ? 4 : -4;
      }
      if (analog_y > 24 || analog_y < -24) {
        cursor_y += analog_y > 0 ? 4 : -4;
      }
      cursor_x = cursor_x < 0 ? 0 : (cursor_x > 959 ? 959 : cursor_x);
      cursor_y = cursor_y < 0 ? 0 : (cursor_y > 543 ? 543 : cursor_y);
      const int new_hovered =
          main_layout.has_value()
              ? srhd::ui::hit_test(*main_layout, cursor_x, cursor_y)
              : -1;
      if (new_hovered != hovered) {
        hovered = new_hovered;
        ui_changed = true;
      }
      if (ui_changed) {
        ui_texture =
            render_screen(ui_screen, ui_selected, cursor_x, cursor_y, hovered);
      }
      renderer.begin_frame();
      renderer.draw(ui_texture, 0.0f, 0.0f, 960.0f, 544.0f);
      if (art_texture != srhd::slice::kInvalidTexture) {
        renderer.draw(art_texture, 760.0f, 320.0f, 180.0f, 180.0f);
      }
      for (const ButtonArt& art : button_art) {
        renderer.draw(art.texture, art.x, art.y, art.w, art.h);
      }
      renderer.end_frame();
      const std::uint64_t frame_end_us = sceKernelGetProcessTimeWide();
      const std::uint64_t frame_interval_us =
          previous_frame_start_us == 0 ? 0
                                       : frame_start_us - previous_frame_start_us;
      previous_frame_start_us = frame_start_us;
      ++frame_count;
      if (samples.size() == 1024) {
        samples.pop_front();
      }
      samples.push_back({renderer.frame_id(), srhd::render::GpuTimeStatus::pending,
                         frame_interval_us, frame_end_us - frame_start_us, 0});
      for (auto it = samples.rbegin(); it != samples.rend(); ++it) {
        if (it->gpu_status != srhd::render::GpuTimeStatus::pending) {
          continue;
        }
        std::uint32_t gpu_us = 0;
        it->gpu_status = renderer.read_gpu_time(it->id, gpu_us);
        if (it->gpu_status == srhd::render::GpuTimeStatus::ready) {
          it->gpu_us = gpu_us;
        }
      }
      if (frame_interval_us != 0) {
        if (min_frame_us == 0 || frame_interval_us < min_frame_us) {
          min_frame_us = frame_interval_us;
        }
        if (frame_interval_us > max_frame_us) {
          max_frame_us = frame_interval_us;
        }
      }
      const std::size_t heap_now = static_cast<std::size_t>(mallinfo().uordblks);
      sampled_heap_peak = std::max(sampled_heap_peak, heap_now);
    }
    const std::uint64_t total_us = sceKernelGetProcessTimeWide() - start_us;
    sample_memory("before_shutdown");
    const struct mallinfo heap = mallinfo();
    SceKernelFreeMemorySizeInfo memory{};
    memory.size = sizeof(memory);
    sceKernelGetFreeMemorySize(&memory);
    renderer.shutdown();
    for (auto& sample : samples) {
      if (sample.gpu_status == srhd::render::GpuTimeStatus::pending) {
        std::uint32_t gpu_us = 0;
        sample.gpu_status = renderer.read_gpu_time(sample.id, gpu_us);
        if (sample.gpu_status == srhd::render::GpuTimeStatus::ready) {
          sample.gpu_us = gpu_us;
        }
      }
    }
    sample_memory("after_shutdown");
    write_perf_report(load_us, decode_us, samples, frame_count, total_us,
                      static_cast<std::size_t>(heap.uordblks), sampled_heap_peak,
                      static_cast<std::size_t>(heap.fordblks), min_frame_us,
                      max_frame_us, memory);
    log_message("exited cleanly");
    return 0;
  } catch (const std::exception& error) {
    std::string message = "error: ";
    message += error.what();
    log_message(message.c_str());
    return 1;
  }
}
