#include "borderppPassElement.hpp"
#include "helpers/memory/Memory.hpp"
#include <hyprland/src/desktop/DesktopTypes.hpp>
#include <hyprland/src/render/pass/ClearPassElement.hpp>
#include <hyprland/src/render/decorations/DecorationPositioner.hpp>
#include <hyprland/src/render/decorations/IHyprWindowDecoration.hpp>
#include <hyprutils/math/Box.hpp>
#include <hyprutils/math/Vector2D.hpp>

#include <cstdint>
#include "globals.hpp"
#include "render/Texture.hpp"

class Hyprwin95Border : public IHyprWindowDecoration {
public:
  Hyprwin95Border(PHLWINDOW);
  virtual ~Hyprwin95Border();

  virtual SDecorationPositioningInfo getPositioningInfo() override;
  virtual void             onPositioningReply(const SDecorationPositioningReply&) override;
  virtual void             draw(Render::CRenderContext&, PHLMONITOR, float const&,
                                const Render::SWindowRenderPresentation&) override;
  virtual eDecorationType  getDecorationType() override;
  virtual void             updateWindow(PHLWINDOW) override;
  virtual void             damageEntire() override;
  virtual uint64_t         getDecorationFlags() override;
  virtual eDecorationLayer getDecorationLayer() override;
  virtual std::string      getDisplayName() override;
  virtual PHLWINDOW        getOwner();
  void                     updateRules();
  void                     onConfigReloaded();

  SP<Hyprwin95Border> pSelf;
  UP<Hyprwin95Bar>    bar;

private:
  void drawPass(Render::CRenderContext&, PHLMONITOR, float const&);
  void drawBarIcons(Render::CRenderContext&, PHLMONITOR, const CBox&);
  void renderTitle(const double&, const double&, const double&);

  SBoxExtents  seExtents;
  PHLWINDOWREF pWindow;

  CBox blastRelativeBox;
  CBox bAssignedGeomtry;

  Vector2D lastWindowPos;
  Vector2D lastWindowSize;

  double fLastWidth  = 0;
  double fLastHeight = 0;

  std::string          sLastTitle;
  SP<Render::ITexture> pTextTex;

  friend class Hyprwin95PPPassElement;
};
