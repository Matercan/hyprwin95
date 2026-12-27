#pragma once

#include "rendering.hpp"

#include <hyprland/src/helpers/Color.hpp>
#include <hyprland/src/render/Texture.hpp>
#include <hyprland/src/helpers/memory/Memory.hpp>
#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/config/values/types/BoolValue.hpp>
#include <hyprland/src/config/values/types/IntValue.hpp>
#include <hyprland/src/config/values/types/StringValue.hpp>
#include <hyprland/src/config/values/types/ColorValue.hpp>

#include <vector>

inline HANDLE PHANDLE = nullptr;


class Hyprwin95Border;

struct GlobalState {
  std::vector<WP<Hyprwin95Border>> borders;
  uint32_t                         barColorRuleIdx    = 0;
  uint32_t                         titleColorRuleidx  = 0;
  uint32_t                         borderColorRuleIdx = 0;
  SP<Render::ITexture>             minTex, maxTex, closeTex;
  SP<Render::ITexture>             gradTex;

  struct {
    SP<Config::Values::CColorValue>  barColor, textColor, activeButtonColor, borderColor, stopColor;
    SP<Config::Values::CIntValue>    barHeight, barTextSize, barPadding, buttonPadding, borderSize;
    SP<Config::Values::CStringValue> barTextFont;
  } config;
};

inline UP<GlobalState> globalState;


