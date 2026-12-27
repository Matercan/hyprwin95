#include "rendering.hpp"
#include "cairo.h"
#include "globals.hpp"

#include "helpers/Color.hpp"
#include "render/Renderer.hpp"
#include "render/Texture.hpp"

auto lighten(const CHyprColor& c, double amt) -> CHyprColor {
  auto hsl = c.asHSL();
  hsl.l += amt;
  return CHyprColor(Hyprgraphics::CColor(hsl), 1.0f);
}
auto darken(const CHyprColor& c, double amt) -> CHyprColor {
  auto hsl = c.asHSL();
  hsl.l -= amt;
  return CHyprColor(Hyprgraphics::CColor(hsl), 1.0f);
}

auto renderButton(int size, Win95ButtonType type) -> SP<Render::ITexture> {
  const double     s       = size;
  const CHyprColor face    = globalState->config.barColor->value();
  const CHyprColor iconCol = globalState->config.borderColor->value();

  const auto hi = lighten(face, 0.5); // top/left highlight
  const auto lo = darken(face, 0.6);  // bottom/right shadow

  auto surf = std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)>(
    cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size), cairo_surface_destroy);

  cairo_t* cr = cairo_create(surf.get());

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

  cairo_destroy(cr);

  return Render::renderer()->createTexture(surf.get());
}

auto renderGradient(Config::CGradientValueData* grad) -> SP<Render::ITexture> {
  const int      texSize    = 256;
  const Vector2D bufferSize = {texSize, texSize};

  const auto CAIROSURFACE =
    cairo_image_surface_create(CAIRO_FORMAT_ARGB32, bufferSize.x, bufferSize.y);

  // Check if Cairo actually succeeded, dummy!
  if (cairo_surface_status(CAIROSURFACE) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(CAIROSURFACE);
    return nullptr;
  }

  const auto CAIRO = cairo_create(CAIROSURFACE);

  cairo_save(CAIRO);
  cairo_set_operator(CAIRO, CAIRO_OPERATOR_CLEAR);
  cairo_paint(CAIRO);
  cairo_restore(CAIRO);

  cairo_pattern_t* pattern = cairo_pattern_create_linear(0, 0, 0, bufferSize.y);

  double numColors = grad->m_colors.size();
  if (numColors < 2) numColors = 2;

  for (unsigned long i = 0; i < grad->m_colors.size(); i++) {
    double stop = sc<double>(i) / (numColors - 1.0);
    cairo_pattern_add_color_stop_rgba(pattern, stop, grad->m_colors[i].r, grad->m_colors[i].g,
                                      grad->m_colors[i].b, grad->m_colors[i].a);
  }

  cairo_rectangle(CAIRO, 0, 0, bufferSize.x, bufferSize.y);
  cairo_set_source(CAIRO, pattern);
  cairo_fill(CAIRO);
  cairo_pattern_destroy(pattern);

  cairo_surface_flush(CAIROSURFACE);

  auto tex = Render::renderer()->createTexture(CAIROSURFACE);

  cairo_destroy(CAIRO);
  cairo_surface_destroy(CAIROSURFACE);

  return tex;
}

auto renderText(const std::string& text, int height) -> SP<Render::ITexture> {
  const auto       FONT      = globalState->config.barTextFont->value();
  const CHyprColor textColor = globalState->config.textColor->value();
  constexpr auto   WEIGHT    = 400;

  return Render::renderer()->renderText(text, textColor, height, false, FONT);
}
