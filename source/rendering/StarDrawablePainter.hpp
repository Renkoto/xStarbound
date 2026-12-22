#ifndef STAR_DRAWABLE_PAINTER_HPP
#define STAR_DRAWABLE_PAINTER_HPP

#include "StarDrawable.hpp"
#include "StarImage.hpp"
#include "StarRenderer.hpp"
#include "StarAssetTextureGroup.hpp"
#include "StarListener.hpp"

namespace Star {

STAR_CLASS(DrawablePainter);

// Rectangles (in image pixels) that cover every non-transparent texel of an image on a grid of
// cell x cell texels, with margin texels around each used texel for texture filtering. The
// rectangles are merged into as few pieces as possible. Returns an empty list for an image that
// draws nothing, and null when more than maxRects rectangles would be needed.
shared_ptr<List<RectF> const> imageCellRects(Image const& image, unsigned cell, unsigned margin, size_t maxRects);

// Rectangles (in image pixels) that cover every non-transparent texel of an image: either the
// bounds of its content when that is smaller than the image, or, when that saves enough area, a
// grid of cells. Returns an empty list when the image draws nothing.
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
