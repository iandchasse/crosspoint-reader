"""Exercise the actual classic Home menu painters against the front-hint boundary."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "freeink-sdk/libs/hardware/PowerManager/test/host"))
from run_sleep_panel import matching_brace


def function(source, marker):
    start = source.index(marker)
    brace = source.index("{", start)
    return source[start:matching_brace(source, brace) + 1]


def main():
    home = (ROOT / "src/activities/home/HomeActivity.cpp").read_text()
    assert "menuHeight = pageHeight - metrics.buttonHintsHeight - menuTop;" in home
    fields = ("menuRowHeight", "menuSpacing", "verticalSpacing", "contentSidePadding",
              "homeTopPadding", "homeCoverTileHeight", "homeMenuTopOffset", "buttonHintsHeight")
    fixtures = []
    painters = []
    for name, path in (("Base", "BaseTheme"), ("Lyra", "lyra/LyraTheme")):
        header = (ROOT / f"src/components/themes/{path}.h").read_text()
        values = [int(re.search(r"\." + field + r"\s*=\s*(\d+)", header)[1]) for field in fields]
        fixtures.append(f"namespace {name}Metrics {{ constexpr Metrics values{{" +
                        ",".join(map(str, values)) + "}; }\n")
        source = (ROOT / f"src/components/themes/{path}.cpp").read_text()
        painters.append(function(source, f"void {name}Theme::drawButtonMenu("))
    third_cover = (ROOT / "src/components/themes/lyra/Lyra3CoversTheme.h").read_text()
    three_height = int(re.search(r"v.homeCoverTileHeight\s*=\s*(\d+)", third_cover)[1])
    harness = r'''
#undef NDEBUG
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
struct Rect { int x,y,width,height; };
struct Metrics { int menuRowHeight,menuSpacing,verticalSpacing,contentSidePadding,
                    homeTopPadding,homeCoverTileHeight,homeMenuTopOffset,buttonHintsHeight; };
enum UIIcon { None };
enum class Color { LightGray };
constexpr int UI_10_FONT_ID=0, UI_12_FONT_ID=1, cornerRadius=4, mainMenuIconSize=28, hPaddingInSelection=2;
const uint8_t* iconForName(UIIcon) { return nullptr; }
struct GfxRenderer {
  std::vector<Rect> rows;
  void fillRect(int x,int y,int w,int h) { rows.push_back({x,y,w,h}); }
  void drawRect(int x,int y,int w,int h) { rows.push_back({x,y,w,h}); }
  void fillRoundedRect(int x,int y,int w,int h,int,Color) { rows.push_back({x,y,w,h}); }
  int getTextWidth(int,const char*) const { return 20; }
  int getLineHeight(int) const { return 18; }
  void drawText(int,int,int,const char*,bool) {}
  void drawIcon(const uint8_t*,int,int,int) {}
};
'''
    for name in ("Base", "Lyra"):
        harness += f"struct {name}Theme {{ void drawButtonMenu(GfxRenderer&, Rect, int, int, " + r'''
const std::function<std::string(int)>&, const std::function<UIIcon(int)>&) const; };
'''
    harness += "".join(fixtures + painters)
    harness += r'''
template <typename Theme> void check(const Metrics& metrics, int height, int coverHeight) {
  const int top = metrics.homeTopPadding + coverHeight + metrics.homeMenuTopOffset;
  const int bottom = height - metrics.buttonHintsHeight;
  const int maxCount = FREEINK_SILKSCREEN_FRONT_KEYS_ONLY ? 7 : 5;
  for (int count=1; count<=maxCount; ++count) {
    for (int selected=-3; selected<count; ++selected) {
      GfxRenderer renderer;
      std::vector<int> labels;
      Theme{}.drawButtonMenu(renderer, {0,top,480,bottom-top}, count, selected,
          [&](int i) { assert(i>=0 && i<count); labels.push_back(i); return std::to_string(i); }, nullptr);
      assert(!labels.empty());
      if (selected>=0) assert(std::find(labels.begin(), labels.end(), selected)!=labels.end());
      for (const auto& row : renderer.rows) assert(row.y>=top && row.y+row.height<=bottom);
    }
  }
}
int main() {
  for (int height : {800,920}) {
    check<BaseTheme>(BaseMetrics::values,height,BaseMetrics::values.homeCoverTileHeight);
    check<LyraTheme>(LyraMetrics::values,height,LyraMetrics::values.homeCoverTileHeight);
    check<LyraTheme>(LyraMetrics::values,height,THREE_COVER_HEIGHT);
  }
}
'''.replace("THREE_COVER_HEIGHT", str(three_height))
    with tempfile.TemporaryDirectory(prefix="home-layout-") as directory:
        source = Path(directory) / "home.cpp"
        source.write_text(harness)
        for front_only in (0, 1):
            executable = Path(directory) / f"home-{front_only}.exe"
            subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Werror",
                            "-Wno-unused-parameter",  # BaseTheme's existing rowIcon parameter is unused.
                            f"-DFREEINK_SILKSCREEN_FRONT_KEYS_ONLY={front_only}", str(source),
                            "-o", str(executable)], check=True)
            subprocess.run([str(executable)], check=True)
            print(f"front-only={front_only}: Home rows and selection fit above hints", flush=True)


if __name__ == "__main__":
    main()
