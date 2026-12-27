#include <array>
#include <cmath>
#include <cstdint>
#include <expected>
#include <hyprutils/memory/SharedPtr.hpp>
#include <optional>
#include <tuple>

#include "borderppPassElement.hpp"
#include "config/shared/complex/ComplexDataTypes.hpp"
#include "debug/log/Logger.hpp"
#include "desktop/DesktopTypes.hpp"
#include "globals.hpp"
#include "helpers/Color.hpp"
#include "helpers/memory/Memory.hpp"
#include "plugins/PluginAPI.hpp"
#include "render/Context.hpp"
#include "render/Texture.hpp"
#include "borderDeco.hpp"

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/output/Damage.hpp>
#include <hyprland/src/render/decorations/CHyprBorderDecoration.hpp>
#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/render/decorations/IHyprWindowDecoration.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprgraphics/color/Color.hpp>

using namespace Render::GL;
using namespace Hyprutils::Memory;

enum class borderTypes {
  TOP    = 0b1,
  BOTTOM = 0b10,
  LEFT   = 0b100,
  RIGHT  = 0b1000,
};

static auto drawBorderLayer(Render::CRenderContext& ctx, CBox box, double topHeight,
                            double bottomHeight, double leftWidth, double rightWidth,
                            CHyprColor const& lightCol, CHyprColor const& darkCol, int useGradient)
  -> CBox {
  CBox topBox = box;
  topBox.x -= leftWidth;
  topBox.w += leftWidth + rightWidth;
  topBox.y -= topHeight;
  topBox.h = topHeight;
  if (useGradient & static_cast<int>(borderTypes::TOP))
    gl()->renderTexture(ctx, globalState->gradTex, topBox, {});
  else
    gl()->renderRect(ctx, topBox, lightCol, {});

  CBox bottomBox = box;
  bottomBox.x -= leftWidth;
  bottomBox.w += leftWidth + rightWidth;
  bottomBox.y += box.h;
  bottomBox.h = bottomHeight;
  if (useGradient & static_cast<int>(borderTypes::BOTTOM))
    gl()->renderTexture(ctx, globalState->gradTex, bottomBox, {});
  else
    gl()->renderRect(ctx, bottomBox, darkCol, {});

  CBox leftBox = box;
  leftBox.x -= leftWidth;
  leftBox.w = leftWidth;
  if (useGradient & static_cast<int>(borderTypes::LEFT))
    gl()->renderTexture(ctx, globalState->gradTex, leftBox, {});
  else
    gl()->renderRect(ctx, leftBox, lightCol, {});

  CBox rightBox = box;
  rightBox.x += box.w;
  rightBox.w = rightWidth;
  if (useGradient & static_cast<int>(borderTypes::RIGHT))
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

static auto borderDimensions(double configSize = 0) -> std::pair<double, double> {
  static double size       = configSize == 0 ? globalState->config.barHeight->value() : configSize;
  static double borderSize = globalState->config.borderSize->value() * 2;
  auto          x          = size + borderSize * 2;
  auto          y          = size * (1.0f / 3.0f) + borderSize;
  return {x, y};
}

Hyprwin95Border::Hyprwin95Border(PHLWINDOW pwindow) : IHyprWindowDecoration(pwindow) {
  this->pWindow        = pwindow;
  this->lastWindowPos  = pWindow->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
  this->lastWindowSize = pWindow->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT);

  const auto PMONITOR = pWindow->m_monitor.lock();
  if (PMONITOR) PMONITOR->m_scheduledRecalc = true;
}

Hyprwin95Border::~Hyprwin95Border() {
  damageEntire();
  std::erase(globalState->borders, pSelf);
}

void Hyprwin95Border::updateRules() {}

void Hyprwin95Border::onConfigReloaded() {
  damageEntire();
  Render::decorationPositioner()->repositionDeco(this);
}

auto Hyprwin95Border::getPositioningInfo() -> SDecorationPositioningInfo {
  const auto PHWINDOW = pWindow.lock();

  SDecorationPositioningInfo info;
  info.policy   = DECORATION_POSITION_STICKY;
  info.reserved = true;
  info.priority = 9990;
  info.edges =
    DECORATION_EDGE_BOTTOM | DECORATION_EDGE_LEFT | DECORATION_EDGE_TOP | DECORATION_EDGE_RIGHT;

  double borderSizeVal = globalState->config.borderSize->value();

  if (fLastWidth == 0 || fLastHeight == 0) {
    auto [wThickness, hThickness] = borderDimensions();

    double topThickness    = wThickness - borderSizeVal * 2;
    double bottomThickness = topThickness / 2.0;
    double sideThickness   = hThickness - borderSizeVal * 2;

    info.desiredExtents = {
      {sideThickness + borderSizeVal * 2, topThickness + borderSizeVal * 2},
      {sideThickness + borderSizeVal * 2, bottomThickness + borderSizeVal * 2}};

    fLastWidth  = sideThickness + borderSizeVal * 2;
    fLastHeight = topThickness + borderSizeVal * 2;
  } else if (!PHWINDOW->m_ruleApplicator->decorate().valueOrDefault()) {
    info.desiredExtents = {{0, 0}, {0, 0}};
  } else {
    double topThickness    = fLastHeight - (borderSizeVal * 2);
    double bottomThickness = topThickness / 2.0;

    info.desiredExtents = {{fLastWidth, fLastHeight},
                           {fLastWidth, bottomThickness + (borderSizeVal * 2)}};
  }

  return info;
}

void Hyprwin95Border::onPositioningReply(const SDecorationPositioningReply& reply) {
  bAssignedGeomtry = reply.assignedGeometry;
}

void Hyprwin95Border::updateWindow(PHLWINDOW pWindow) {
  this->lastWindowPos  = pWindow->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT);
  this->lastWindowSize = pWindow->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT);

  damageEntire();
};

void Hyprwin95Border::damageEntire() {
  CBox dm = blastRelativeBox.copy().translate(lastWindowPos).expand(2);
  Monitor::Damage::box(dm);
}

auto Hyprwin95Border::getDecorationType() -> eDecorationType {
  return eDecorationType::DECORATION_CUSTOM;
}

auto Hyprwin95Border::getDecorationFlags() -> uint64_t {
  return DECORATION_PART_OF_MAIN_WINDOW;
}

auto Hyprwin95Border::getDecorationLayer() -> eDecorationLayer {
  return eDecorationLayer::DECORATION_LAYER_OVER;
}

auto Hyprwin95Border::getDisplayName() -> std::string {
  return "Hyprwin95";
}

PHLWINDOW Hyprwin95Border::getOwner() {
  return pWindow.lock();
}

void Hyprwin95Border::draw(Render::CRenderContext& ctx, PHLMONITOR pMonitor, float const& a,
                           const Render::SWindowRenderPresentation& renderRepresentation) {
  LOG(Hyprutils::CLI::LOG_DEBUG, "[Hyprwin95] draw() called for window");

  if (!validMapped(pWindow)) return;

  const auto PHLWINDOW = pWindow.lock();

  if (!PHLWINDOW->m_ruleApplicator->decorate().valueOrDefault()) return;

  Hyprwin95PPPassElement::SBorderPPData data;
  data.deco = this;
  data.a    = 1.0F;

  LOG(Hyprutils::CLI::LOG_DEBUG, "Adding pass element");
  Render::renderer()->addPassElement(ctx, makeUnique<Hyprwin95PPPassElement>(data));
}

enum class draw_error { no_space };

static auto drawBorders(Render::CRenderContext& ctx, PHLMONITOR pMonitor, CBox windowBox)
  -> std::expected<std::tuple<CBox, std::array<double, 3>>, draw_error> {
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

  CBox innerBox = windowBox;
  innerBox.addExtents({{-totalSide, -totalTop}, {-totalSide, -totalBottom}});

  windowBox.scale(pMonitor->m_scale).round();
  if (windowBox.width < 1 || windowBox.height < 1)
    return std::unexpected<draw_error>(draw_error::no_space);

  const auto barColor    = globalState->config.barColor->value();
  const auto accentColor = globalState->config.borderColor->value();
  const auto stopColor   = globalState->config.stopColor->value();

  gl()->scissor(ctx, nullptr);

  // Make sure that we have the gradient texture
  if (!globalState->gradTex) {
    Config::CGradientValueData gradient(
      {CHyprColor(barColor), CHyprColor(stopColor)}, 90);
    globalState->gradTex = renderGradient(&gradient);
  }

  CBox middleBox = drawBorderLayer(ctx, innerBox, pBorder, pBorder, pBorder, pBorder, accentColor,
                                   darken(stopColor, 0.2), 0);
  CBox outerBox =
    drawBorderLayer(ctx, middleBox, pTop, pBottom, pSide, pSide, barColor, stopColor,
                    static_cast<int>(borderTypes::LEFT) | static_cast<int>(borderTypes::RIGHT));
  CBox fullBox = drawBorderLayer(ctx, outerBox, pBorder, pBorder, pBorder, pBorder,
                                 lighten(accentColor, 0.2), darken(accentColor, 0.2), 0);

  const std::tuple<CBox, std::array<double, 3>> res(fullBox, {totalTop, totalBottom, totalSide});
  return res;
}

static auto drawBar(Render::CRenderContext& ctx, PHLMONITOR pMonitor, const CBox& areaBox)
  -> std::expected<CBox, draw_error> {
  static auto PBORDERSIZE = 2;
  const auto  margin      = globalState->config.barPadding->value();

  const auto scaled_border = PBORDERSIZE * pMonitor->m_scale;
  const auto scaled_margin = margin * pMonitor->m_scale;
  const auto total_extents = (scaled_border + scaled_margin) * 2;

  const CHyprColor accentColor = globalState->config.borderColor->value();

  if (areaBox.h < total_extents || areaBox.w < total_extents)
    return std::unexpected<draw_error>(draw_error::no_space);

  auto barBox = areaBox;
  barBox.addExtents({{-scaled_margin, -scaled_margin}, {-scaled_margin, -scaled_margin}});

  gl()->renderBorder(ctx, barBox, accentColor,
                     {.round         = 0,
                      .roundingPower = 0,
                      .borderSize    = static_cast<int>(std::ceil(scaled_border)),
                      .a             = 1,
                      .outerRound    = -1});

  return barBox;
}

void Hyprwin95Border::renderTitle(const double& maxWidth, const double& height,
                                  const double& margin) {
  const auto       FONT      = globalState->config.barTextFont->value();
  const CHyprColor textColor = globalState->config.textColor->value();
  constexpr auto   WEIGHT    = 400;

  pTextTex = Render::renderer()->renderText(pWindow->metadata().title(), textColor, height, false,
                                            FONT, maxWidth);
}

void Hyprwin95Border::drawBarIcons(Render::CRenderContext& ctx, PHLMONITOR pMonitor,
                                   const CBox& areaBox) {

  const auto margin = globalState->config.barPadding->value();

  const auto scaled_margin = margin * pMonitor->m_scale;

  const CHyprColor borderColor = globalState->config.borderColor->value();

  if (areaBox.h < scaled_margin || areaBox.w < scaled_margin) return;

  auto innerBox = areaBox;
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
  if (!pTextTex) {
    renderTitle(maxWidth, height, margin);
  }

  CBox titleBox = {innerBox.x + margin, innerBox.y, pTextTex->m_size.x, pTextTex->m_size.y};

  gl()->renderTexture(ctx, pTextTex, titleBox, {});

  // Draw the buttons on the right side
  innerBox.x += maxWidth;
  innerBox.w -= maxWidth;

  if (!globalState->minTex) {
    globalState->minTex = makeButtonTexture(height, Win95ButtonType::MINIMIZE);
  }
  if (!globalState->maxTex) {
    globalState->maxTex = makeButtonTexture(height, Win95ButtonType::MAXIMIZE);
  }
  if (!globalState->closeTex) {
    globalState->closeTex = makeButtonTexture(height, Win95ButtonType::CLOSE);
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
}

void Hyprwin95Border::drawPass(Render::CRenderContext& ctx, PHLMONITOR pMonitor, float const& a) {
  const auto PWINDOW = pWindow.lock();
  if (!PWINDOW || !pMonitor) return;

  // Calculate the physical draw box from logical draw box.

  if (bAssignedGeomtry.width < seExtents.topLeft.x + 1 ||
      bAssignedGeomtry.height < seExtents.topLeft.y + 1)
    return;

  const auto PWORKSPACE = PWINDOW->m_workspace;
  const auto WORKSPACE_OFFSET =
    PWORKSPACE && !(PWINDOW->m_state & Desktop::View::WINDOW_STATE_PINNED)
      ? PWORKSPACE->m_renderOffset->value()
      : Vector2D();

  CBox fullBox = bAssignedGeomtry;

  fullBox.translate(Render::decorationPositioner()->getEdgeDefinedPoint(
    DECORATION_EDGE_BOTTOM | DECORATION_EDGE_LEFT | DECORATION_EDGE_TOP | DECORATION_EDGE_RIGHT,
    PWINDOW));

  fullBox.translate(PWINDOW->presentation().floatingOffset() - pMonitor->m_position +
                    WORKSPACE_OFFSET);

  if (fullBox.width < 1 || fullBox.height < 1) return;

  // Draw the borders based on physical pixels
  const auto result = drawBorders(ctx, pMonitor, fullBox);

  if (!result.has_value()) return;
  auto [outerBox, bar_sizes] = *result;

  const auto totalTop    = bar_sizes[0];
  const auto totalBottom = bar_sizes[1];
  const auto totalSide   = bar_sizes[2];

  // Create a new area for the bar

  CBox barBounds = outerBox;
  barBounds.h    = totalTop;
  barBounds.x += totalSide / 2;
  barBounds.w -= totalSide;
  barBounds.addExtents({{-4, -4}, {-4, -4}});

  // Draw the bar
  const auto bar_result = drawBar(ctx, pMonitor, barBounds);
  if (!result.has_value()) return;
  auto barBox = *bar_result;

  // Draw bar icons from the bar
  drawBarIcons(ctx, pMonitor, barBox);

  seExtents        = {{totalSide, totalTop}, {totalSide, totalBottom}};
  blastRelativeBox = CBox{0, 0, lastWindowSize.x, lastWindowSize.y}.addExtents(seExtents);

  if (totalTop != fLastHeight || totalSide != fLastWidth) {
    fLastWidth  = totalSide;
    fLastHeight = totalTop;
    Render::decorationPositioner()->repositionDeco(this);
  }
}
