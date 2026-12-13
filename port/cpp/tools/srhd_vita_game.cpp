// The thin Vita binary of the playable vertical slice.  The frame loop reads
// the pad and the touch, drives the GameSession through the views, renders a
// 960x544 BGRA frame on the CPU and presents it through GxmRenderer.  The
// session, the views and the save format live in srhd_game_session; this file
// only wires input, output and the markers the verifier reads.
//
// It is a separate binary from srhd_vita_slice: that target and its VPK are
// left exactly as they were.

#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/touch.h>

#include "srhd/game/session/game_session.hpp"
#include "srhd/game/session/slice_save.hpp"
#include "srhd/game/session/views.hpp"
#include "srhd/render/gxm_renderer.hpp"
#include "srhd/ui/text/compose.hpp"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using srhd::game::session::AsciiKeyboard;
using srhd::game::session::BattleView;
using srhd::game::session::GameSession;
using srhd::game::session::NewGameOptions;
using srhd::game::session::NewGameView;
using srhd::game::session::Screen;
using srhd::game::session::StarMapView;
using srhd::game::session::StarSceneView;
using srhd::game::session::ViewAction;

// Reserve a read-only gap at the end of the text segment, as srhd_vita_slice
// does: vita-elf-create appends its SCE module data there.
[[gnu::used]] const unsigned char kSceModuleDataGap[0x2000] = {};

void log_message(const char* message) {
  std::printf("srhd_vita_game: %s\n", message);
  if (FILE* file = std::fopen("ux0:data/srhd/srhd-game.log", "a")) {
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

// The scripted route the acceptance run follows.  The binary walks it by
// itself, so a run on the emulator proves the whole route without a human at
// the pad; a person can also drive the same actions from the pad and the touch.
struct ScriptedStep {
  const char* marker;
  ViewAction action;
  // The step the route runs in: the view that owns the action.
  enum class Step { kNewGame, kStarMap, kStarScene, kSelectPoint, kEndTurn };
  Step step;
  int tap_x;
  int tap_y;
};

// The marker of the route and the state the verifier reads back.  Vita newlib
// does not format %llu in snprintf, so the 64-bit hash is logged as two 32-bit
// halves the verifier joins again.
void log_hash(const char* stage, const GameSession& session) {
  const std::uint64_t hash = session.state_hash();
  log_printf("%s hash %u:%u turn %d", stage,
             static_cast<unsigned>(hash >> 32),
             static_cast<unsigned>(hash & 0xFFFFFFFFu),
             session.runtime().galaxy.current_turn);
}

} // namespace

int main() {
  try {
    log_message("start");
    srhd::render::GxmRenderer renderer;
    log_message("renderer ready");

    GameSession session;
    NewGameView new_game;
    StarMapView star_map(session);
    StarSceneView star_scene(session);
    BattleView battle_view(session);

    new_game.open();
    log_message("new game screen");

    const std::u16string save_path =
        srhd::game::session::slice_save_path(u"ux0:data/srhd");
    std::uint64_t saved_hash = 0;

    srhd::slice::Image frame = srhd::game::session::make_frame();
    srhd::slice::TextureHandle texture = srhd::slice::kInvalidTexture;
    bool dirty = true;
    Screen drawn_screen = Screen::kNewGame;

    SceCtrlData pad{};
    std::uint32_t previous_buttons = 0;
    int cursor_x = 480;
    int cursor_y = 272;
    bool previous_touch = false;
    // The scripted route runs once before the pad takes over, so a headless
    // acceptance run covers every step.
    int script_index = 0;
    bool scripted = true;
    int battle_ticks = 0;
    std::string status;
    // The frame limit of the acceptance harness, the same way srhd_vita_slice
    // reads it: an environment variable first, then the marker file in the data
    // directory.  Without a limit the binary stays up until START is pressed,
    // so a person can play the route by hand.
    std::size_t frame_limit = 0;
    if (const char* limit = std::getenv("SRHD_GAME_FRAMES")) {
      frame_limit = static_cast<std::size_t>(std::strtoul(limit, nullptr, 10));
    }
    if (frame_limit == 0) {
      if (FILE* marker = std::fopen("ux0:data/srhd/srhd-game-frames.txt", "r")) {
        unsigned long value = 0;
        if (std::fscanf(marker, "%lu", &value) == 1) {
          frame_limit = static_cast<std::size_t>(value);
        }
        std::fclose(marker);
      }
    }
    std::uint64_t frame_count = 0;

    auto apply_action = [&](ViewAction action, int tap_x, int tap_y) {
      switch (action) {
      case ViewAction::kStartGame: {
        const NewGameOptions options = new_game.options();
        session.new_game(options);
        log_printf("new game seed %u name %s", options.seed,
                   new_game.name().empty() ? "<default>"
                                           : new_game.name().c_str());
        log_hash("new game", session);
        session.set_screen(Screen::kStarMap);
        break;
      }
      case ViewAction::kEnterStar:
        session.set_screen(Screen::kStarScene);
        log_message("star map -> star scene");
        break;
      case ViewAction::kMove: {
        const bool accepted =
            session.order_move(star_scene.selected_x(), star_scene.selected_y());
        log_printf("move order %d to %d,%d", accepted ? 1 : 0,
                   static_cast<int>(star_scene.selected_x()),
                   static_cast<int>(star_scene.selected_y()));
        break;
      }
      case ViewAction::kJump: {
        const int target = session.jump_target_star();
        const auto check = session.order_jump(target);
        log_printf("jump order target %d refused %d distance %d reach %d days %d",
                   target, static_cast<int>(check.refusal), check.distance,
                   check.reach, check.days);
        break;
      }
      case ViewAction::kEndTurn: {
        const auto report = session.end_turn();
        log_printf("turn %d -> %d scripts %d", report.turn_before,
                   report.turn_after, report.scripts_ran ? 1 : 0);
        // The multi-turn jump is what the route proves: the ship pays the
        // distance in fuel on departure, counts its days in hyperspace and
        // lands in the target star only when the countdown ends.
        const srhd::game::script_fun::ShipInfo* ship = session.player();
        log_printf("ship star %d hyperspace %d days left %d fuel %d order %d",
                   session.player_star_index(),
                   ship != nullptr && ship->in_hyperspace ? 1 : 0,
                   session.jump_days_remaining(),
                   ship != nullptr ? ship->fuel : 0,
                   ship != nullptr ? ship->order : -1);
        break;
      }
      case ViewAction::kBattle: {
        const bool started = session.start_battle();
        log_printf("battle start %d demo arena %d map %s", started ? 1 : 0,
                   session.battle_used_demo_arena() ? 1 : 0,
                   session.battle_map_name().empty()
                       ? "<none>"
                       : "queued");
        break;
      }
      case ViewAction::kSave: {
        if (!session.can_save()) {
          log_message("save refused");
          break;
        }
        const auto bytes = srhd::game::session::save_slice(session);
        const bool written =
            srhd::game::session::write_slice_file(save_path, bytes);
        saved_hash = session.state_hash();
        log_printf("save bytes %u written %d", static_cast<unsigned>(bytes.size()),
                   written ? 1 : 0);
        log_hash("save", session);
        break;
      }
      case ViewAction::kLoad: {
        std::vector<std::uint8_t> bytes;
        if (!srhd::game::session::read_slice_file(save_path, bytes)) {
          log_message("load failed: no slot");
          break;
        }
        try {
          srhd::game::session::load_slice(session, bytes);
          const bool match = saved_hash == 0 || session.state_hash() == saved_hash;
          log_printf("load hash match %d", match ? 1 : 0);
          log_hash("load", session);
        } catch (const std::exception& error) {
          log_printf("load failed: %s", error.what());
        }
        break;
      }
      case ViewAction::kBack:
        if (session.screen() == Screen::kBattle) {
          session.finish_battle();
          log_printf("battle closed won %d reward %d",
                     session.last_battle_won() ? 1 : 0,
                     static_cast<int>(session.last_reward().kind));
        } else if (session.screen() == Screen::kStarScene) {
          session.set_screen(Screen::kStarMap);
        } else if (session.screen() == Screen::kStarMap) {
          new_game.open();
          session.set_screen(Screen::kNewGame);
        }
        break;
      case ViewAction::kNone:
        break;
      }
      dirty = true;
      (void)tap_x;
      (void)tap_y;
    };

    // The scripted route: New Game -> star map (pick a star in jump range and
    // make it the jump target) -> star scene -> move -> jump -> turns until the
    // ship lands -> battle -> reward -> save -> load -> hash match.
    const ScriptedStep route[] = {
        {"route: new game", ViewAction::kStartGame,
         ScriptedStep::Step::kNewGame, 0, 0},
        {"route: star map", ViewAction::kEnterStar,
         ScriptedStep::Step::kStarMap, 0, 0},
        {"route: move", ViewAction::kMove, ScriptedStep::Step::kSelectPoint,
         620, 330},
        {"route: jump", ViewAction::kJump, ScriptedStep::Step::kStarScene, 0, 0},
        {"route: turn", ViewAction::kEndTurn, ScriptedStep::Step::kEndTurn, 0, 0},
        {"route: battle", ViewAction::kBattle,
         ScriptedStep::Step::kStarScene, 0, 0},
    };
    // The jump target the star map step picked, and the star the ship starts
    // in, so the arrival can be proven against it.
    int route_origin_star = -1;
    int route_target_star = -1;
    int route_turns = 0;
    // The frame index of the first drawn frame after the scripted route, for
    // the frame dump below.
    std::uint64_t route_done_frame = 0;
    constexpr int kRouteTurnCap = 24;

    // Picks the nearest star the ship can reach and makes it the jump target by
    // tapping the map exactly as a player would: tap the star, then SET JUMP.
    const auto select_jump_target = [&]() {
      const int home = session.player_star_index();
      route_origin_star = home;
      int best = -1;
      int best_distance = 0;
      for (int index = 0; index < static_cast<int>(session.state().stars.size());
           ++index) {
        if (index == home) {
          continue;
        }
        const auto check = session.check_jump(index);
        if (!check.ok()) {
          continue;
        }
        if (best < 0 || check.distance < best_distance) {
          best = index;
          best_distance = check.distance;
        }
      }
      if (best < 0) {
        log_message("star map: no star in jump range");
        return;
      }
      int star_x = 0;
      int star_y = 0;
      if (!star_map.star_point(best, star_x, star_y)) {
        log_message("star map: target has no screen point");
        return;
      }
      star_map.tap(star_x, star_y);
      for (const auto& button : star_map.buttons()) {
        if (button.label == "SET JUMP") {
          star_map.tap(button.x + 2, button.y + 2);
          break;
        }
      }
      route_target_star = session.jump_target_star();
      log_printf("star map: selected %d jump target %d from star %d", best,
                 route_target_star, home);
    };

    for (;;) {
      sceCtrlReadBufferPositive(0, &pad, 1);
      if ((pad.buttons & SCE_CTRL_START) != 0 ||
          (frame_limit != 0 && frame_count >= frame_limit)) {
        break;
      }
      ++frame_count;
      const std::uint32_t pressed = pad.buttons & ~previous_buttons;
      previous_buttons = pad.buttons;
      const int analog_x = static_cast<int>(pad.rx) - 128;
      const int analog_y = static_cast<int>(pad.ry) - 128;
      if (analog_x > 24 || analog_x < -24) {
        cursor_x += analog_x > 0 ? 6 : -6;
      }
      if (analog_y > 24 || analog_y < -24) {
        cursor_y += analog_y > 0 ? 6 : -6;
      }
      cursor_x = cursor_x < 0 ? 0 : (cursor_x > 959 ? 959 : cursor_x);
      cursor_y = cursor_y < 0 ? 0 : (cursor_y > 543 ? 543 : cursor_y);

      // The touch front panel maps 1920x1080 onto the 960x544 frame.
      bool tapped = false;
      int tap_x = cursor_x;
      int tap_y = cursor_y;
      SceTouchData touch{};
      if (sceTouchPeek(0, &touch, 1) >= 0 && touch.reportNum > 0) {
        tap_x = touch.report[0].x * 960 / 1920;
        tap_y = touch.report[0].y * 544 / 1080;
        cursor_x = tap_x;
        cursor_y = tap_y;
        tapped = !previous_touch;
      }
      previous_touch = touch.reportNum > 0;

      const bool cross_edge = (pressed & SCE_CTRL_CROSS) != 0;

      if (scripted) {
        if (script_index < static_cast<int>(sizeof(route) / sizeof(route[0]))) {
          const ScriptedStep& step = route[script_index];
          log_message(step.marker);
          switch (step.step) {
          case ScriptedStep::Step::kNewGame:
            apply_action(new_game.tap(0, 0), step.tap_x, step.tap_y);
            apply_action(step.action, step.tap_x, step.tap_y);
            break;
          case ScriptedStep::Step::kStarMap:
            // The map step picks the jump target the way a player does, then
            // enters the star.
            select_jump_target();
            apply_action(step.action, step.tap_x, step.tap_y);
            break;
          case ScriptedStep::Step::kSelectPoint:
            star_scene.tap(step.tap_x, step.tap_y);
            apply_action(step.action, step.tap_x, step.tap_y);
            break;
          case ScriptedStep::Step::kStarScene:
            apply_action(step.action, step.tap_x, step.tap_y);
            break;
          case ScriptedStep::Step::kEndTurn: {
            apply_action(step.action, step.tap_x, step.tap_y);
            ++route_turns;
            // Keep turning until the ship lands in the target star, so the
            // route proves the jump takes turns instead of teleporting.
            if (route_target_star >= 0 &&
                session.player_star_index() != route_target_star &&
                route_turns < kRouteTurnCap) {
              --script_index;  // stay on the end-turn step
            } else {
              log_printf("jump arrival origin %d target %d landed %d turns %d",
                         route_origin_star, route_target_star,
                         session.player_star_index() == route_target_star ? 1 : 0,
                         route_turns);
            }
            break;
          }
          }
          ++script_index;
        } else if (session.battle_running()) {
          // The autopilot aims at the nearest hostile and fires once the nose
          // is on it, so the scripted route finishes the battle without a pad.
          double turn = 0.0;
          double thrust = 0.0;
          bool fire = false;
          session.battle_autopilot(turn, thrust, fire);
          session.battle_input(turn, thrust, fire);
          session.step_battle();
          ++battle_ticks;
          if (battle_ticks % 600 == 0) {
            log_printf("battle tick %u hostiles %d",
                       static_cast<unsigned>(battle_ticks),
                       session.battle().hostiles_alive(0));
          }
          if (session.battle().phase() !=
              srhd::game::arcade::ArcadePhase::kBattle) {
            session.finish_battle();
            log_printf("battle closed won %d reward %d",
                       session.last_battle_won() ? 1 : 0,
                       static_cast<int>(session.last_reward().kind));
            log_message("route: reward");
            apply_action(ViewAction::kSave, 0, 0);
            log_message("route: load");
            apply_action(ViewAction::kLoad, 0, 0);
            scripted = false;
            log_message("route: done");
          }
          dirty = true;
        } else {
          scripted = false;
          log_message("route: done");
        }
      } else if (tapped || cross_edge) {
        switch (session.screen()) {
        case Screen::kNewGame:
          apply_action(new_game.tap(tap_x, tap_y), tap_x, tap_y);
          break;
        case Screen::kStarMap:
          apply_action(star_map.tap(tap_x, tap_y), tap_x, tap_y);
          break;
        case Screen::kStarScene:
          apply_action(star_scene.tap(tap_x, tap_y), tap_x, tap_y);
          break;
        case Screen::kBattle:
          apply_action(battle_view.tap(tap_x, tap_y), tap_x, tap_y);
          break;
        }
      } else if (session.battle_running()) {
        const double turn = static_cast<double>(analog_x) / 128.0;
        const bool fire = (pad.buttons & SCE_CTRL_CROSS) != 0;
        session.battle_input(turn, 1.0, fire);
        session.step_battle();
        if (session.battle().phase() !=
            srhd::game::arcade::ArcadePhase::kBattle) {
          apply_action(ViewAction::kBack, 0, 0);
        }
        dirty = true;
      }

      if (session.screen() != drawn_screen) {
        drawn_screen = session.screen();
        dirty = true;
      }

      if (dirty) {
        switch (session.screen()) {
        case Screen::kNewGame:
          new_game.draw(frame);
          break;
        case Screen::kStarMap:
          star_map.draw(frame);
          break;
        case Screen::kStarScene:
          star_scene.draw(frame);
          break;
        case Screen::kBattle:
          battle_view.draw(frame);
          break;
        }
        // The cursor the pad moves, so the route is followable by hand too.
        srhd::ui::fill_rect(frame, cursor_x - 2, cursor_y - 2, 4, 4,
                            srhd::ui::Color{255, 255, 255, 255});
        // The first frame drawn after the scripted route completes is the
        // star scene the route ended on.  Dumping it records what the CPU
        // frame handed to GXM looked like on this device, so a rerun on real
        // hardware can be compared with the emulator pixel for pixel; the
        // FNV-1a checksum of the frame goes into the log next to it.
        if (route_done_frame == 0 && !scripted) {
          route_done_frame = frame_count;
          std::uint64_t checksum = 1469598103934665603ULL;
          for (const auto byte : frame.pixels) {
            checksum ^= byte;
            checksum *= 1099511628211ULL;
          }
          log_printf("frame dump %u checksum %u:%u",
                     static_cast<unsigned>(route_done_frame),
                     static_cast<unsigned>(checksum >> 32),
                     static_cast<unsigned>(checksum & 0xffffffffu));
          if (FILE* file = std::fopen("ux0:data/srhd/srhd-game-frame.ppm", "wb")) {
            std::fprintf(file, "P6\n%u %u\n255\n",
                         static_cast<unsigned>(frame.width),
                         static_cast<unsigned>(frame.height));
            // The frame is BGRA; PPM wants RGB.
            for (std::size_t pixel = 0; pixel + 4 <= frame.pixels.size();
                 pixel += 4) {
              const unsigned char rgb[3] = {frame.pixels[pixel + 2],
                                            frame.pixels[pixel + 1],
                                            frame.pixels[pixel]};
              std::fwrite(rgb, 1, 3, file);
            }
            std::fclose(file);
          }
        }
        if (texture == srhd::slice::kInvalidTexture) {
          texture = renderer.upload(frame);
          if (texture == srhd::slice::kInvalidTexture) {
            throw std::runtime_error("texture upload failed");
          }
        } else if (!renderer.update(texture, frame)) {
          throw std::runtime_error("texture update failed");
        }
        dirty = false;
      }

      renderer.begin_frame();
      renderer.draw(texture, 0.0f, 0.0f, 960.0f, 544.0f);
      renderer.end_frame();
    }

    renderer.shutdown();
    log_printf("exited cleanly after %u frames",
               static_cast<unsigned>(frame_count));
    return 0;
  } catch (const std::exception& error) {
    std::string message = "error: ";
    message += error.what();
    log_message(message.c_str());
    return 1;
  }
}
