"""Verify image writes beyond 64 KiB land at the native framebuffer offset."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

with tempfile.TemporaryDirectory(prefix="direct-pixel-writer-") as directory:
    folder = Path(directory)
    (folder / "HalDisplay.h").write_text("#pragma once\n")
    (folder / "GfxRenderer.h").write_text(r'''
#pragma once
#include <cstdint>
struct GfxRenderer {
  enum RenderMode { BW, GRAYSCALE_MSB, GRAYSCALE_LSB };
  enum Orientation { Portrait, LandscapeClockwise, PortraitInverted, LandscapeCounterClockwise };
  uint8_t* frame;
  int width, height;
  Orientation orientation;
  uint8_t* getWriteTarget() { return frame; }
  int getWriteOriginY() const { return 0; }
  int getWriteRows() const { return height; }
  RenderMode getRenderMode() const { return BW; }
  bool grayPlanesAreAbsolute() const { return false; }
  bool imagesDitheredInBw() const { return false; }
  int getDisplayWidthBytes() const { return width / 8; }
  int getDisplayWidth() const { return width; }
  int getDisplayHeight() const { return height; }
  Orientation getOrientation() const { return orientation; }
};
''')
    test = folder / "test.cpp"
    test.write_text(r'''
#include "DirectPixelWriter.h"
#include <algorithm>
#include <array>
#include <vector>

int main() {
  constexpr int width = 920;
  constexpr int height = 680;
  std::vector<uint8_t> pixels(width / 8 * height, 0xff);
  GfxRenderer renderer{pixels.data(), width, height, GfxRenderer::Portrait};
  struct Position { GfxRenderer::Orientation orientation; int x; int y; };
  const std::array<Position, 4> positions{{
      {GfxRenderer::Portrait, 0, width - 1},
      {GfxRenderer::LandscapeClockwise, 0, 0},
      {GfxRenderer::PortraitInverted, height - 1, 0},
      {GfxRenderer::LandscapeCounterClockwise, width - 1, height - 1},
  }};
  for (const auto& pos : positions) {
    std::fill(pixels.begin(), pixels.end(), 0xff);
    renderer.orientation = pos.orientation;
    DirectPixelWriter writer;
    writer.init(renderer);
    writer.beginRow(pos.y);
    writer.writePixel(pos.x, 0);
    assert(pixels.back() == 0xfe);
    assert(std::count(pixels.begin(), pixels.end(), 0xff) == pixels.size() - 1);
  }
}
''')
    binary = folder / ("test.exe" if os.name == "nt" else "test")
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-I" + str(folder),
                    "-I" + str(ROOT / "lib/GfxRenderer"), "-I" + str(ROOT / "lib/Epub/Epub/converters"),
                    str(test), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("920x680 image writes reach the final physical pixel in all four orientations")
