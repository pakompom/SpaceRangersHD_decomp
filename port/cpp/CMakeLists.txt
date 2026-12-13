cmake_minimum_required(VERSION 3.16)

project(space_rangers_vita LANGUAGES C CXX)

find_package(ZLIB REQUIRED)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build third-party dependencies statically" FORCE)
set(OKGF_GAME_RELEASE "SRHD" CACHE STRING "okgf game release" FORCE)
set(OKGF_MATH_BACKEND "COMPATIBLE" CACHE STRING "okgf math backend" FORCE)
set(OKGF_PORTABLE_MATH ON CACHE BOOL "Portable math for Vita" FORCE)
add_subdirectory(third_party/okgf)

add_library(srhd_core STATIC
  src/core/byte_reader.cpp
  src/core/crc32.cpp
  src/core/rng.cpp
  src/core/text.cpp
)
target_include_directories(srhd_core PUBLIC include)
target_compile_features(srhd_core PUBLIC cxx_std_17)
target_compile_options(srhd_core PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_assets STATIC
  src/package_reader.cpp
  src/assets/gi_decoder.cpp
)
target_include_directories(srhd_assets PUBLIC include)
target_compile_features(srhd_assets PUBLIC cxx_std_17)
target_link_libraries(srhd_assets PUBLIC srhd_core okgf ZLIB::ZLIB)
target_compile_options(srhd_assets PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_resources STATIC
  src/resources/byte_buffer.cpp
  src/resources/config_tree.cpp
  src/resources/data_index.cpp
  src/resources/resource_store.cpp
)
target_include_directories(srhd_resources PUBLIC include PRIVATE src src/resources)
target_compile_features(srhd_resources PUBLIC cxx_std_17)
target_link_libraries(srhd_resources PUBLIC srhd_core srhd_assets ZLIB::ZLIB)
target_compile_options(srhd_resources PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game STATIC
  src/game/save_load.cpp
)
target_include_directories(srhd_game PUBLIC include)
target_compile_features(srhd_game PUBLIC cxx_std_17)
target_link_libraries(srhd_game PUBLIC srhd_core ZLIB::ZLIB)
target_compile_options(srhd_game PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_models STATIC
  src/game/models/hull.cpp
  src/game/models/item.cpp
  src/game/models/model_error.cpp
  src/game/models/planet.cpp
  src/game/models/ship.cpp
)
target_include_directories(srhd_game_models PUBLIC include PRIVATE src/game/models)
target_compile_features(srhd_game_models PUBLIC cxx_std_17)
target_link_libraries(srhd_game_models PUBLIC srhd_resources srhd_game)
target_compile_options(srhd_game_models PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_galaxy STATIC
  src/game/galaxy/galaxy_serialization.cpp
)
target_include_directories(srhd_game_galaxy PUBLIC include)
target_compile_features(srhd_game_galaxy PUBLIC cxx_std_17)
target_link_libraries(srhd_game_galaxy PUBLIC srhd_resources srhd_game)
target_compile_options(srhd_game_galaxy PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_combat STATIC
  src/game/combat/combat_status.cpp
  src/game/combat/weapon_damage.cpp
)
target_include_directories(srhd_game_combat PUBLIC include)
target_compile_features(srhd_game_combat PUBLIC cxx_std_17)
target_link_libraries(srhd_game_combat PUBLIC srhd_core)
target_compile_options(srhd_game_combat PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_simulation STATIC
  src/game/simulation/types.cpp
  src/game/simulation/detail/random.cpp
  src/game/simulation/turn_core.cpp
  src/game/simulation/ai_orders.cpp
  src/game/simulation/liberation_group.cpp
)
target_include_directories(srhd_game_simulation PUBLIC include)
target_compile_features(srhd_game_simulation PUBLIC cxx_std_17)
target_link_libraries(srhd_game_simulation PUBLIC srhd_core)
target_compile_options(srhd_game_simulation PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_quests STATIC
  src/game/quests/quest_parser.cpp
  src/game/quests/completion.cpp
  src/game/quests/calc_parse.cpp
)
target_include_directories(srhd_game_quests PUBLIC include)
target_compile_features(srhd_game_quests PUBLIC cxx_std_17)
target_link_libraries(srhd_game_quests PUBLIC srhd_resources srhd_core)
target_compile_options(srhd_game_quests PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_save_state STATIC
  src/game/save_state/save_state.cpp
)
target_include_directories(srhd_game_save_state PUBLIC include)
target_compile_features(srhd_game_save_state PUBLIC cxx_std_17)
target_link_libraries(srhd_game_save_state PUBLIC srhd_game srhd_resources srhd_core)
target_compile_options(srhd_game_save_state PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_save_manager STATIC
  src/game/save_manager/save_manager.cpp
)
target_include_directories(srhd_game_save_manager PUBLIC include)
target_compile_features(srhd_game_save_manager PUBLIC cxx_std_17)
target_link_libraries(srhd_game_save_manager PUBLIC srhd_game srhd_core)
target_compile_options(srhd_game_save_manager PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_ui_config STATIC
  src/ui/config/config_error.cpp
  src/ui/config/control_config.cpp
  src/ui/config/control_kind.cpp
  src/ui/config/parsers.cpp
  src/ui/config/sound_group.cpp
)
target_include_directories(srhd_ui_config PUBLIC include PRIVATE src/ui/config)
target_compile_features(srhd_ui_config PUBLIC cxx_std_17)
target_link_libraries(srhd_ui_config PUBLIC srhd_resources)
target_compile_options(srhd_ui_config PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_ui_menu STATIC
  src/ui/menu/menu.cpp
)
target_include_directories(srhd_ui_menu PUBLIC include)
target_compile_features(srhd_ui_menu PUBLIC cxx_std_17)
target_link_libraries(srhd_ui_menu PUBLIC srhd_ui_text srhd_ui_input)
target_compile_options(srhd_ui_menu PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_ui_layout STATIC
  src/ui/layout/layout.cpp
)
target_include_directories(srhd_ui_layout PUBLIC include)
target_compile_features(srhd_ui_layout PUBLIC cxx_std_17)
target_link_libraries(srhd_ui_layout PUBLIC srhd_ui_text srhd_resources)
target_compile_options(srhd_ui_layout PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_ui_text STATIC
  src/ui/screens/screens.cpp
  src/ui/text/compose.cpp
  src/ui/text/font.cpp
)
target_include_directories(srhd_ui_text PUBLIC include)
target_compile_features(srhd_ui_text PUBLIC cxx_std_17)
target_link_libraries(srhd_ui_text PUBLIC srhd_ui_overlay)
target_compile_options(srhd_ui_text PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_ui_overlay STATIC
  src/ui/overlay/overlay.cpp
)
target_include_directories(srhd_ui_overlay PUBLIC include)
target_compile_features(srhd_ui_overlay PUBLIC cxx_std_17)
target_compile_options(srhd_ui_overlay PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_ui_input STATIC
  src/ui/input/control.cpp
  src/ui/input/events.cpp
  src/ui/input/screens.cpp
  src/ui/input/timers.cpp
)
target_include_directories(srhd_ui_input PUBLIC include)
target_compile_features(srhd_ui_input PUBLIC cxx_std_17)
target_link_libraries(srhd_ui_input PUBLIC srhd_core)
target_compile_options(srhd_ui_input PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_robot STATIC
  src/game/robot/robot_map.cpp
  src/game/robot/completion.cpp
  src/game/robot/map_selection.cpp
  src/game/robot/bridge.cpp
)
target_include_directories(srhd_game_robot PUBLIC include)
target_compile_features(srhd_game_robot PUBLIC cxx_std_17)
target_link_libraries(srhd_game_robot PUBLIC srhd_resources srhd_core)
target_compile_options(srhd_game_robot PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_turn STATIC
  src/game/turn/galaxy_turn.cpp
  src/game/turn/star_turn.cpp
)
target_include_directories(srhd_game_turn PUBLIC include)
target_compile_features(srhd_game_turn PUBLIC cxx_std_17)
target_link_libraries(srhd_game_turn PUBLIC srhd_game_simulation srhd_core)
target_compile_options(srhd_game_turn PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_combat_schedule STATIC
  src/game/combat_schedule/combat_schedule.cpp
)
target_include_directories(srhd_game_combat_schedule PUBLIC include)
target_compile_features(srhd_game_combat_schedule PUBLIC cxx_std_17)
target_link_libraries(srhd_game_combat_schedule PUBLIC srhd_core)
target_compile_options(srhd_game_combat_schedule PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_turn_extra STATIC
  src/game/turn_extra/turn_extra.cpp
)
target_include_directories(srhd_game_turn_extra PUBLIC include)
target_compile_features(srhd_game_turn_extra PUBLIC cxx_std_17)
target_link_libraries(srhd_game_turn_extra PUBLIC srhd_game_simulation srhd_core srhd_game srhd_resources)
target_compile_options(srhd_game_turn_extra PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_script_scr STATIC
  src/game/script/scr.cpp
)
target_include_directories(srhd_game_script_scr PUBLIC include)
target_compile_features(srhd_game_script_scr PUBLIC cxx_std_17)
target_compile_options(srhd_game_script_scr PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_config STATIC
  src/game/config/equipment_config.cpp
  src/game/config/hull_fragility.cpp
  src/game/config/hull_series.cpp
  src/game/config/micro_module.cpp
  src/game/config/names.cpp
  src/game/config/weapon_info.cpp
)
target_include_directories(srhd_game_config PUBLIC include)
target_compile_features(srhd_game_config PUBLIC cxx_std_17)
target_link_libraries(srhd_game_config PUBLIC srhd_resources srhd_game_item)
target_compile_options(srhd_game_config PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_space STATIC
  src/game/space/position.cpp
)
target_include_directories(srhd_game_space PUBLIC include)
target_compile_features(srhd_game_space PUBLIC cxx_std_17)
target_compile_options(srhd_game_space PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_travel STATIC
  src/game/travel/travel.cpp
)
target_include_directories(srhd_game_travel PUBLIC include)
target_compile_features(srhd_game_travel PUBLIC cxx_std_17)
target_link_libraries(srhd_game_travel PUBLIC srhd_game_space srhd_game_simulation)
target_compile_options(srhd_game_travel PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_item STATIC
  src/game/item/fragility.cpp
)
target_include_directories(srhd_game_item PUBLIC include)
target_compile_features(srhd_game_item PUBLIC cxx_std_17)
target_compile_options(srhd_game_item PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_arcade STATIC
  src/game/arcade/camera.cpp
  src/game/arcade/gai.cpp
  src/game/arcade/gai_cache.cpp
  src/game/arcade/gai_anim.cpp
  src/game/arcade/gai_compose.cpp
  src/game/arcade/gai_base_cache.cpp
  src/game/arcade/gai_decode.cpp
  src/game/arcade/journey.cpp
  src/game/arcade/session.cpp
  src/game/arcade/transition.cpp
  src/game/arcade/nav.cpp
  src/game/arcade/reward.cpp
  src/game/arcade/ship_assets.cpp
  src/game/arcade/hsai.cpp
  src/game/arcade/hsai_anim.cpp
  src/game/arcade/hsai_cache.cpp
  src/game/arcade/ship_animation.cpp
  src/game/arcade/compose_optin.cpp
  src/game/arcade/collision.cpp
  src/game/arcade/map.cpp
  src/game/arcade/map_cache.cpp
  src/game/arcade/map_raster.cpp
  src/game/arcade/sph.cpp
  src/game/arcade/world.cpp
)
target_include_directories(srhd_game_arcade PUBLIC include)
target_compile_features(srhd_game_arcade PUBLIC cxx_std_17)
target_link_libraries(srhd_game_arcade PUBLIC srhd_assets ZLIB::ZLIB)
target_compile_options(srhd_game_arcade PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_generation STATIC
  src/game/galaxy/generation.cpp
)
target_include_directories(srhd_game_generation PUBLIC include)
target_compile_features(srhd_game_generation PUBLIC cxx_std_17)
target_compile_options(srhd_game_generation PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_economy STATIC
  src/game/economy/economy.cpp
)
target_include_directories(srhd_game_economy PUBLIC include)
target_compile_features(srhd_game_economy PUBLIC cxx_std_17)
target_compile_options(srhd_game_economy PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_planet_battles STATIC
  src/game/planet_battles/planet_battles.cpp
)
target_include_directories(srhd_game_planet_battles PUBLIC include)
target_compile_features(srhd_game_planet_battles PUBLIC cxx_std_17)
target_link_libraries(srhd_game_planet_battles PUBLIC srhd_core)
target_compile_options(srhd_game_planet_battles PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_script_fun STATIC
  src/game/script_fun/script_fun.cpp
  src/game/script_fun/bridge.cpp
  src/game/script_fun/script_state_save.cpp
)
# D8d: the script state blob is a lot of straight-line code; -Os keeps the
# Vita binary inside the segment layout vita-elf-create accepts.
set_source_files_properties(src/game/script_fun/script_state_save.cpp
  PROPERTIES COMPILE_OPTIONS "-Os")
target_include_directories(srhd_game_script_fun PUBLIC include)
target_compile_features(srhd_game_script_fun PUBLIC cxx_std_17)
target_link_libraries(srhd_game_script_fun PUBLIC srhd_game_config srhd_game_space srhd_game_travel srhd_game_generation srhd_game_economy srhd_game_planet_battles)
target_compile_options(srhd_game_script_fun PRIVATE -Wall -Wextra -Wpedantic)


add_library(srhd_game_arcade_reward STATIC
  src/game/arcade/reward_delivery.cpp)
target_include_directories(srhd_game_arcade_reward PUBLIC include)
target_compile_features(srhd_game_arcade_reward PUBLIC cxx_std_17)
target_link_libraries(srhd_game_arcade_reward PUBLIC srhd_game_arcade srhd_game_script_fun srhd_script)
target_compile_options(srhd_game_arcade_reward PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_script_host STATIC
  src/game/script_host/script_host.cpp
)
target_include_directories(srhd_game_script_host PUBLIC include)
target_compile_features(srhd_game_script_host PUBLIC cxx_std_17)
target_link_libraries(srhd_game_script_host PUBLIC srhd_script srhd_game_runtime)
target_compile_options(srhd_game_script_host PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_script STATIC
  src/script/builtins.cpp
  src/script/expression.cpp
  src/script/lexer.cpp
  src/script/program.cpp
  src/script/value.cpp
)
target_include_directories(srhd_script PUBLIC include PRIVATE src/script)
target_compile_features(srhd_script PUBLIC cxx_std_17)
target_compile_options(srhd_script PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_runtime STATIC
  src/game/runtime/galaxy_runtime.cpp
)
target_include_directories(srhd_game_runtime PUBLIC include)
target_compile_features(srhd_game_runtime PUBLIC cxx_std_17)
target_link_libraries(srhd_game_runtime PUBLIC
  srhd_game_turn srhd_game_turn_extra srhd_game_galaxy srhd_game_save_state
  srhd_game_script_engine srhd_game srhd_core)
target_compile_options(srhd_game_runtime PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_script_engine STATIC
  src/game/script_engine/script_engine.cpp
)
target_include_directories(srhd_game_script_engine PUBLIC include)
target_compile_features(srhd_game_script_engine PUBLIC cxx_std_17)
target_link_libraries(srhd_game_script_engine PUBLIC
  srhd_game_script_scr srhd_game_script_fun srhd_script)
target_compile_options(srhd_game_script_engine PRIVATE -Wall -Wextra -Wpedantic)

add_library(srhd_game_session STATIC
  src/game/session/arcade_bridge.cpp
  src/game/session/ascii_keyboard.cpp
  src/game/session/game_session.cpp
  src/game/session/slice_save.cpp
  src/game/session/views.cpp
)
target_include_directories(srhd_game_session PUBLIC include)
target_compile_features(srhd_game_session PUBLIC cxx_std_17)
target_link_libraries(srhd_game_session PUBLIC
  srhd_game_runtime srhd_game_arcade srhd_game_arcade_reward
  srhd_game_script_fun srhd_game_travel srhd_game_generation srhd_ui_text
  srhd_game_save_manager)
target_compile_options(srhd_game_session PRIVATE -Wall -Wextra -Wpedantic)

if(NOT VITA)
  add_executable(srhd_pkg_inspect tools/pkg_inspect.cpp)
  target_link_libraries(srhd_pkg_inspect PRIVATE srhd_assets)
  target_compile_options(srhd_pkg_inspect PRIVATE -Wall -Wextra -Wpedantic)

  add_executable(srhd_slice_host tools/srhd_slice_host.cpp)
  target_link_libraries(srhd_slice_host PRIVATE srhd_assets)
  target_compile_options(srhd_slice_host PRIVATE -Wall -Wextra -Wpedantic)

  add_executable(srhd_pkg_extract tools/srhd_pkg_extract.cpp)
  target_link_libraries(srhd_pkg_extract PRIVATE srhd_assets)
  target_compile_options(srhd_pkg_extract PRIVATE -Wall -Wextra -Wpedantic)

  add_executable(srhd_script_symbols tools/srhd_script_symbols.cpp)
  target_link_libraries(srhd_script_symbols PRIVATE
    srhd_assets srhd_game_script_scr srhd_game_script_fun srhd_script)
  target_compile_options(srhd_script_symbols PRIVATE -Wall -Wextra -Wpedantic)

  add_executable(srhd_array_usage tools/srhd_array_usage.cpp)
  target_link_libraries(srhd_array_usage PRIVATE
    srhd_assets srhd_game_script_scr srhd_game_script_fun srhd_script)
  target_compile_options(srhd_array_usage PRIVATE -Wall -Wextra -Wpedantic)

  add_executable(srhd_script_coverage tools/srhd_script_coverage.cpp)
  target_link_libraries(srhd_script_coverage PRIVATE
    srhd_assets srhd_game_script_scr srhd_game_script_fun srhd_script)
  target_compile_options(srhd_script_coverage PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING AND NOT VITA)
  add_executable(package_reader_tests tests/package_reader_tests.cpp)
  target_link_libraries(package_reader_tests PRIVATE srhd_assets)
  target_compile_options(package_reader_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME package_reader_tests COMMAND package_reader_tests)

  add_executable(gi_decoder_tests tests/assets/gi_decoder_tests.cpp)
  target_link_libraries(gi_decoder_tests PRIVATE srhd_assets)
  target_compile_options(gi_decoder_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME gi_decoder_tests COMMAND gi_decoder_tests)

  add_executable(core_tests tests/core/core_tests.cpp)
  target_link_libraries(core_tests PRIVATE srhd_core)
  target_compile_options(core_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME core_tests COMMAND core_tests)

  add_executable(space_position_tests
    tests/game/space/space_position_tests.cpp)
  target_link_libraries(space_position_tests PRIVATE srhd_game_space)
  target_compile_options(space_position_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME space_position_tests COMMAND space_position_tests)

  add_executable(travel_simulation_tests
    tests/game/travel/travel_simulation_tests.cpp)
  target_link_libraries(travel_simulation_tests PRIVATE srhd_game_travel)
  target_compile_options(travel_simulation_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME travel_simulation_tests COMMAND travel_simulation_tests)

  add_executable(fragility_tests tests/game/item/fragility_tests.cpp)
  target_link_libraries(fragility_tests PRIVATE srhd_game_item)
  target_compile_options(fragility_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME fragility_tests COMMAND fragility_tests)

  add_executable(resources_tests tests/resources/resources_tests.cpp)
  target_link_libraries(resources_tests PRIVATE srhd_resources)
  target_compile_options(resources_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME resources_tests COMMAND resources_tests)

  add_executable(save_load_tests tests/game/save_load_tests.cpp)
  target_link_libraries(save_load_tests PRIVATE srhd_game)
  target_compile_options(save_load_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME save_load_tests COMMAND save_load_tests)

  add_executable(models_tests tests/game/models/models_tests.cpp)
  target_link_libraries(models_tests PRIVATE srhd_game_models)
  target_compile_options(models_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME models_tests COMMAND models_tests)

  add_executable(micro_module_tests tests/game/config/micro_module_tests.cpp)
  target_link_libraries(micro_module_tests PRIVATE srhd_game_config)
  target_compile_options(micro_module_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME micro_module_tests COMMAND micro_module_tests)

  add_executable(menu_tests tests/ui/menu_tests.cpp)
  target_link_libraries(menu_tests PRIVATE srhd_ui_menu)
  target_compile_options(menu_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME menu_tests COMMAND menu_tests)

  add_executable(layout_tests tests/ui/layout_tests.cpp)
  target_link_libraries(layout_tests PRIVATE srhd_ui_layout)
  target_compile_options(layout_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME layout_tests COMMAND layout_tests)

  add_executable(ui_screens_tests tests/ui/screens_tests.cpp)
  target_link_libraries(ui_screens_tests PRIVATE srhd_ui_text)
  target_compile_options(ui_screens_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME ui_screens_tests COMMAND ui_screens_tests)

  add_executable(font_tests tests/ui/font_tests.cpp)
  target_link_libraries(font_tests PRIVATE srhd_ui_text)
  target_compile_options(font_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME font_tests COMMAND font_tests)

  add_executable(overlay_tests tests/ui/overlay_tests.cpp)
  target_link_libraries(overlay_tests PRIVATE srhd_ui_overlay)
  target_compile_options(overlay_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME overlay_tests COMMAND overlay_tests)

  add_executable(hull_series_tests tests/game/config/hull_series_tests.cpp)
  target_link_libraries(hull_series_tests PRIVATE srhd_game_config)
  target_compile_options(hull_series_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME hull_series_tests COMMAND hull_series_tests)

  add_executable(equipment_config_tests
    tests/game/config/equipment_config_tests.cpp)
  target_link_libraries(equipment_config_tests PRIVATE srhd_game_config)
  target_compile_options(equipment_config_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME equipment_config_tests COMMAND equipment_config_tests)

  add_executable(planet_battles_tests
    tests/game/planet_battles/planet_battles_tests.cpp)
  target_link_libraries(planet_battles_tests PRIVATE
    srhd_game_planet_battles srhd_game_script_fun srhd_script srhd_game_config
    srhd_game_space srhd_game_travel srhd_game_generation srhd_game_economy
    srhd_game_models srhd_game_item srhd_core)
  target_compile_options(planet_battles_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME planet_battles_tests COMMAND planet_battles_tests)

  add_executable(hull_fragility_tests tests/game/config/hull_fragility_tests.cpp)
  target_link_libraries(hull_fragility_tests PRIVATE srhd_game_config)
  target_compile_options(hull_fragility_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME hull_fragility_tests COMMAND hull_fragility_tests)

  add_executable(arcade_gai_tests tests/game/arcade/gai_tests.cpp)
  target_link_libraries(arcade_gai_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_gai_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_gai_tests COMMAND arcade_gai_tests)

  add_executable(arcade_journey_tests tests/game/arcade/journey_tests.cpp)
  target_link_libraries(arcade_journey_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_journey_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_journey_tests COMMAND arcade_journey_tests)

  add_executable(arcade_session_tests tests/game/arcade/session_tests.cpp)
  target_link_libraries(arcade_session_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_session_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_session_tests COMMAND arcade_session_tests)

  add_executable(arcade_reward_tests tests/game/arcade/reward_tests.cpp)
  target_link_libraries(arcade_reward_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_reward_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_reward_tests COMMAND arcade_reward_tests)

  add_executable(arcade_gai_cache_tests tests/game/arcade/gai_cache_tests.cpp)
  target_link_libraries(arcade_gai_cache_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_gai_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_gai_cache_tests COMMAND arcade_gai_cache_tests)

  add_executable(arcade_gai_anim_tests tests/game/arcade/gai_anim_tests.cpp)
  target_link_libraries(arcade_gai_anim_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_gai_anim_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_gai_anim_tests COMMAND arcade_gai_anim_tests)

  add_executable(arcade_reward_delivery_tests tests/game/arcade/reward_delivery_tests.cpp)
  target_link_libraries(arcade_reward_delivery_tests PRIVATE srhd_game_arcade_reward)
  target_compile_options(arcade_reward_delivery_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_reward_delivery_tests COMMAND arcade_reward_delivery_tests)

  add_executable(arcade_map_cache_tests tests/game/arcade/map_cache_tests.cpp)
  target_link_libraries(arcade_map_cache_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_map_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_map_cache_tests COMMAND arcade_map_cache_tests)

  add_executable(arcade_map_raster_tests tests/game/arcade/map_raster_tests.cpp)
  target_link_libraries(arcade_map_raster_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_map_raster_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_map_raster_tests COMMAND arcade_map_raster_tests)

  add_executable(arcade_gai_compose_tests tests/game/arcade/gai_compose_tests.cpp)
  target_link_libraries(arcade_gai_compose_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_gai_compose_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_gai_compose_tests COMMAND arcade_gai_compose_tests)

  add_executable(arcade_ship_assets_tests tests/game/arcade/ship_assets_tests.cpp)
  target_link_libraries(arcade_ship_assets_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_ship_assets_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_ship_assets_tests COMMAND arcade_ship_assets_tests)

  add_executable(arcade_hsai_tests tests/game/arcade/hsai_tests.cpp)
  target_link_libraries(arcade_hsai_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_hsai_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_hsai_tests COMMAND arcade_hsai_tests)

  add_executable(arcade_hsai_anim_tests tests/game/arcade/hsai_anim_tests.cpp)
  target_link_libraries(arcade_hsai_anim_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_hsai_anim_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_hsai_anim_tests COMMAND arcade_hsai_anim_tests)

  add_executable(arcade_hsai_cache_tests tests/game/arcade/hsai_cache_tests.cpp)
  target_link_libraries(arcade_hsai_cache_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_hsai_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_hsai_cache_tests COMMAND arcade_hsai_cache_tests)

  add_executable(arcade_ship_animation_tests tests/game/arcade/ship_animation_tests.cpp)
  target_link_libraries(arcade_ship_animation_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_ship_animation_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_ship_animation_tests COMMAND arcade_ship_animation_tests)

  add_executable(arcade_shield_tests tests/game/arcade/shield_tests.cpp)
  target_link_libraries(arcade_shield_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_shield_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_shield_tests COMMAND arcade_shield_tests)

  add_executable(arcade_weapon_charge_tests tests/game/arcade/weapon_charge_tests.cpp)
  target_link_libraries(arcade_weapon_charge_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_weapon_charge_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_weapon_charge_tests COMMAND arcade_weapon_charge_tests)

  add_executable(arcade_weapon_recharge_tests tests/game/arcade/weapon_recharge_tests.cpp)
  target_link_libraries(arcade_weapon_recharge_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_weapon_recharge_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_weapon_recharge_tests COMMAND arcade_weapon_recharge_tests)

  add_executable(arcade_compose_optin_tests tests/game/arcade/compose_optin_tests.cpp)
  target_link_libraries(arcade_compose_optin_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_compose_optin_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_compose_optin_tests COMMAND arcade_compose_optin_tests)

  add_executable(arcade_gai_base_cache_tests tests/game/arcade/gai_base_cache_tests.cpp)
  target_link_libraries(arcade_gai_base_cache_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_gai_base_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_gai_base_cache_tests COMMAND arcade_gai_base_cache_tests)

  add_executable(arcade_transition_state_tests
    tests/game/arcade/transition_state_tests.cpp)
  target_link_libraries(arcade_transition_state_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_transition_state_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_transition_state_tests COMMAND arcade_transition_state_tests)

  add_executable(arcade_transition_tests tests/game/arcade/transition_tests.cpp)
  target_link_libraries(arcade_transition_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_transition_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_transition_tests COMMAND arcade_transition_tests)

  add_executable(arcade_nav_tests tests/game/arcade/nav_tests.cpp)
  target_link_libraries(arcade_nav_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_nav_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_nav_tests COMMAND arcade_nav_tests)

  add_executable(arcade_camera_tests tests/game/arcade/camera_tests.cpp)
  target_link_libraries(arcade_camera_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_camera_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_camera_tests COMMAND arcade_camera_tests)

  add_executable(arcade_ai_tests tests/game/arcade/ai_tests.cpp)
  target_link_libraries(arcade_ai_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_ai_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_ai_tests COMMAND arcade_ai_tests)

  add_executable(arcade_weapons_tests tests/game/arcade/weapons_tests.cpp)
  target_link_libraries(arcade_weapons_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_weapons_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_weapons_tests COMMAND arcade_weapons_tests)

  add_executable(arcade_collision_tests tests/game/arcade/collision_tests.cpp)
  target_link_libraries(arcade_collision_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_collision_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_collision_tests COMMAND arcade_collision_tests)

  add_executable(arcade_world_tests tests/game/arcade/world_tests.cpp)
  target_link_libraries(arcade_world_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_world_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_world_tests COMMAND arcade_world_tests)

  add_executable(arcade_map_tests tests/game/arcade/map_tests.cpp)
  target_link_libraries(arcade_map_tests PRIVATE srhd_game_arcade)
  target_compile_options(arcade_map_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME arcade_map_tests COMMAND arcade_map_tests)

  add_executable(generation_tests tests/game/galaxy/generation_tests.cpp)
  target_link_libraries(generation_tests PRIVATE srhd_game_generation)
  target_compile_options(generation_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME generation_tests COMMAND generation_tests)

  add_executable(economy_tests tests/game/economy/economy_tests.cpp)
  target_link_libraries(economy_tests PRIVATE srhd_game_economy)
  target_compile_options(economy_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME economy_tests COMMAND economy_tests)

  add_executable(galaxy_bridge_tests tests/game/script_fun/bridge_tests.cpp)
  target_link_libraries(galaxy_bridge_tests PRIVATE srhd_game_script_fun srhd_script)
  target_compile_options(galaxy_bridge_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME galaxy_bridge_tests COMMAND galaxy_bridge_tests)

  add_executable(galaxy_tests tests/game/galaxy/galaxy_tests.cpp)
  target_link_libraries(galaxy_tests PRIVATE srhd_game_galaxy)
  target_compile_options(galaxy_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME galaxy_tests COMMAND galaxy_tests)

  add_executable(combat_status_tests tests/game/combat/combat_status_tests.cpp)
  target_link_libraries(combat_status_tests PRIVATE srhd_game_combat)
  target_compile_options(combat_status_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME combat_status_tests COMMAND combat_status_tests)

  add_executable(weapon_damage_tests tests/game/combat/weapon_damage_tests.cpp)
  target_link_libraries(weapon_damage_tests PRIVATE srhd_game_combat)
  target_compile_options(weapon_damage_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME weapon_damage_tests COMMAND weapon_damage_tests)

  add_executable(turn_core_tests tests/game/simulation/turn_core_tests.cpp)
  target_link_libraries(turn_core_tests PRIVATE srhd_game_simulation)
  target_compile_options(turn_core_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME turn_core_tests COMMAND turn_core_tests)

  add_executable(ai_orders_tests tests/game/simulation/ai_orders_tests.cpp)
  target_link_libraries(ai_orders_tests PRIVATE srhd_game_simulation)
  target_compile_options(ai_orders_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME ai_orders_tests COMMAND ai_orders_tests)

  add_executable(liberation_group_tests tests/game/simulation/liberation_group_tests.cpp)
  target_link_libraries(liberation_group_tests PRIVATE srhd_game_simulation)
  target_compile_options(liberation_group_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME liberation_group_tests COMMAND liberation_group_tests)

  add_executable(quest_parser_tests tests/game/quests/quest_parser_tests.cpp)
  target_link_libraries(quest_parser_tests PRIVATE srhd_game_quests)
  target_compile_options(quest_parser_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME quest_parser_tests COMMAND quest_parser_tests)

  add_executable(completion_tests tests/game/quests/completion_tests.cpp)
  target_link_libraries(completion_tests PRIVATE srhd_game_quests)
  target_compile_options(completion_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME completion_tests COMMAND completion_tests)

  add_executable(calc_parse_tests tests/game/quests/calc_parse_tests.cpp)
  target_link_libraries(calc_parse_tests PRIVATE srhd_game_quests)
  target_compile_options(calc_parse_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME calc_parse_tests COMMAND calc_parse_tests)

  add_executable(save_state_tests tests/game/save_state/save_state_tests.cpp)
  target_link_libraries(save_state_tests PRIVATE srhd_game_save_state)
  target_compile_options(save_state_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME save_state_tests COMMAND save_state_tests)

  add_executable(save_manager_tests tests/game/save_manager/save_manager_tests.cpp)
  target_link_libraries(save_manager_tests PRIVATE srhd_game_save_manager)
  target_compile_options(save_manager_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME save_manager_tests COMMAND save_manager_tests)

  add_executable(config_tests tests/ui/config/config_tests.cpp)
  target_link_libraries(config_tests PRIVATE srhd_ui_config)
  target_compile_options(config_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME config_tests COMMAND config_tests)

  foreach(test_name control_tests events_tests screens_tests timers_tests)
    add_executable(${test_name} tests/ui/input/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE srhd_ui_input)
    target_compile_options(${test_name} PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME ${test_name} COMMAND ${test_name})
  endforeach()

  add_executable(robot_completion_tests tests/game/robot/completion_tests.cpp)
  target_link_libraries(robot_completion_tests PRIVATE srhd_game_robot)
  target_compile_options(robot_completion_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME robot_completion_tests COMMAND robot_completion_tests)

  foreach(test_name robot_map_tests map_selection_tests bridge_tests)
    add_executable(${test_name} tests/game/robot/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE srhd_game_robot)
    target_compile_options(${test_name} PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME ${test_name} COMMAND ${test_name})
  endforeach()

  foreach(test_name galaxy_turn_tests star_turn_tests)
    add_executable(${test_name} tests/game/turn/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE srhd_game_turn)
    target_compile_options(${test_name} PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME ${test_name} COMMAND ${test_name})
  endforeach()

  add_executable(combat_schedule_tests tests/game/combat_schedule/combat_schedule_tests.cpp)
  target_link_libraries(combat_schedule_tests PRIVATE srhd_game_combat_schedule)
  target_compile_options(combat_schedule_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME combat_schedule_tests COMMAND combat_schedule_tests)

  add_executable(galaxy_runtime_tests tests/game/runtime/galaxy_runtime_tests.cpp)
  target_link_libraries(galaxy_runtime_tests PRIVATE srhd_game_runtime)
  target_compile_options(galaxy_runtime_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME galaxy_runtime_tests COMMAND galaxy_runtime_tests)

  add_executable(turn_extra_tests tests/game/turn_extra/turn_extra_tests.cpp)
  target_link_libraries(turn_extra_tests PRIVATE srhd_game_turn_extra)
  target_compile_options(turn_extra_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME turn_extra_tests COMMAND turn_extra_tests)

  add_executable(session_tests tests/game/session/session_tests.cpp)
  target_link_libraries(session_tests PRIVATE srhd_game_session)
  target_compile_options(session_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME session_tests COMMAND session_tests)

  add_executable(session_view_tests tests/game/session/session_view_tests.cpp)
  target_link_libraries(session_view_tests PRIVATE srhd_game_session)
  target_compile_options(session_view_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME session_view_tests COMMAND session_view_tests)

  add_executable(slice_save_tests tests/game/session/slice_save_tests.cpp)
  target_link_libraries(slice_save_tests PRIVATE srhd_game_session)
  target_compile_options(slice_save_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME slice_save_tests COMMAND slice_save_tests)

  add_executable(script_tests tests/script/script_tests.cpp)
  target_link_libraries(script_tests PRIVATE srhd_script)
  target_compile_options(script_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME script_tests COMMAND script_tests)

  add_executable(script_array_tests tests/script/script_array_tests.cpp)
  target_link_libraries(script_array_tests PRIVATE srhd_script)
  target_compile_options(script_array_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME script_array_tests COMMAND script_array_tests)

  add_executable(script_function_tests tests/script/script_function_tests.cpp)
  target_link_libraries(script_function_tests PRIVATE srhd_script)
  target_compile_options(script_function_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME script_function_tests COMMAND script_function_tests)

  add_executable(script_host_tests tests/game/script_host/script_host_tests.cpp)
  target_link_libraries(script_host_tests PRIVATE srhd_game_script_host)
  target_compile_options(script_host_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME script_host_tests COMMAND script_host_tests)

  add_executable(script_engine_tests tests/game/script_engine/script_engine_tests.cpp)
  target_link_libraries(script_engine_tests PRIVATE
    srhd_game_script_engine srhd_game_runtime)
  target_compile_options(script_engine_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME script_engine_tests COMMAND script_engine_tests)

  add_executable(scr_tests tests/game/script/scr/scr_tests.cpp)
  target_link_libraries(scr_tests PRIVATE srhd_game_script_scr)
  target_compile_options(scr_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME scr_tests COMMAND scr_tests)

  add_executable(script_fun_tests tests/game/script_fun/script_fun_tests.cpp)
  target_link_libraries(script_fun_tests PRIVATE
    srhd_game_script_fun
    srhd_game_script_scr
    srhd_script)
  target_compile_options(script_fun_tests PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME script_fun_tests COMMAND script_fun_tests)
endif()

if(VITA)
  include("${VITASDK}/share/vita.cmake" REQUIRED)

  find_program(PSP2CGC NAMES psp2cgc HINTS
    /home/ing156/projects/maxPayne2VitaPC/local/sony-sdk/bin)
  if(NOT PSP2CGC)
    message(FATAL_ERROR "psp2cgc not found: pass -DPSP2CGC=/path/to/psp2cgc")
  endif()

  set(SRHD_SHADERS srhd_sprite_v srhd_texture_f srhd_clear_v srhd_clear_f)
  set(SRHD_GXP_FILES)
  set(SRHD_VPK_FILES)
  foreach(shader IN LISTS SRHD_SHADERS)
    if(shader MATCHES "_v$")
      set(profile sce_vp_psp2)
    else()
      set(profile sce_fp_psp2)
    endif()
    set(gxp "${CMAKE_CURRENT_BINARY_DIR}/shaders/${shader}.gxp")
    add_custom_command(
      OUTPUT "${gxp}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory
              "${CMAKE_CURRENT_BINARY_DIR}/shaders"
      COMMAND "${PSP2CGC}" -profile "${profile}" -entry main -o "${gxp}"
              "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}.cg"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}.cg"
      COMMENT "Compiling ${shader}.cg with psp2cgc"
      VERBATIM
    )
    list(APPEND SRHD_GXP_FILES "${gxp}")
    list(APPEND SRHD_VPK_FILES FILE "${gxp}" "shaders/${shader}.gxp")
  endforeach()
  add_custom_target(srhd_shaders ALL DEPENDS ${SRHD_GXP_FILES})

  add_executable(srhd_vita_slice
    tools/srhd_vita_slice.cpp
    src/render/gxm_renderer.cpp
  )
  target_include_directories(srhd_vita_slice PRIVATE include)
  target_compile_features(srhd_vita_slice PRIVATE cxx_std_17)
  target_compile_options(srhd_vita_slice PRIVATE -Wall -Wextra -Wpedantic -fexceptions)
  # Align the load segments to 256 KiB: vita-elf-create appends SCE module data
  # to the end of the read/execute segment, and with 64 KiB pages the next
  # read/write segment can land within that data once the binary grows, which it
  # reports as "segment 1 overlaps".
  target_link_options(srhd_vita_slice PRIVATE -Wl,-z,max-page-size=0x10000)
  target_link_libraries(srhd_vita_slice PRIVATE
    srhd_assets
    srhd_ui_overlay
    srhd_ui_text
    srhd_ui_input
    srhd_ui_layout
    srhd_ui_menu
    srhd_game_script_host
    srhd_game_script_scr
    srhd_game_script_fun
    srhd_game_script_engine
    srhd_game_arcade
    srhd_game_arcade_reward
    SceGxm_stub
    SceDisplay_stub
    SceCtrl_stub
    SceIofilemgr_stub
    ScePower_stub
    m
  )
  add_dependencies(srhd_vita_slice srhd_shaders)

  vita_create_self(srhd_vita_slice.self srhd_vita_slice UNSAFE)
  unset(VITA_PACK_VPK_FLAGS CACHE)
  vita_create_vpk(srhd_vita_slice.vpk SRHD00001 srhd_vita_slice.self
    VERSION "01.00"
    NAME "Space Rangers GXM Slice"
    ${SRHD_VPK_FILES}
  )

  # The playable vertical slice: its own binary and its own VPK, so the
  # existing srhd_vita_slice target and its package stay exactly as they are.
  add_executable(srhd_vita_game
    tools/srhd_vita_game.cpp
    src/render/gxm_renderer.cpp
  )
  target_include_directories(srhd_vita_game PRIVATE include)
  target_compile_features(srhd_vita_game PRIVATE cxx_std_17)
  target_compile_options(srhd_vita_game PRIVATE -Wall -Wextra -Wpedantic -fexceptions)
  target_link_options(srhd_vita_game PRIVATE -Wl,-z,max-page-size=0x10000)
  target_link_libraries(srhd_vita_game PRIVATE
    srhd_game_session
    srhd_ui_text
    SceGxm_stub
    SceDisplay_stub
    SceCtrl_stub
    SceTouch_stub
    SceIofilemgr_stub
    ScePower_stub
    m
  )
  add_dependencies(srhd_vita_game srhd_shaders)

  vita_create_self(srhd_vita_game.self srhd_vita_game UNSAFE)
  # vita_create_vpk appends its flags to VITA_PACK_VPK_FLAGS and
  # VITA_MKSFOEX_FLAGS in the calling scope as well as in the cache, so the
  # flags of the slice package above would leak into this one and hand
  # vita-pack-vpk every shader twice.  Both scopes are cleared before and after
  # this package; the slice package is built before this block and is not
  # affected.
  foreach(flag_variable VITA_PACK_VPK_FLAGS VITA_MKSFOEX_FLAGS)
    unset(${flag_variable})
    unset(${flag_variable} CACHE)
  endforeach()
  vita_create_vpk(srhd_vita_game.vpk SRHD00002 srhd_vita_game.self
    VERSION "01.00"
    NAME "Space Rangers Playable Slice"
    ${SRHD_VPK_FILES}
  )
  foreach(flag_variable VITA_PACK_VPK_FLAGS VITA_MKSFOEX_FLAGS)
    unset(${flag_variable})
    unset(${flag_variable} CACHE)
  endforeach()
endif()
