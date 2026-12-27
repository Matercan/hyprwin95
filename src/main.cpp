#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/desktop/rule/windowRule/WindowRule.hpp>
#include <hyprland/src/desktop/rule/windowRule/WindowRuleEffectContainer.hpp>
#include <hyprland/src/desktop/state/WindowState.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>
#include <hyprland/src/config/lua/bindings/LuaBindingsInternal.hpp>
#include <hyprland/src/config/lua/types/LuaConfigColor.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/event/EventBus.hpp>

#include <hyprutils/memory/UniquePtr.hpp>
#include <hyprutils/memory/SharedPtr.hpp>
#include <hyprutils/utils/ScopeGuard.hpp>

#include <stdexcept>
#include <algorithm>

#include "desktop/DesktopTypes.hpp"
#include "event/EventBus.hpp"
#include "borderDeco.hpp"
#include "globals.hpp"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

APICALL EXPORT std::string PLUGIN_API_VERSION() {
  return HYPRLAND_API_VERSION;
}

static void onNewWindow(PHLWINDOW window) {
  if (std::ranges::any_of(window->presentation().decorations(),
                          [](const auto& d) { return d->getDisplayName() == "Hyprwin95"; }))
    return;

  auto border = Hyprutils::Memory::makeShared<Hyprwin95Border>(window);
  globalState->borders.emplace_back(border);
  border->pSelf = border;
  HyprlandAPI::addWindowDecoration(PHANDLE, window, std::move(border));
}

static void onUpdateRules(PHLWINDOW window) {
  for (auto& b : globalState->borders) {
    if (auto strong = b.lock()) strong->updateRules();
  }
}

static void onConfigReloaded() {
  for (auto& b : globalState->borders) {
    if (auto strong = b.lock()) strong->onConfigReloaded();
  }
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
  PHANDLE = handle;

  const std::string COMPOSITOR_HASH = __hyprland_api_get_hash();
  const std::string CLIENT_HASH     = __hyprland_api_get_client_hash();

  fprintf(stderr, "[hyprwin95] compositor=%s client=%s\n", COMPOSITOR_HASH.c_str(),
          CLIENT_HASH.c_str());

  if (COMPOSITOR_HASH != CLIENT_HASH) {
    HyprlandAPI::addNotification(PHANDLE, "[Hyprwin95] Mismatched headers! Can't proceed.",
                                 CHyprColor(1.0, 0.2, 0.2, 1.0), 5000);
    throw std::runtime_error("[Hyprwin95] Version mismatch");
  }
  globalState = makeUnique<GlobalState>();

  globalState->config.borderColor = makeShared<Config::Values::CColorValue>(
    "plugin:hyprwin95:border_color", "Change the border color", 0xff7a8fe8);
  globalState->config.stopColor = makeShared<Config::Values::CColorValue>(
    "plugin:hyprwin95:stop_color", "Change the bottom color", 0xffe2e3de);
  globalState->config.barColor = makeShared<Config::Values::CColorValue>(
    "plugin:hyprwin95:bar_color", "Change the bar color", 0xfff1cff2);
  globalState->config.textColor = makeShared<Config::Values::CColorValue>(
    "plugin:hyprwin95:text_color", "Change the color of the text", 0xff5e3b9b);

  auto titleColorValue = makeShared<Config::Values::CColorValue>(
    "plugin:hyprwin95:title_color", "Change the title color", 0xff5e3b9b);

  globalState->borderColorRuleIdx = Desktop::Rule::windowEffects()->registerEffect(
    "hyprwin95:border_color", globalState->config.borderColor);
  globalState->barColorRuleIdx = Desktop::Rule::windowEffects()->registerEffect(
    "hyprwin95:bar_color", globalState->config.barColor);
  globalState->titleColorRuleidx =
    Desktop::Rule::windowEffects()->registerEffect("hyprwin95:title_color", titleColorValue);

  globalState->config.activeButtonColor = makeShared<Config::Values::CColorValue>(
    "plugin:hyprwin95:active_button_color",
    "Change the color of the button when the mouse is over it", 0xffab334c);
  globalState->config.barHeight =
    makeShared<Config::Values::CIntValue>("plugin:hyprwin95:bar_height", "Height of the bar", 24);
  globalState->config.barTextSize =
    makeShared<Config::Values::CIntValue>("plugin:hyprwin95:bar_text_size", "Size of bar text", 8);
  globalState->config.barPadding = makeShared<Config::Values::CIntValue>(
    "plugin:hyprwin95:bar_padding", "Difference between bar and buttons", 2);
  globalState->config.buttonPadding = makeShared<Config::Values::CIntValue>(
    "plugin:hyprwin95:button_padding", "Difference between button border and texture", 0);
  globalState->config.borderSize =
    makeShared<Config::Values::CIntValue>("plugin:hyprwin95:border_size", "Size of the border", 2);
  globalState->config.barTextFont = makeShared<Config::Values::CStringValue>(
    "plugin:hyprwin95:bar_text_font", "Text font of the bar", "W95FA");

  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.barColor);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.borderColor);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.activeButtonColor);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.textColor);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.barHeight);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.barTextSize);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.barPadding);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.buttonPadding);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.borderSize);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.barTextFont);

  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.barColor);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.borderColor);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.activeButtonColor);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.textColor);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.barHeight);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.barTextSize);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.barPadding);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.buttonPadding);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.borderSize);
  HyprlandAPI::addConfigValueV2(PHANDLE, globalState->config.barTextFont);

  static auto P = Event::bus()->m_events.window.open.listen([&](PHLWINDOW w) { onNewWindow(w); });
  static auto P3 =
    Event::bus()->m_events.window.updateRules.listen([&](PHLWINDOW w) { onUpdateRules(w); });
  static auto P5 = Event::bus()->m_events.config.reloaded.listen([&] { onConfigReloaded(); });

  for (auto& w : Desktop::windowState()->windows()) {
    if (w->isHidden() || !validMapped(w)) continue;
    onNewWindow(w);
  }

  HyprlandAPI::reloadConfig();
  HyprlandAPI::addNotification(PHANDLE, "[Hyprwin95] Initialized successfully!",
                               CHyprColor(0.2, 1.0, 0.2, 1.0), 5000);

  return {"Hyprwin95", "Adds Windows 95 Borders to Hyprland", "Matercan", "0.0.1"};
}

APICALL EXPORT void PLUGIN_EXIT() {
  Render::renderer()->context().m_pass.removeAllOfType("Hyprwin95PPPassElement");
}
