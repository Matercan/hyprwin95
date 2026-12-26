#pragma once

#include "cairo.h"
#include "render/Renderer.hpp"
#include <hyprland/src/helpers/Color.hpp>
#include <hyprland/src/render/Texture.hpp>
#include <hyprland/src/helpers/memory/Memory.hpp>
#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/config/values/types/BoolValue.hpp>
#include <hyprland/src/config/values/types/IntValue.hpp>
#include <hyprland/src/config/values/types/StringValue.hpp>
#include <hyprland/src/config/values/types/ColorValue.hpp>

#include <optional>
#include <vector>

inline HANDLE PHANDLE = nullptr;

struct Hyprwin95Button {
  std::string          cmd   = "";
  CHyprColor           fgCol = CHyprColor(0, 0, 0, 0);
  CHyprColor           bgCol = CHyprColor(0, 0, 0, 0);
  float                size  = 10;
  std::string          icon  = "";
  SP<Render::ITexture> iconTex;
  std::optional<float> m_fIconScale;
};

enum class Win95ButtonType { MINIMIZE, MAXIMIZE, CLOSE };
class Hyprwin95Bar;
class Hyprwin95Border;

static inline CHyprColor lighten(const CHyprColor& c, double amt) {
  auto hsl = c.asHSL();
  hsl.l += amt;
  return CHyprColor(Hyprgraphics::CColor(hsl), 1.0f);
}
static inline CHyprColor darken(const CHyprColor& c, double amt) {
  auto hsl = c.asHSL();
  hsl.l -= amt;
  return CHyprColor(Hyprgraphics::CColor(hsl), 1.0f);
}

static void paintButton(cairo_t* cr, int size, Win95ButtonType type, const CHyprColor& face,
                        const CHyprColor& iconCol) {
  const double s = size;

  const auto hi = lighten(face, 0.5); // top/left highlight
  const auto lo = darken(face, 0.6);  // bottom/right shadow

  // Faces

  cairo_set_source_rgba(cr, face.r, face.g, face.b, face.a);
  cairo_rectangle(cr, 0, 0, s, s);
  cairo_fill(cr);

  cairo_set_source_rgba(cr, hi.r, hi.g, hi.b, hi.a);
  cairo_rectangle(cr, 0, 0, s, 1); // top
  cairo_rectangle(cr, 0, 0, 1, s); // left
  cairo_fill(cr);

  cairo_set_source_rgba(cr, lo.r, lo.g, lo.b, lo.a);
  cairo_rectangle(cr, 0, s - 1, s, 1); // bottom
  cairo_rectangle(cr, s - 1, 0, 1, s); // right
  cairo_fill(cr);

  // Icon!

  cairo_set_source_rgba(cr, iconCol.r, iconCol.g, iconCol.b, iconCol.a);
  const double pad = std::max(2.0, s * 0.25);
  const double lw  = std::max(1.0, s * 0.08);

  switch (type) {
    case Win95ButtonType::MINIMIZE: {
      cairo_rectangle(cr, pad, s - pad - lw, s - pad * 2, lw);
      cairo_fill(cr);
      break;
    }
    case Win95ButtonType::MAXIMIZE: {
      cairo_set_line_width(cr, lw);
      cairo_rectangle(cr, pad, pad, s - pad * 2, s - pad * 2);
      cairo_stroke(cr);
      break;
    }
    case Win95ButtonType::CLOSE: {
      cairo_set_line_width(cr, lw);
      cairo_set_line_cap(cr, CAIRO_LINE_CAP_SQUARE);
      cairo_move_to(cr, pad, pad);
      cairo_line_to(cr, s - pad, s - pad);
      cairo_move_to(cr, s - pad, pad);
      cairo_line_to(cr, pad, s - pad);
      cairo_stroke(cr);
    }
  };
}

struct GlobalState {
  std::vector<WP<Hyprwin95Border>> borders;
  uint32_t                         barColorRuleIdx    = 0;
  uint32_t                         titleColorRuleidx  = 0;
  uint32_t                         borderColorRuleIdx = 0;
  SP<Render::ITexture>             minTex, maxTex, closeTex;

  struct {
    SP<Config::Values::CColorValue>  barColor, textColor, activeButtonColor, borderColor;
    SP<Config::Values::CIntValue>    barHeight, barTextSize, barPadding, buttonPadding, borderSize;
    SP<Config::Values::CStringValue> barTextFont;
  } config;
};

inline UP<GlobalState> globalState;

inline auto makeButtonTexture(int sizePx, Win95ButtonType type) -> SP<Render::ITexture> {
  const auto face = globalState->config.barColor->value();
  const auto icon = globalState->config.borderColor->value();

  auto surf = std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)>(
    cairo_image_surface_create(CAIRO_FORMAT_ARGB32, sizePx, sizePx), cairo_surface_destroy);

  cairo_t* cr = cairo_create(surf.get());
  paintButton(cr, sizePx, type, face, icon);
  cairo_destroy(cr);

  return Render::renderer()->createTexture(surf.get());
}
