# Retained four-button fallback

This describes the disabled fallback. Current experimental 5.76/7.5-inch
builds use [full controls and menu handedness](LARGE-PANEL-CONTROLS.md).
The fallback remains behind `FREEINK_SILKSCREEN_FRONT_KEYS_ONLY=0`, with its
profile derivation and tests retained for boards that lack the other keys.
It is an archival reference, not a supported alternate build switch. Reusing
it requires adapting the profiles and the new handedness mapping together.

When enabled, this fallback limits the `silkscreen-750-experimental` and
`silkscreen-576-experimental` builds to Back, Select, Left and Right.
Their SDK profiles disable the side ladder and physical power input. The
4.26-inch and 3.68-inch profiles keep their existing inputs and wake source.
There are no new settings, tasks or framebuffer allocations.

## Navigation

- Left/Right moves through lists and turns pages. Select opens or confirms;
  Back returns or cancels. Existing orientation-aware page navigation remains.
- Hold Back for one second to return Home. An open reader menu may close first;
  hold Back again to leave the reader. Holding Back on Home stays on Home.
  Rolling from another held key starts a fresh hold; it cannot trigger Home,
  cursor editing or a remapping escape immediately.
- Home has a Sleep entry in both themes. Settings → General and the EPUB
  reader menu also offer Sleep and Refresh. The toolbar reader exposes these
  through More. These actions use the existing sleep and refresh owners.
  Home menu rows page with the selection when they do not fit above the footer.
- To sleep without opening a menu, hold **physical Back + Select** together
  for about one second, then release all front buttons. Select is labelled
  `OK` on the PCB. This shortcut ignores remapping and screen orientation.
  The menu labels show the shortcut; Settings → General → Sleep explains the
  hold and release. Releasing or leaving the chord band before the hold
  threshold cancels the sleep request.
  The shortcut is disabled while USB Drive owns the SD card; exit USB Drive first.
- The cover-grid theme now lets Left/Right traverse every book and tab in
  sequence. This shared fix also helps devices with side buttons; their
  Up/Down band shortcut is retained.
- On the keyboard, Left/Right chooses a row, and a short Select enters that
  row without typing. Left/Right then chooses a key; Select types it. Back
  returns to row selection; Back from row selection cancels. The selected
  row's first key has an outline until key selection begins.
- Hold Select in row selection to edit the text cursor. Left/Right moves by
  a UTF-8 character; Back returns to rows. A short Select also returns to rows,
  except on the password visibility control, where it toggles visibility.
  Existing long-key alternatives remain available.
- In button remapping, hold **physical** Back to cancel or **physical** Select
  to reset to the default layout, then release. These escapes ignore the
  logical mapping, including while the final assignment awaits release.
  Assigning all four roles and releasing saves as before.

Unsupported side-button hints and on-device power/side-button settings are hidden on
these two builds. Stored preferences remain available when switching builds.

## Sleep and wake

Choose Sleep from a menu, use the Back + Select shortcut, or use the existing
auto-sleep timeout. Press and
release **physical Right** to wake, irrespective of remapping. Its first ADC
ladder band is 0–200 mV on IO1, suitable for the ESP32-S3's active-low EXT1
input. Other ladder keys are not guaranteed wake controls; analog levels may
also cause a wake depending on their digital interpretation.

The SDK uses the existing bounded release wait and stuck-key release wake.
It does not add a ULP/timer wake, internal pulls or an RTC-peripheral keep-on
override. After an IO1 deep-sleep wake, the input manager releases the pad's
RTC ownership and suppresses the whole wake contact until the ladder reports
a stable release. The wake contact cannot also turn a page, even if it rolls
onto another ladder key. Cold-boot input is handled normally.

This follows Espressif's
[EXT1 wake and pad reuse requirements](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/sleep_modes.html).
It uses a digital wake source rather than sampling the ladder during sleep.
Wake reliability, leakage and sleep current still require a real board check.
The default logo sleep screen and OTA completion message explain Right wake;
book-cover and custom-image sleep screens keep their existing appearance.

## Chord implementation and bench check

The awake-only shortcut uses the existing averaged ADC samples, with no new
sampling task. The Back + Select combination is nominally 1,966 mV. A reading
must be outside every clean single-key window and inside 1,850–2,050 mV for
at least two samples spanning 40 ms before the chord owns the contact. It must
remain in that band until at least 750 ms from the first sample. Sleep is
requested only after the normal decoder reports a stable full release; a partially released
or rolled contact cannot put the device to sleep with its wake line held.

Single edge samples do not consume ordinary keys. A cancelled chord is consumed
through full release. Ordinary activities pause during the qualified contact;
the sleep transition still performs teardown and enters the selected sleep screen.
USB storage servicing continues, and USB Drive ignores the sleep event while
it owns the SD card. Other manual sleep events follow the existing main-loop
sleep path and its synchronous-transfer deferral. The shortcut does
not add a wake source or bypass power/storage cleanup.

The voltage band is derived from the resistor values, not a measurement on
these panels. On hardware, confirm that held Back + Select stays inside it,
and Back/Select alone stay in their existing clean windows. Test on battery
and USB, with normal reader/radio activity. If the chord does not recognize,
capture the existing ADC ladder trace before changing thresholds. Do not widen
the band into a clean key window. Right + another key still reads as Right.

## Verification

Host checks exercise the production navigation and wake functions:

```sh
python3 test/test_four_button_navigation.py
python3 test/test_four_button_home_layout.py
python3 freeink-sdk/libs/hardware/PowerManager/test/host/run_wake_buttons.py
```

The navigation fixture compiles with four-button mode on and off, covering
keyboard row/key/cursor modes, remapping escapes, cover-grid traversal,
repeats, Home gestures and deferred actions. The wake fixture compiles the
4.26, 3.68, 7.5 and 5.76 profiles, recording pad ownership, wake polarity,
release timeout, missing-input fallback and wake-contact filtering.
It also exercises chord qualification/release through the actual SDK update
and outer debounce, including delayed-release suppression and wake contact
rollover. `InputManager/test/host/run.sh` includes pure chord timing tests.
The application fixture `test/test_sleep_chord_transition.py` executes the
production sleep transition and teardown with the chord's release frame still
consumed, checking current/stacked activity exit and SleepActivity entry.
The Home layout fixture checks that each selectable row fits above the hints,
including Lyra's three-cover theme.

On each large panel, check all four orientations, every Home book/tab,
keyboard entry (including passwords and alternate characters), remapping,
EPUB menu/toolbar actions and Back navigation from other reader formats.
Sleep and wake with a short Right press, hold it through wake, and roll onto
another key before releasing. No wake contact should reach the UI. Check
auto-sleep, a held key during sleep entry, sleep current and repeated wakes.
Host checks do not establish physical ADC thresholds or measure heap/current.
