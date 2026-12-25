#include "config/ConfigValue.hpp"
#include "config/shared/Types.hpp"
#include "debug/log/Logger.hpp"
#include "desktop/DesktopTypes.hpp"
#include "globals.hpp"
#include "hyprutils/cli/Logger.hpp"
#include "hyprutils/memory/Casts.hpp"
#include "render/OpenGL.hpp"
#include "render/decorations/DecorationPositioner.hpp"

#include "borderppPassElement.hpp"
#include "borderDeco.hpp"

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/output/Damage.hpp>
#include <hyprland/src/render/decorations/CHyprBorderDecoration.hpp>
#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/render/decorations/IHyprWindowDecoration.hpp>
#include <hyprland/src/render/Renderer.hpp>

using namespace Render::GL;
using namespace Hyprutils::Memory;

static CHyprColor configColor(Config::INTEGER color) {
  return CHyprColor{sc<uint64_t>(color)};
}

static CBox drawBorderLayer(Render::CRenderContext& ctx, CBox box, double topHeight,
                            double bottomHeight, double leftWidth, double rightWidth,
                            const CHyprColor& color) {
  CBox topBox = box;
  topBox.x -= leftWidth;
  topBox.w += leftWidth + rightWidth;
  topBox.y -= topHeight;
  topBox.h = topHeight;
  gl()->renderRect(ctx, topBox, color, {});

  CBox bottomBox = box;
  bottomBox.x -= leftWidth;
  bottomBox.w += leftWidth + rightWidth;
  bottomBox.y += box.h;
  bottomBox.h = bottomHeight;
  gl()->renderRect(ctx, bottomBox, color, {});

  CBox leftBox = box;
  leftBox.x -= leftWidth;
  leftBox.w = leftWidth;
  gl()->renderRect(ctx, leftBox, color, {});

  CBox rightBox = box;
  rightBox.x += box.w;
  rightBox.w = rightWidth;
  gl()->renderRect(ctx, rightBox, color, {});

  CBox outerBox = box;
  outerBox.x -= leftWidth;
  outerBox.y -= topHeight;
  outerBox.w += leftWidth + rightWidth;
  outerBox.h += topHeight + bottomHeight;

  return outerBox;
}

static std::pair<double, double> borderDimensions(double configSize = 0) {
  static double size       = configSize == 0 ? globalState->config.barHeight->value() : configSize;
  static double borderSize = globalState->config.borderSize->value() * 2;
  auto          x          = size + borderSize * 2;
  auto          y          = size * (1.0f / 3.0f) + borderSize * 2;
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

SDecorationPositioningInfo Hyprwin95Border::getPositioningInfo() {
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

eDecorationType Hyprwin95Border::getDecorationType() {
  return eDecorationType::DECORATION_CUSTOM;
}

uint64_t Hyprwin95Border::getDecorationFlags() {
  return DECORATION_PART_OF_MAIN_WINDOW;
}

eDecorationLayer Hyprwin95Border::getDecorationLayer() {
  return eDecorationLayer::DECORATION_LAYER_OVER;
}

std::string Hyprwin95Border::getDisplayName() {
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

  static auto PBORDERSIZE = CConfigValue<Config::INTEGER>("general:border_size");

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

  double totalTop = pBorder + pTop + pBorder;
  double totalBottom  = pBorder + pBottom + pBorder;
  double totalSide    = pBorder + pSide + pBorder;

  CBox innerBox = fullBox;
  innerBox.addExtents({{-totalSide, -totalTop}, {-totalSide, -totalBottom}});

  fullBox.scale(pMonitor->m_scale).round();
  if (fullBox.width < 1 || fullBox.height < 1) return;

  const auto barColor    = CHyprColor(globalState->config.barColor->value());
  const auto accentColor = configColor(globalState->config.borderColor->value());

  gl()->scissor(ctx, nullptr);

  CBox middleBox = drawBorderLayer(ctx, innerBox, pBorder, pBorder, pBorder, pBorder, accentColor);
  CBox outerBox  = drawBorderLayer(ctx, middleBox, pTop, pBottom, pSide, pSide, barColor);
  drawBorderLayer(ctx, outerBox, pBorder, pBorder, pBorder, pBorder, accentColor);

  seExtents        = {{totalTop, totalTop}, {totalSide, totalBottom}};
  blastRelativeBox = CBox{0, 0, lastWindowSize.x, lastWindowSize.y}.addExtents(seExtents);

  if (totalTop != fLastHeight || totalSide != fLastWidth) {
    fLastWidth  = totalSide;
    fLastHeight = totalTop;
    Render::decorationPositioner()->repositionDeco(this);
  }
}
