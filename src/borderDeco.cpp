#include "config/ConfigValue.hpp"
#include "config/shared/Types.hpp"
#include "debug/log/Logger.hpp"
#include "desktop/DesktopTypes.hpp"
#include "globals.hpp"
#include "hyprutils/cli/Logger.hpp"
#include "hyprutils/memory/UniquePtr.hpp"
#include "render/OpenGL.hpp"
#include "render/decorations/DecorationPositioner.hpp"

#include "borderppPassElement.hpp"
#include "borderDeco.hpp"

#include <hyprland/src/render/decorations/CHyprBorderDecoration.hpp>
#include <hyprland/src/desktop/view/window/WindowPresentation.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/render/decorations/IHyprWindowDecoration.hpp>
#include <hyprland/src/render/Renderer.hpp>

using namespace Render::GL;

static CHyprColor configColor(Config::INTEGER color) {
  return CHyprColor{sc<uint64_t>(color)};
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
  g_pDecorationPositioner->repositionDeco(this);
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
    double bottomThickness = topThickness / 2.0; // HALF the top thickness
    double sideThickness   = hThickness - borderSizeVal * 2;

    info.desiredExtents = {
      {sideThickness + borderSizeVal * 2, topThickness + borderSizeVal * 2}, // topLeft: {left, top}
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
  g_pHyprRenderer->damageBox(dm);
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
  if (!Desktop::View::validMapped(pWindow)) return;

  const auto PHLWINDOW = pWindow.lock();

  if (!PHLWINDOW->m_ruleApplicator->decorate().valueOrDefault()) return;

  Hyprwin95PPPassElement::SBorderPPData data;
  data.deco = this;
  data.a    = 1.0F;

  LOG(Hyprutils::CLI::LOG_DEBUG, "Adding pass element");
  g_pHyprRenderer->addPassElement(ctx, makeUnique<Hyprwin95PPPassElement>(data));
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

  // 1. Get logical box and translate to monitor-local
  CBox fullBox = bAssignedGeomtry;
  fullBox.translate(g_pDecorationPositioner->getEdgeDefinedPoint(
    DECORATION_EDGE_BOTTOM | DECORATION_EDGE_LEFT | DECORATION_EDGE_TOP | DECORATION_EDGE_RIGHT,
    PWINDOW));
  fullBox.translate(PWINDOW->presentation().floatingOffset() - pMonitor->m_position +
                    WORKSPACE_OFFSET);

  if (fullBox.width < 1 || fullBox.height < 1) return;

  // 2. Calculate LOGICAL thicknesses
  double fullThickness = globalState->config.barHeight->value() == 0
                           ? *PBORDERSIZE
                           : globalState->config.barHeight->value();
  double borderSizeVal = globalState->config.borderSize->value();

  auto [wThickness, hThickness] = borderDimensions(fullThickness);

  double topThickness    = wThickness - borderSizeVal * 2;
  double bottomThickness = topThickness / 2.0; // Half the top thickness
  double sideThickness   = hThickness - borderSizeVal * 2;

  // 3. Convert EVERYTHING to PHYSICAL pixels ONCE
  double pBorder = globalState->config.borderSize->value() * pMonitor->m_scale;
  double pTop    = topThickness * pMonitor->m_scale;
  double pBottom = bottomThickness * pMonitor->m_scale;
  double pSide   = sideThickness * pMonitor->m_scale;

  fullBox.scale(pMonitor->m_scale).round();
  if (fullBox.width < 1 || fullBox.height < 1) return;

  const auto barColor    = CHyprColor(globalState->config.barColor->value());
  const auto accentColor = configColor(globalState->config.borderColor->value());

  g_pHyprOpenGL->scissor(ctx, nullptr);

  // ==========================================
  // 4. Draw OUTER 1px BORDER (Accent)
  // ==========================================
  CBox oTop = fullBox;
  oTop.h    = pBorder;
  g_pHyprOpenGL->renderRect(ctx, oTop, accentColor, {});

  CBox oBottom = fullBox;
  oBottom.y    = fullBox.y + fullBox.h - pBorder;
  oBottom.h    = pBorder;
  g_pHyprOpenGL->renderRect(ctx, oBottom, accentColor, {});

  CBox oLeft = fullBox;
  oLeft.w    = pBorder;
  oLeft.y += pBorder;
  oLeft.h -= pBorder * 2;
  g_pHyprOpenGL->renderRect(ctx, oLeft, accentColor, {});

  CBox oRight = fullBox;
  oRight.x    = fullBox.x + fullBox.w - pBorder;
  oRight.w    = pBorder;
  oRight.y += pBorder;
  oRight.h -= pBorder * 2;
  g_pHyprOpenGL->renderRect(ctx, oRight, accentColor, {});

  // ==========================================
  // 5. Draw MIDDLE BAR (Bar Color)
  // Inset by exactly the outer 1px border
  // ==========================================
  CBox mTop = fullBox;
  mTop.x += pBorder;
  mTop.w -= pBorder * 2;
  mTop.y += pBorder;
  mTop.h = pTop;
  g_pHyprOpenGL->renderRect(ctx, mTop, barColor, {});

  CBox mBottom = fullBox;
  mBottom.x += pBorder;
  mBottom.w -= pBorder * 2;
  mBottom.y = fullBox.y + fullBox.h - pBorder - pBottom;
  mBottom.h = pBottom;
  g_pHyprOpenGL->renderRect(ctx, mBottom, barColor, {});

  CBox mLeft = fullBox;
  mLeft.x += pBorder;
  mLeft.w = pSide;
  mLeft.y = mTop.y + mTop.h; // Start exactly below mTop
  mLeft.h = fullBox.h - (pBorder * 2) - (pTop + pBottom);
  g_pHyprOpenGL->renderRect(ctx, mLeft, barColor, {});

  CBox mRight = fullBox;
  mRight.x    = fullBox.x + fullBox.w - pBorder - pSide;
  mRight.w    = pSide;
  mRight.y    = mTop.y + mTop.h;
  mRight.h    = fullBox.h - (pBorder * 2) - (pTop + pBottom);
  g_pHyprOpenGL->renderRect(ctx, mRight, barColor, {});

  // ==========================================
  // 6. Draw INNER 1px BORDER (Accent)
  // Inset by outer border + middle bar thicknesses
  // ==========================================
  double insetX       = pBorder + pSide;
  double insetYTop    = pBorder + pTop;
  double insetYBottom = pBorder + pBottom;

  CBox iTop = fullBox;
  iTop.x += insetX;
  iTop.w -= insetX * 2;
  iTop.y += insetYTop;
  iTop.h = pBorder;
  g_pHyprOpenGL->renderRect(ctx, iTop, accentColor, {});

  CBox iBottom = fullBox;
  iBottom.x += insetX;
  iBottom.w -= insetX * 2;
  iBottom.y = fullBox.y + fullBox.h - insetYBottom;
  iBottom.h = pBorder;
  g_pHyprOpenGL->renderRect(ctx, iBottom, accentColor, {});

  CBox iLeft = fullBox;
  iLeft.x += insetX;
  iLeft.w = pBorder;
  iLeft.y = iTop.y + iTop.h;
  iLeft.h = fullBox.h - (pBorder * 2) - (pTop + pBottom);
  g_pHyprOpenGL->renderRect(ctx, iLeft, accentColor, {});

  CBox iRight = fullBox;
  iRight.x    = fullBox.x + fullBox.w - insetX;
  iRight.w    = pBorder;
  iRight.y    = iTop.y + iTop.h;
  iRight.h    = fullBox.h - (pBorder * 2) - (pTop + pBottom);
  g_pHyprOpenGL->renderRect(ctx, iRight, accentColor, {});

  // ==========================================
  // 7. Update State
  // ==========================================
  double totalTopExtent    = topThickness + (borderSizeVal * 2);
  double totalBottomExtent = bottomThickness + (borderSizeVal * 2);
  double totalSideExtent   = sideThickness + (borderSizeVal * 2);

  seExtents        = {{totalSideExtent, totalTopExtent}, {totalSideExtent, totalBottomExtent}};
  blastRelativeBox = CBox{0, 0, lastWindowSize.x, lastWindowSize.y}.addExtents(seExtents);

  if (totalTopExtent != fLastHeight || totalSideExtent != fLastWidth) {
    fLastWidth  = totalSideExtent;
    fLastHeight = totalTopExtent;
    g_pDecorationPositioner->repositionDeco(this);
  }
}
