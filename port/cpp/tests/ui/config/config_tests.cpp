#include "srhd/ui/config/config.hpp"

#include <cmath>
#include <cstdio>
#include <exception>
#include <functional>
#include <string>
#include <vector>

namespace {

using namespace srhd::ui::config;
using srhd::resources::ConfigTree;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

template <typename Exception, typename Action>
void expect_throw(Action action, const std::string& description) {
  try {
    action();
  } catch (const Exception& error) {
    check(true, description);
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

template <typename Exception>
std::string error_message(const std::function<void()>& action) {
  try {
    action();
  } catch (const Exception& error) {
    return error.what();
  }
  return {};
}

std::string narrow(std::wstring_view text) {
  return std::string(text.begin(), text.end());
}

struct NamedKind {
  const wchar_t* name;
  ControlKind kind;
};

const std::vector<NamedKind> kNamedKinds = {
    {L"Panel", ControlKind::kPanel},
    {L"PanelScrollBar", ControlKind::kPanelScrollBar},
    {L"Window", ControlKind::kWindow},
    {L"SimpleImage", ControlKind::kSimpleImage},
    {L"TransImage", ControlKind::kTransImage},
    {L"AlphaImage", ControlKind::kAlphaImage},
    {L"RotateImage", ControlKind::kRotateImage},
    {L"RotateImage2", ControlKind::kRotateImage2},
    {L"RotateImage5", ControlKind::kRotateImage5},
    {L"RotateImageGAI", ControlKind::kRotateImageGAI},
    {L"Image", ControlKind::kImage},
    {L"InfiniteImage", ControlKind::kInfiniteImage},
    {L"AImage", ControlKind::kAImage},
    {L"GI", ControlKind::kGI},
    {L"GAI", ControlKind::kGAI},
    {L"GAIFile", ControlKind::kGAIFile},
    {L"MultiImage", ControlKind::kMultiImage},
    {L"Door", ControlKind::kDoor},
    {L"SimpleButton", ControlKind::kSimpleButton},
    {L"TextButton", ControlKind::kTextButton},
    {L"GraphButton", ControlKind::kGraphButton},
    {L"Zone", ControlKind::kZone},
    {L"Label", ControlKind::kLabel},
    {L"Edit", ControlKind::kEdit},
    {L"ScrollBar", ControlKind::kScrollBar},
    {L"CountBar", ControlKind::kCountBar},
    {L"SBPath", ControlKind::kSBPath},
    {L"StatusBar", ControlKind::kStatusBar},
    {L"Planet", ControlKind::kPlanet},
    {L"PlanetButton", ControlKind::kPlanetButton},
    {L"CheckBox", ControlKind::kCheckBox},
    {L"RadioGroup", ControlKind::kRadioGroup},
    {L"Grid", ControlKind::kGrid},
    {L"Line", ControlKind::kLine},
    {L"Circle", ControlKind::kCircle},
    {L"Frame", ControlKind::kFrame},
    {L"ShrLight", ControlKind::kShrLight},
    {L"GraphBuf", ControlKind::kGraphBuf},
    {L"StarField", ControlKind::kStarField},
    {L"StarFieldM", ControlKind::kStarFieldM},
    {L"StarFieldImg", ControlKind::kStarFieldImg},
    {L"SpaceCircle", ControlKind::kSpaceCircle},
    {L"SpaceImg", ControlKind::kSpaceImg},
    {L"PolyLine", ControlKind::kPolyLine},
    {L"XviD", ControlKind::kXviD},
};

void test_control_kinds() {
  check(kNamedKinds.size() == 45, "45 factory names in reference table");
  for (std::size_t index = 0; index < kNamedKinds.size(); ++index) {
    const auto& entry = kNamedKinds[index];
    const auto parsed = control_kind_from_name(entry.name);
    check(parsed.has_value() && *parsed == entry.kind,
          std::string("control kind ") + narrow(entry.name));
    check(static_cast<std::uint8_t>(entry.kind) == index,
          std::string("control kind ordinal ") + narrow(entry.name));
    check(control_kind_name(entry.kind) == entry.name,
          std::string("control kind reverse ") + narrow(entry.name));
  }
  for (const wchar_t* unknown : {L"", L"panel", L"Panel ", L" Pane", L"Pane",
                                 L"Graphbutton", L"XVID", L"None",
                                 L"RotateImageGai", L"Scrollbar"}) {
    check(!control_kind_from_name(unknown).has_value(),
          std::string("unknown control kind ") + narrow(unknown));
  }
}

void test_enabled_and_enums() {
  for (const wchar_t* enabled :
       {L"Yes", L"yes", L"True", L"true", L"TRUE", L"1"}) {
    check(parse_enabled_name_gi(enabled),
          std::string("enabled ") + narrow(enabled));
  }
  for (const wchar_t* disabled : {L"No", L"no", L"False", L"false", L"FALSE",
                                  L"0", L"", L" Yes", L"Yes ", L"yes\r",
                                  L"TrUe", L"2", L"-1"}) {
    check(!parse_enabled_name_gi(disabled),
          std::string("disabled ") + narrow(disabled));
  }

  check(parse_image_kind_x_name(L"LeftFill") == ImageKindX::kLeftFill, "ikx left fill");
  check(parse_image_kind_x_name(L"CenterFill") == ImageKindX::kCenterFill, "ikx center fill");
  check(parse_image_kind_x_name(L"RightFill") == ImageKindX::kRightFill, "ikx right fill");
  check(parse_image_kind_x_name(L"Left") == ImageKindX::kLeft, "ikx left");
  check(parse_image_kind_x_name(L"Center") == ImageKindX::kCenter, "ikx center");
  check(parse_image_kind_x_name(L"Right") == ImageKindX::kRight, "ikx right");

  check(parse_image_kind_y_name(L"TopFill") == ImageKindY::kTopFill, "iky top fill");
  check(parse_image_kind_y_name(L"CenterFill") == ImageKindY::kCenterFill, "iky center fill");
  check(parse_image_kind_y_name(L"BottomFill") == ImageKindY::kBottomFill, "iky bottom fill");
  check(parse_image_kind_y_name(L"Top") == ImageKindY::kTop, "iky top");
  check(parse_image_kind_y_name(L"Center") == ImageKindY::kCenter, "iky center");
  check(parse_image_kind_y_name(L"Bottom") == ImageKindY::kBottom, "iky bottom");

  check(parse_text_align_x_name(L"Left") == TextAlignX::kLeft, "tax left");
  check(parse_text_align_x_name(L"Center") == TextAlignX::kCenter, "tax center");
  check(parse_text_align_x_name(L"Right") == TextAlignX::kRight, "tax right");
  check(parse_text_align_x_name(L"Auto") == TextAlignX::kAuto, "tax auto");

  check(parse_text_align_y_name(L"Top") == TextAlignY::kTop, "tay top");
  check(parse_text_align_y_name(L"Center") == TextAlignY::kCenter, "tay center");
  check(parse_text_align_y_name(L"CenterEx") == TextAlignY::kCenterEx, "tay center ex");
  check(parse_text_align_y_name(L"Bottom") == TextAlignY::kBottom, "tay bottom");
  check(parse_text_align_y_name(L"Auto") == TextAlignY::kAuto, "tay auto");

  check(static_cast<std::uint8_t>(ImageKindX::kRight) == 5, "ikx ordinals");
  check(static_cast<std::uint8_t>(ImageKindY::kBottom) == 5, "iky ordinals");
  check(static_cast<std::uint8_t>(TextAlignX::kAuto) == 3, "tax ordinals");
  check(static_cast<std::uint8_t>(TextAlignY::kAuto) == 4, "tay ordinals");

  expect_throw<UiConfigError>([&] { parse_image_kind_x_name(L"left"); }, "ikx rejects lowercase");
  expect_throw<UiConfigError>([&] { parse_image_kind_x_name(L""); }, "ikx rejects empty");
  expect_throw<UiConfigError>([&] { parse_image_kind_y_name(L"Middle"); }, "iky rejects unknown");
  expect_throw<UiConfigError>([&] { parse_text_align_x_name(L"auto"); }, "tax rejects lowercase");
  expect_throw<UiConfigError>([&] { parse_text_align_y_name(L"CenterEX"); }, "tay rejects case mismatch");

  check(error_message<UiConfigError>([&] { parse_image_kind_x_name(L"left"); }) ==
            "GetITDXbyNameGI. name=left",
        "ikx error message");
  check(error_message<UiConfigError>([&] { parse_image_kind_y_name(L"Middle"); }) ==
            "GetITDYbyNameGI. name=Middle",
        "iky error message");
  check(error_message<UiConfigError>([&] { parse_text_align_x_name(L"x"); }) ==
            "GetTTAXbyNameGI. name=x",
        "tax error message");
  check(error_message<UiConfigError>([&] { parse_text_align_y_name(L"x"); }) ==
            "GetTTAYbyNameGI. name=x",
        "tay error message");
}

void test_geometry_parsers() {
  check(get_color(L"1,2,3") == 0x010203u, "color packs bytes");
  check(get_color(L"300,257,-1,99") == 0x2C01FFu, "color uses low bytes and ignores extras");
  expect_throw<UiConfigError>([&] { get_color(L"1,2"); }, "color needs three parts");
  expect_throw<UiConfigError>([&] { get_color(L""); }, "color rejects empty");
  check(error_message<UiConfigError>([&] { get_color(L"1,2"); }) ==
            "GetColorGI. color=1,2",
        "color error message");

  check(get_point(L"1,2") == (UiPoint{1, 2}), "point parses pair");
  check(get_point(L" -3, 4, 5 ") == (UiPoint{-3, 4}), "point trims and ignores extras");
  expect_throw<UiConfigError>([&] { get_point(L"12"); }, "point needs two parts");
  expect_throw<UiConfigError>([&] { get_point(L"a,2"); }, "point rejects invalid integer");
  check(error_message<UiConfigError>([&] { get_point(L"12"); }) ==
            "GetPointGI. tstr=12",
        "point error message");

  const auto float_point = get_float_point(L" 1.5 , -2.25 , 7");
  check(std::fabs(float_point.x - 1.5f) < 1e-6f, "float point x");
  check(std::fabs(float_point.y + 2.25f) < 1e-6f, "float point y");
  const auto comma_point = get_float_point(L"1,5");
  check(std::fabs(comma_point.x - 1.0f) < 1e-6f &&
            std::fabs(comma_point.y - 5.0f) < 1e-6f,
        "float point comma is a separator");
  expect_throw<UiConfigError>([&] { get_float_point(L"3"); }, "float point needs two parts");

  check(get_rect(L"1,2,3,4") == (UiRect{1, 2, 3, 4}), "rect parses quartet");
  check(get_rect(L"-1, 2, -3, 4, 5") == (UiRect{-1, 2, -3, 4}), "rect ignores extras");
  expect_throw<UiConfigError>([&] { get_rect(L"1,2,3"); }, "rect needs four parts");
  check(error_message<UiConfigError>([&] { get_rect(L"1,2"); }) ==
            "GetRectGI. tstr=1,2",
        "rect error message");

  check(parse_auto_geometry_flags_gi(L"pos") == 1, "auto geometry pos");
  check(parse_auto_geometry_flags_gi(L"size") == 2, "auto geometry size");
  check(parse_auto_geometry_flags_gi(L" POS , SIZE ") == 3, "auto geometry trimmed lowercase");
  check(parse_auto_geometry_flags_gi(L"pos, junk, size") == 3, "auto geometry ignores unknown");
  check(parse_auto_geometry_flags_gi(L"") == 0, "auto geometry empty");
  check(parse_auto_geometry_flags_gi(L"position, mysize") == 0, "auto geometry no substrings");
}

void test_break_signal() {
  expect_throw<BreakUiMessage>([&] { break_ui_message(); }, "break signal type");
  check(error_message<BreakUiMessage>([&] { break_ui_message(); }) == "No error",
        "break signal message");
  try {
    break_ui_message();
  } catch (const std::exception& error) {
    check(true, "break signal is a std::exception");
  }
}

void test_control_block() {
  ConfigTree block;
  block.add_param("Style", "Styles/Panel");
  block.add_param("Pos", "1,2,3,w");
  block.add_param("PosZ", "-4");
  block.add_param("Size", "64,32");
  block.add_param("Sme", "0,5");
  block.add_param("Name", "  RootPanel  ");
  block.add_param("Help", "  HelpKey ");
  block.add_param("Active", "False");
  block.add_param("MouseBlocking", "Yes");
  block.add_param("MouseBlockingTest", "true");
  block.add_param("ScrollUpdate", "1");
  block.add_param("MVUpdate", "TRUE");
  block.add_param("PosAutoCorrection", "yes");
  block.add_param("PosAutoCorrectionXCoef", "1.25");
  block.add_param("PosAutoCorrectionYCoef", "-0.5");

  const ControlConfig config = parse_control_block(block);
  check(config.has_style && config.style == "Styles/Panel", "control style");
  check(config.has_pos && config.pos_x == 1 && config.pos_y == 2, "control pos pair");
  check(config.has_pos_depth_name && config.pos_depth_name == L"3", "control pos depth name");
  check(config.pos_depth.has_value() && *config.pos_depth == 3, "control pos depth value");
  check(config.position_mode_w, "control pos w flag");
  check(config.has_pos_z && config.pos_z_name == L"-4" && config.pos_z == -4,
        "control pos z");
  check(config.has_size && config.size == (UiPoint{64, 32}), "control size");
  check(config.has_sme && config.origin == (UiPoint{0, 5}), "control sme");
  check(config.has_name && config.name == L"RootPanel", "control name trimmed");
  check(config.has_help && config.help == L"HelpKey", "control help trimmed");
  check(config.has_active && !config.active, "control active false");
  check(config.has_mouse_blocking && config.mouse_blocking, "control mouse blocking");
  check(config.has_mouse_blocking_test && config.mouse_blocking_test,
        "control mouse blocking test");
  check(config.has_scroll_update && config.scroll_update, "control scroll update");
  check(config.has_mv_update && config.mv_update, "control mv update");
  check(config.has_pos_auto_correction && config.pos_auto_correction,
        "control pos auto correction");
  check(config.has_pos_auto_correction_x_coef &&
            std::fabs(config.pos_auto_correction_x_coef - 1.25f) < 1e-6f,
        "control auto correction x");
  check(config.has_pos_auto_correction_y_coef &&
            std::fabs(config.pos_auto_correction_y_coef + 0.5f) < 1e-6f,
        "control auto correction y");

  ConfigTree minimal;
  const ControlConfig defaults = parse_control_block(minimal);
  check(defaults.active && !defaults.has_active, "control active defaults true");
  check(!defaults.has_pos && !defaults.has_style && !defaults.has_name,
        "control absent parameters");
  check(defaults.name.empty() && defaults.size == (UiPoint{0, 0}),
        "control empty values");

  ConfigTree partial;
  partial.add_param("Pos", "5");
  partial.add_param("Active", "false");
  partial.add_param("MouseBlocking", "no");
  const ControlConfig partial_config = parse_control_block(partial);
  check(partial_config.has_pos && partial_config.pos_x == 0 &&
            partial_config.pos_y == 0 && !partial_config.has_pos_depth_name,
        "control short pos");
  check(partial_config.active, "control active is case-sensitive");
  check(partial_config.has_mouse_blocking && !partial_config.mouse_blocking,
        "control disabled flag");

  ConfigTree bad_size;
  bad_size.add_param("Size", "7");
  expect_throw<UiConfigError>([&] { parse_control_block(bad_size); },
                              "control rejects short size");
}

void test_sound_group() {
  ConfigTree group;
  group.add_param("NextTime", "100,200");
  group.add_param("Section", "7");
  group.add_param("0", "open.wav");
  group.add_param("10", "click.wav");
  group.add_param("5", "close.wav");
  group.add_param("Foo", "ignored.wav");
  group.add_block("Nested");

  const SoundGroupConfig config = parse_sound_group(group);
  check(config.min_delay_ms == 100 && config.max_delay_ms == 200,
        "sound group delay range");
  check(config.has_section && config.section == 7, "sound group section");
  check(config.sounds.size() == 3, "sound group skips non-numeric names");
  check(config.sounds[0].name == L"open.wav" && config.sounds[0].weight == 0,
        "sound group first entry");
  check(config.sounds[1].name == L"click.wav" && config.sounds[1].weight == 10,
        "sound group second entry");
  check(config.sounds[2].name == L"close.wav" && config.sounds[2].weight == 5,
        "sound group third entry");
  check(config.total_weight == 15, "sound group total weight");

  ConfigTree dash_delimited;
  dash_delimited.add_param("NextTime", "50-80");
  dash_delimited.add_param("1", "one.wav");
  const SoundGroupConfig dashed = parse_sound_group(dash_delimited);
  check(dashed.min_delay_ms == 50 && dashed.max_delay_ms == 80,
        "sound group dash delimiter");
  check(!dashed.has_section && dashed.total_weight == 1,
        "sound group defaults");

  ConfigTree invalid;
  invalid.add_param("NextTime", "10");
  expect_throw<UiConfigError>([&] { parse_sound_group(invalid); },
                              "sound group rejects short NextTime");
}

} // namespace

int main() {
  test_control_kinds();
  test_enabled_and_enums();
  test_geometry_parsers();
  test_break_signal();
  test_control_block();
  test_sound_group();
  if (failures != 0) {
    std::fprintf(stderr, "%d UI config test(s) failed\n", failures);
    return 1;
  }
  std::printf("all UI config tests passed\n");
  return 0;
}
