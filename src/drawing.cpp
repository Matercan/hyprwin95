#include "drawing.hpp"
#include "globals.hpp"

#include <array>
#include <expected>

#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/helpers/math/Math.hpp>
#include <hyprland/src/desktop/DesktopTypes.hpp>

using namespace Render::GL;

auto drawBorderLayer(Render::CRenderContext& ctx, CBox& box, std::array<double, 4> borderSizes,
                     std::array<CHyprColor, 2> colors, int useGradient) -> CBox {
  double topHeight    = borderSizes[0];
  double bottomHeight = borderSizes[1];
  double leftWidth    = borderSizes[2];
  double rightWidth   = borderSizes[3];

  auto lightCol = colors[0];
  auto darkCol  = colors[1];

  CBox topBox = box;
  topBox.x -= leftWidth;
  topBox.w += leftWidth + rightWidth;
  topBox.y -= topHeight;
  topBox.h = topHeight;
  if (useGradient & static_cast<int>(BorderType::TOP))
    gl()->renderTexture(ctx, globalState->gradTex, topBox, {});
  else
    gl()->renderRect(ctx, topBox, lightCol, {});

  CBox bottomBox = box;
  bottomBox.x -= leftWidth;
  bottomBox.w += leftWidth + rightWidth;
  bottomBox.y += box.h;
  bottomBox.h = bottomHeight;
  if (useGradient & static_cast<int>(BorderType::BOTTOM))
    gl()->renderTexture(ctx, globalState->gradTex, bottomBox, {});
  else
    gl()->renderRect(ctx, bottomBox, darkCol, {});

  CBox leftBox = box;
  leftBox.x -= leftWidth;
  leftBox.w = leftWidth;
  if (useGradient & static_cast<int>(BorderType::LEFT))
    gl()->renderTexture(ctx, globalState->gradTex, leftBox, {});
  else
    gl()->renderRect(ctx, leftBox, lightCol, {});

  CBox rightBox = box;
  rightBox.x += box.w;
  rightBox.w = rightWidth;
  if (useGradient & static_cast<int>(BorderType::RIGHT))
    gl()->renderTexture(ctx, globalState->gradTex, rightBox, {});
  else
    gl()->renderRect(ctx, rightBox, darkCol, {});

  CBox outerBox = box;
  outerBox.x -= leftWidth;
  outerBox.y -= topHeight;
  outerBox.w += leftWidth + rightWidth;
  outerBox.h += topHeight + bottomHeight;

  return outerBox;
}

auto drawBarIcons(Render::CRenderContext& ctx, PHLMONITOR pMonitor, const CBox& bound,
                  SP<Render::ITexture> pTextTex) -> std::expected<CBox, DrawErrorType> {
  const auto margin = globalState->config.barPadding->value();

  const auto scaled_margin = margin * pMonitor->m_scale;

  const CHyprColor borderColor = globalState->config.borderColor->value();

  if (bound.h < scaled_margin || bound.w < scaled_margin)
    return std::unexpected(DrawErrorType::NoSpace);

  auto innerBox = bound;
  innerBox.addExtents({{-scaled_margin, -scaled_margin}, {-scaled_margin, -scaled_margin}});
  const auto height = innerBox.h;

  // Draw weird blue rectangle
  auto leftRect = innerBox;
  leftRect.w    = height;
  gl()->renderRect(ctx, leftRect, borderColor, {});

  // Draw the text
  innerBox.x += leftRect.w + margin;
  innerBox.w -= leftRect.w;

  const auto buttonPadding = 2 * margin;
  const auto maxWidth      = innerBox.w - (3 * (height) + 2 * (margin + buttonPadding));

  const auto scale = height / pTextTex->m_size.y;

  CBox titleBox = {innerBox.x + margin, innerBox.y, pTextTex->m_size.x * scale,
                   pTextTex->m_size.y * scale};

  gl()->renderTexture(ctx, pTextTex, titleBox, {});

  // Draw the buttons on the right side
  innerBox.x += maxWidth;
  innerBox.w -= maxWidth;

  if (!globalState->minTex) {
    globalState->minTex = renderButton(height, Win95ButtonType::MINIMIZE);
  }
  if (!globalState->maxTex) {
    globalState->maxTex = renderButton(height, Win95ButtonType::MAXIMIZE);
  }
  if (!globalState->closeTex) {
    globalState->closeTex = renderButton(height, Win95ButtonType::CLOSE);
  }

  innerBox.x += margin;
  innerBox.w -= margin;
  auto buttonRect = innerBox;
  buttonRect.w    = height;

  gl()->renderTexture(ctx, globalState->minTex, buttonRect, {});
  buttonRect.x += buttonPadding + height;
  gl()->renderTexture(ctx, globalState->maxTex, buttonRect, {});
  buttonRect.x += buttonPadding + height;
  gl()->renderTexture(ctx, globalState->closeTex, buttonRect, {});

  return innerBox;
}

auto drawBar(Render::CRenderContext& ctx, PHLMONITOR pMonitor, const CBox& bound)
  -> std::expected<CBox, DrawErrorType> {
  static auto PBORDERSIZE = 2;
  const auto  margin      = globalState->config.barPadding->value();

  const auto scaled_border = PBORDERSIZE * pMonitor->m_scale;
  const auto scaled_margin = margin * pMonitor->m_scale;
  const auto total_extents = (scaled_border + scaled_margin) * 2;

  const CHyprColor accentColor = globalState->config.borderColor->value();

  if (bound.h < total_extents || bound.w < total_extents)
    return std::unexpected<DrawErrorType>(DrawErrorType::NoSpace);

  auto barBox = bound;
  barBox.addExtents({{-scaled_margin, -scaled_margin}, {-scaled_margin, -scaled_margin}});

  gl()->renderBorder(ctx, barBox, accentColor,
                     {.round         = 0,
                      .roundingPower = 0,
                      .borderSize    = static_cast<int>(std::ceil(scaled_border)),
                      .a             = 1,
                      .outerRound    = -1});

  return barBox;
}

auto drawBorders(Render::CRenderContext& ctx, PHLMONITOR pMonitor, CBox& bound)
  -> std::expected<std::tuple<CBox, std::array<double, 3>>, DrawErrorType> {
  static auto PBORDERSIZE = CConfigValue<Config::INTEGER>("general:border_size");

  double fullThickness = globalState->config.barHeight->value() == 0
                           ? *PBORDERSIZE
                           : globalState->config.barHeight->value();
  double borderSizeVal = globalState->config.borderSize->value();

  auto [wThickness, hThickness] = borderDimensions(fullThickness);

  double topThickness    = wThickness - borderSizeVal * 2;
  double bottomThickness = topThickness / 2.0;
  double sideThickness   = hThickness - borderSizeVal * 2;

  double pBorder = globalState->config.borderSize->value() * pMonitor->m_scale;
  double pTop    = topThickness * pMonitor->m_scale;
  double pBottom = bottomThickness * pMonitor->m_scale;
  double pSide   = sideThickness * pMonitor->m_scale;

  double totalTop    = pBorder + pTop + pBorder;
  double totalBottom = pBorder + pBottom + pBorder;
  double totalSide   = pBorder + pSide + pBorder;

  CBox innerBox = bound;
  innerBox.addExtents({{-totalSide, -totalTop}, {-totalSide, -totalBottom}});

  bound.scale(pMonitor->m_scale).round();
  if (bound.width < 1 || bound.height < 1)
    return std::unexpected<DrawErrorType>(DrawErrorType::NoSpace);

  const auto barColor    = globalState->config.barColor->value();
  const auto accentColor = globalState->config.borderColor->value();
  const auto stopColor   = globalState->config.stopColor->value();

  gl()->scissor(ctx, nullptr);

  // Make sure that we have the gradient texture
  if (!globalState->gradTex) {
    Config::CGradientValueData gradient({CHyprColor(barColor), CHyprColor(stopColor)}, 90);
    globalState->gradTex = renderGradient(&gradient);
  }

  std::array<double, 4> thinLayers = {pBorder, pBorder, pBorder, pBorder};
  std::array<double, 4> innerLayer = {pTop, pBottom, pSide, pSide};

  CBox middleBox = drawBorderLayer(ctx, innerBox, thinLayers, {accentColor, accentColor}, 0);
  CBox outerBox =
    drawBorderLayer(ctx, middleBox, innerLayer, {barColor, stopColor},
                    static_cast<int>(BorderType::LEFT) | static_cast<int>(BorderType::RIGHT));
  CBox fullBox = drawBorderLayer(ctx, outerBox, thinLayers,
                                 {lighten(accentColor, 0.1), darken(accentColor, 0.1)}, 0);

  const std::tuple<CBox, std::array<double, 3>> res(fullBox, {totalTop, totalBottom, totalSide});
  return res;
}
