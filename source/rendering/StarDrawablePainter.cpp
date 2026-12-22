#include "StarDrawablePainter.hpp"
#include "StarAssets.hpp"
#include "StarImage.hpp"
#include "StarRoot.hpp"

namespace Star {

shared_ptr<List<RectF> const> drawableImageCells(AssetPath const& path, Vec2U textureSize) {
  auto image = Root::singleton().assets()->tryImage(path);
  if (!image || image->size() != textureSize)
    return {};
  if (image->pixelFormat() != PixelFormat::RGBA32 && image->pixelFormat() != PixelFormat::BGRA32)
    return {};

  unsigned width = image->width(), height = image->height();
  // Small images are cheaper to draw as one quad.
  if (width < 64 || height < 64)
    return {};

  unsigned const cell = 16;
  unsigned const margin = 2;
  unsigned cols = (width + cell - 1) / cell, rows = (height + cell - 1) / cell;
  List<uint8_t> used((size_t)cols * rows, 0);
  uint8_t const* data = image->data();
  for (unsigned y = 0; y < height; ++y) {
    uint8_t const* row = data + (size_t)y * width * 4;
    for (unsigned x = 0; x < width; ++x) {
      if (row[x * 4 + 3] == 0)
        continue;
      // Mark the cell of this texel and any neighbour cell within the filtering margin.
      unsigned cx0 = (x >= margin ? x - margin : 0) / cell, cx1 = std::min(width - 1, x + margin) / cell;
      unsigned cy0 = (y >= margin ? y - margin : 0) / cell, cy1 = std::min(height - 1, y + margin) / cell;
      for (unsigned cy = cy0; cy <= cy1; ++cy)
        for (unsigned cx = cx0; cx <= cx1; ++cx)
          used[(size_t)cy * cols + cx] = 1;
    }
  }

  // Merge horizontal runs, then runs with identical extents on consecutive rows.
  struct Run { unsigned x0, x1, y0, y1; };
  List<Run> open, finished;
  for (unsigned cy = 0; cy < rows; ++cy) {
    List<Run> current;
    for (unsigned cx = 0; cx < cols;) {
      if (!used[(size_t)cy * cols + cx]) { ++cx; continue; }
      unsigned start = cx;
      while (cx < cols && used[(size_t)cy * cols + cx]) ++cx;
      current.append({start, cx, cy, cy + 1});
    }
    List<Run> nextOpen;
    for (auto const& run : current) {
      bool merged = false;
      for (auto& o : open) {
        if (o.x0 == run.x0 && o.x1 == run.x1 && o.y1 == cy) {
          o.y1 = cy + 1;
          nextOpen.append(o);
          o.x0 = o.x1 = 0; // consumed
          merged = true;
          break;
        }
      }
      if (!merged)
        nextOpen.append(run);
    }
    for (auto const& o : open)
      if (o.x1 != 0)
        finished.append(o);
    open = std::move(nextOpen);
  }
  for (auto const& o : open)
    finished.append(o);

  // Only split when the pieces are few and skip a good part of the image bounds. More quads or
  // mostly full images cost more than they save.
  if (finished.size() > 1 && finished.size() <= 64) {
    uint64_t cellArea = 0;
    unsigned bx0 = cols, bx1 = 0, by0 = rows, by1 = 0;
    for (auto const& run : finished) {
      cellArea += (uint64_t)(run.x1 - run.x0) * (uint64_t)(run.y1 - run.y0);
      bx0 = std::min(bx0, run.x0);
      bx1 = std::max(bx1, run.x1);
      by0 = std::min(by0, run.y0);
      by1 = std::max(by1, run.y1);
    }
    uint64_t boundsArea = (uint64_t)(bx1 - bx0) * (uint64_t)(by1 - by0);
    if (boundsArea > 0 && cellArea * 4 <= boundsArea * 3) {
      auto rects = make_shared<List<RectF>>();
      for (auto const& run : finished)
        rects->append(RectF(Vec2F(run.x0 * cell, run.y0 * cell),
            Vec2F(std::min(width, run.x1 * cell), std::min(height, run.y1 * cell))));
      return rects;
    }
  }

  return {};
}

DrawablePainter::DrawablePainter(RendererPtr renderer, AssetTextureGroupPtr textureGroup) {
  m_renderer = std::move(renderer);
  m_textureGroup = std::move(textureGroup);
  m_reloadTracker = make_shared<TrackerListener>();
  Root::singleton().registerReloadListener(m_reloadTracker);
}

shared_ptr<List<RectF> const> DrawablePainter::visibleCells(AssetPath const& path, Vec2U textureSize) {
  if (auto found = m_visibleCells.ptr(path))
    return *found;

  auto cells = drawableImageCells(path, textureSize);
  if (m_visibleCells.size() > 1024)
    m_visibleCells.clear();
  m_visibleCells.set(path, cells);
  return cells;
}

void DrawablePainter::drawDrawable(Drawable const& drawable) {
  Vec4B color = drawable.color.toRgba();
  auto& primitives = m_renderer->immediatePrimitives();

  if (auto linePart = drawable.part.ptr<Drawable::LinePart>()) {
    auto line = linePart->line;
    line.translate(drawable.position);
    Vec2F left = Vec2F(vnorm(line.diff())).rot90() * linePart->width / 2.0f;

    float fullbright = drawable.fullbright ? 0.0f : 1.0f;
    auto& primitive = primitives.emplace_back(std::in_place_type_t<RenderQuad>(),
        line.min() + left,
        line.min() - left,
        line.max() - left,
        line.max() + left,
        color, fullbright);
    if (auto* endColor = linePart->endColor.ptr()) {
      RenderQuad& quad = primitive.get<RenderQuad>();
      quad.c.color = quad.d.color = endColor->toRgba();
    }
  } else if (auto polyPart = drawable.part.ptr<Drawable::PolyPart>()) {
    PolyF poly = polyPart->poly;
    poly.translate(drawable.position);

    primitives.emplace_back(std::in_place_type_t<RenderPoly>(), poly.vertexes(), color, 0.0f);

  } else if (auto imagePart = drawable.part.ptr<Drawable::ImagePart>()) {
    TexturePtr texture = m_textureGroup->loadTexture(imagePart->image);
    if (!texture) return;

    Vec2F textureSize(texture->size());
    Mat3F transformation = Mat3F::translation(drawable.position) * imagePart->transformation;
    float param1 = drawable.fullbright ? 0.0f : 1.0f;

    auto appendQuad = [&](RectF const& texRect) {
      Vec2F lowerLeft = transformation.transformVec2(Vec2F(texRect.xMin(), texRect.yMin()));
      Vec2F lowerRight = transformation.transformVec2(Vec2F(texRect.xMax(), texRect.yMin()));
      Vec2F upperRight = transformation.transformVec2(Vec2F(texRect.xMax(), texRect.yMax()));
      Vec2F upperLeft = transformation.transformVec2(Vec2F(texRect.xMin(), texRect.yMax()));

      primitives.emplace_back(std::in_place_type_t<RenderQuad>(), texture,
          lowerLeft, Vec2F{texRect.xMin(), texRect.yMin()},
          lowerRight, Vec2F{texRect.xMax(), texRect.yMin()},
          upperRight, Vec2F{texRect.xMax(), texRect.yMax()},
          upperLeft, Vec2F{texRect.xMin(), texRect.yMax()},
          color, param1);
    };

    // Draw only the parts of the image that have something in them (same picture, less fill).
    if (auto cells = visibleCells(imagePart->image, texture->size())) {
      for (RectF const& cellRect : *cells)
        appendQuad(cellRect);
    } else {
      appendQuad(RectF(Vec2F(), textureSize));
    }
  }
}

void DrawablePainter::cleanup(int64_t textureTimeout) {
  m_textureGroup->cleanup(textureTimeout);
  if (m_reloadTracker->pullTriggered())
    m_visibleCells.clear();
}

}
