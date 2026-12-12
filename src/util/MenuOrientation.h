#pragma once

#include <BoardConfig.h>
#include <GfxRenderer.h>

#if FREEINK_SILKSCREEN_LARGE_PANEL
#include "CrossPointSettings.h"
#endif

inline GfxRenderer::Orientation menuOrientation() {
#if FREEINK_SILKSCREEN_LARGE_PANEL
  return SETTINGS.menuHandedness == CrossPointSettings::LEFT_HANDED ? GfxRenderer::Portrait
                                                                    : GfxRenderer::PortraitInverted;
#else
  return GfxRenderer::Portrait;
#endif
}

#if FREEINK_SILKSCREEN_LARGE_PANEL
// Chrome can use the menu frame while the stored page remains in its book frame.
// The caller holds the render lock throughout the scope.
class MenuOrientationScope {
  GfxRenderer& renderer;
  const GfxRenderer::Orientation previous;

 public:
  explicit MenuOrientationScope(GfxRenderer& renderer) : renderer(renderer), previous(renderer.getOrientation()) {
    renderer.setOrientation(menuOrientation());
  }
  ~MenuOrientationScope() { renderer.setOrientation(previous); }
  MenuOrientationScope(const MenuOrientationScope&) = delete;
  MenuOrientationScope& operator=(const MenuOrientationScope&) = delete;
};
#endif
