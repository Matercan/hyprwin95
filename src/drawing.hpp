#include <expected>
#include <array>

#include <hyprland/src/desktop/DesktopTypes.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/helpers/math/Math.hpp>
#include <hyprland/src/helpers/memory/Memory.hpp>

#include "globals.hpp"

enum class DrawErrorType { NoSpace };
enum class BorderType {
  TOP    = 0b1,
  BOTTOM = 0b10,
  LEFT   = 0b100,
  RIGHT  = 0b1000,
};

auto drawBarIcons(Render::CRenderContext&, PHLMONITOR, const CBox&, SP<Render::ITexture>)
  -> std::expected<CBox, DrawErrorType>;
auto drawBar(Render::CRenderContext&, PHLMONITOR, const CBox&)
  -> std::expected<CBox, DrawErrorType>;
auto drawBorders(Render::CRenderContext&, PHLMONITOR, CBox&)
  -> std::expected<std::tuple<CBox, std::array<double, 3>>, DrawErrorType>;
auto drawBorderLayer(Render::CRenderContext&, CBox&, std::array<double, 4>,
                     std::array<CHyprColor, 2>, int) -> CBox;

inline auto borderDimensions(double configSize = 0) -> std::pair<double, double> {
  static double size       = configSize == 0 ? globalState->config.barHeight->value() : configSize;
  static double borderSize = globalState->config.borderSize->value() * 2;
  auto          x          = size + borderSize * 2;
  auto          y          = size * (1.0f / 3.0f) + borderSize;
  return {x, y};
}
