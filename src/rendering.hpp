#pragma once

#include <hyprland/src/helpers/memory/Memory.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/helpers/Color.hpp>

auto lighten(const CHyprColor&, double) -> CHyprColor;
auto darken(const CHyprColor&, double) -> CHyprColor;

enum class Win95ButtonType { MINIMIZE, MAXIMIZE, CLOSE };

auto renderButton(int sizePx, Win95ButtonType) -> SP<Render::ITexture>;
auto renderGradient(Config::CGradientValueData* grad) -> SP<Render::ITexture>;
auto renderText(const std::string&, int) -> SP<Render::ITexture>;
