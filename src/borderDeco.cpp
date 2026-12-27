#include <cstdint>
#include <hyprutils/memory/SharedPtr.hpp>

#include "borderppPassElement.hpp"
#include "globals.hpp"
#include "rendering.hpp"
#include "borderDeco.hpp"
#include "drawing.hpp"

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
  if (!pTextTex || pWindow->metadata().title() != sLastTitle) {
    auto height = barBounds.h - 2 * globalState->config.buttonPadding->value();
    sLastTitle  = pWindow->metadata().title();
    pTextTex    = renderText(sLastTitle, height);
  }
  if (!drawBarIcons(ctx, pMonitor, barBox, pTextTex).has_value()) return;

  seExtents        = {{totalSide, totalTop}, {totalSide, totalBottom}};
  blastRelativeBox = CBox{0, 0, lastWindowSize.x, lastWindowSize.y}.addExtents(seExtents);

  if (totalTop != fLastHeight || totalSide != fLastWidth) {
    fLastWidth  = totalSide;
    fLastHeight = totalTop;
    Render::decorationPositioner()->repositionDeco(this);
  }
}
