#ifndef STAR_DRAWABLE_PAINTER_HPP
#define STAR_DRAWABLE_PAINTER_HPP

#include "StarDrawable.hpp"
#include "StarRenderer.hpp"
#include "StarAssetTextureGroup.hpp"
#include "StarListener.hpp"

namespace Star {

STAR_CLASS(DrawablePainter);

// Rectangles (in image pixels) that cover every non-transparent texel of an image, from a coarse
// grid with a margin for texture filtering. Returns null when the image should be drawn as one
// quad (small, fully occupied, or too fragmented).
shared_ptr<List<RectF> const> drawableImageCells(AssetPath const& path, Vec2U textureSize);

class DrawablePainter {
public:
  DrawablePainter(RendererPtr renderer, AssetTextureGroupPtr textureGroup);

  void drawDrawable(Drawable const& drawable);

  void cleanup(int64_t textureTimeout);

private:
  shared_ptr<List<RectF> const> visibleCells(AssetPath const& path, Vec2U textureSize);

  RendererPtr m_renderer;
  AssetTextureGroupPtr m_textureGroup;
  HashMap<AssetPath, shared_ptr<List<RectF> const>> m_visibleCells;
  TrackerListenerPtr m_reloadTracker;
};

}

#endif
