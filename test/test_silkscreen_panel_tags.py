"""Compile the real firmware tag scanner: each panel family rejects the others."""
from pathlib import Path
import os
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
ota_source = (ROOT / "src/network/OtaUpdater.cpp").read_text()
asset_setup = ota_source[ota_source.index("const bool isX4 ="):ota_source.index("bool assetNameSet = false;")]
asset_format = re.search(r"snprintf\(assetName,.*?assetSuffix\);", ota_source, re.S).group()
with tempfile.TemporaryDirectory(prefix="silkscreen-panel-tag-") as directory:
    folder = Path(directory)
    (folder / "BoardConfig.h").write_text("#pragma once\n")
    harness = folder / "tag.cpp"
    harness.write_text(r'''
#include "FirmwareBoardTag.h"
#include "ExpectedBoardName.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
int main() {
  assert(std::string(board_tag::boardName(), board_tag::boardNameLen()) == EXPECTED_NAME);
  {
    struct { const char* getTagName() const { return "v1.2.3"; } } releaseParser;
    /* ASSET_SETUP */
    /* ASSET_FORMAT */
    assert(std::string(assetSuffix) == std::string("-") + EXPECTED_NAME);
    assert(std::string(assetName) == std::string("crosspoint-v1.2.3-") + EXPECTED_NAME + ".bin");
  }
  for (const char* family : {"silkscreen", "silkscreen-368", "silkscreen-750", "silkscreen-576",
                             "silk-450-uc8179", "silk-450-ssd2677", "silk-450-uc8279", "silk-ssd1677"}) {
    const std::string image = std::string("noiseCROSSPOINT-BOARD-V1:") + family + ";tail";
    for (size_t step : {1, 3, 64}) {
      board_tag::Scanner scanner;
      for (size_t offset = 0; offset < image.size(); offset += step)
        scanner.feed(reinterpret_cast<const uint8_t*>(image.data() + offset),
                     std::min(step, image.size() - offset));
      assert(scanner.mismatch() == (std::strcmp(family, EXPECTED_NAME) != 0));
    }
  }
}
'''.replace("/* ASSET_SETUP */", asset_setup).replace("/* ASSET_FORMAT */", asset_format))
    for name, variant in [("silkscreen", []), ("silkscreen-368", ["-DFREEINK_SILKSCREEN_368=1"]),
                          ("silkscreen-750", ["-DFREEINK_SILKSCREEN_750=1"]),
                          ("silkscreen-576", ["-DFREEINK_SILKSCREEN_576=1"]),
                          ("silk-450-uc8179", ["-DFREEINK_SILKSCREEN_450_UC8179=1"]),
                          ("silk-450-ssd2677", ["-DFREEINK_SILKSCREEN_450_SSD2677=1"]),
                          ("silk-450-uc8279", ["-DSILKSCREEN_PANEL_450_UC8279=1"]),
                          ("silk-ssd1677", ["-DCROSSPOINT_SILKSCREEN_SSD1677_TEST=1",
                                            "-DSILKSCREEN_DISPLAY_CONTROLLER=ssd1677"])]:
        binary = folder / (name + (".exe" if os.name == "nt" else ""))
        (folder / "ExpectedBoardName.h").write_text(f'#define EXPECTED_NAME "{name}"\n', encoding="utf-8")
        includes = []
        if name in ("silk-ssd1677", "silk-450-uc8279"):
            includes = ["-I" + str(ROOT / "freeink-sdk/libs/hardware/BoardConfig/include"),
                        "-I" + str(ROOT / "freeink-sdk/libs/hardware/XteinkDetect/test/host/stubs")]
        command = [os.environ.get("CXX", "c++"), "-std=c++17", "-DFREEINK_DEVICE_SILKSCREEN=1",
                   *variant, *includes, "-I" + str(folder),
                   "-I" + str(ROOT / "src/network"), str(harness),
                   str(ROOT / "src/network/FirmwareBoardTag.cpp"), "-o", str(binary)]
        subprocess.run(command, check=True)
        subprocess.run([str(binary)], check=True)
        if name == "silk-ssd1677":
            for override in (None, "uc8279"):
                rejected_command = [arg for arg in command if not arg.startswith("-DSILKSCREEN_DISPLAY_CONTROLLER=")]
                if override:
                    rejected_command.append(f"-DSILKSCREEN_DISPLAY_CONTROLLER={override}")
                rejected = subprocess.run(rejected_command, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
                assert rejected.returncode != 0 and "SSD1677 test tag requires" in rejected.stdout
            print("Forced SSD1677 tag rejects automatic detection and a UC8279 override")
print("Standard and experimental Silkscreen firmware tags reject cross-family SD/OTA updates")
