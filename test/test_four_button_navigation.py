#!/usr/bin/env python3
"""Run production keyboard, cover-grid navigation and Home gesture code on a host."""
from pathlib import Path
import os
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HERE = ROOT / "test/four_button_navigation"
sys.path.insert(0, str(ROOT / "freeink-sdk/libs/hardware/PowerManager/test/host"))
from run_sleep_panel import matching_brace


def function(text, signature):
    assert text.count(signature) == 1, signature
    start = text.index(signature)
    brace = text.index("{", start)
    return text[start:matching_brace(text, brace) + 1] + "\n"


def main():
    keyboard = (ROOT / "src/activities/util/KeyboardEntryActivity.cpp").read_text()
    keyboard_header = (ROOT / "src/activities/util/KeyboardEntryActivity.h").read_text()
    home = (ROOT / "src/activities/home/HomeActivity.cpp").read_text()
    home_header = (ROOT / "src/activities/home/HomeActivity.h").read_text()
    mapped = (ROOT / "src/MappedInputManager.cpp").read_text()
    mapped_header = (ROOT / "src/MappedInputManager.h").read_text()
    assert "updateFrontContact();" in function(mapped, "void MappedInputManager::update(")
    remap = (ROOT / "src/activities/settings/ButtonRemapActivity.cpp").read_text()
    manager_header = (ROOT / "src/activities/ActivityManager.h").read_text()
    loop = function(home, "void HomeActivity::loop()")
    start = loop.index("  if (coverGridUi) {")
    end = matching_brace(loop, loop.index("{", start))
    home_nav = ("void HomeActivity::loop() {\nconst int menuCount = getMenuItemCount();\n"
                "auto activateSelection = [this] { activated = selectorIndex; };\n" + loop[start:end + 1] + "\n}\n")
    snippets = "".join(function(keyboard, signature) for signature in (
        "void KeyboardEntryActivity::loop()", "void KeyboardEntryActivity::moveSelectionRow(",
        "void KeyboardEntryActivity::moveSelectionCol(", "void KeyboardEntryActivity::moveSelectionLinear(",
        "void KeyboardEntryActivity::clampSelection()",
        "const fui::KeyboardKey* KeyboardEntryActivity::selectedKey() const",
        "size_t KeyboardEntryActivity::utf8Prev(", "size_t KeyboardEntryActivity::utf8Next(",
    ))
    snippets += function(home, "int HomeActivity::getMenuItemCount() const") + home_nav
    snippets += function(mapped, "bool MappedInputManager::wasHomeGesture() const")
    snippets += function(remap, "void ButtonRemapActivity::loop()")
    snippets += function(remap, "void ButtonRemapActivity::applyTempMapping()")
    snippets += "#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY\n" + function(remap, "bool ButtonRemapActivity::handleHomeGesture()") + "#endif\n"
    focus = re.search(r"#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY\n  enum class ButtonFocus.*?#endif", keyboard_header, re.S)
    assert focus
    with tempfile.TemporaryDirectory(prefix="crosspoint-four-buttons-") as directory:
        scratch = Path(directory)
        (scratch / "navigation_under_test.inc").write_text(snippets)
        (scratch / "keyboard_focus_fields.inc").write_text(focus[0])
        (scratch / "home_index_methods.inc").write_text(
            function(home_header, "static int menuItemToIndex(") + function(home_header, "static HomeMenuItem indexToMenuItem("))
        (scratch / "mapped_capability.inc").write_text(function(mapped_header, "bool hasOnlyFrontButtons() const"))
        contact_fields = re.search(r"#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY\n  void updateFrontContact.*?#endif",
                                   mapped_header, re.S)
        assert contact_fields
        (scratch / "front_contact_fields.inc").write_text(contact_fields[0])
        (scratch / "front_contact_methods.inc").write_text(
            "#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY\n" +
            function(mapped, "void MappedInputManager::updateFrontContact() const").replace(
                "MappedInputManager::", "ContactTiming::") + "#endif\n" +
            function(mapped, "unsigned long MappedInputManager::getHeldTime() const").replace(
                "MappedInputManager::", "ContactTiming::"))
        (scratch / "system_action_methods.inc").write_text(
            function(manager_header, "void requestSystemAction(") + function(manager_header, "SystemAction takeSystemAction()"))
        for front_only in (0, 1):
            executable = scratch / f"navigation-{front_only}"
            subprocess.run([
                os.environ.get("CXX", "c++"), "-std=c++20", "-Wall", "-Wextra", "-Werror",
                f"-DFREEINK_SILKSCREEN_FRONT_KEYS_ONLY={front_only}", "-I", str(HERE), "-I", str(scratch),
                "-I", str(ROOT / "src/util"), "-I", str(ROOT / "freeink-sdk/libs/ui/FreeInkUI/include"),
                str(HERE / "NavigationTest.cpp"), str(ROOT / "src/util/ButtonNavigator.cpp"), "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)
            print(f"front-only={front_only}: keyboard, cover-grid, repeat and Home checks passed", flush=True)


if __name__ == "__main__":
    main()
