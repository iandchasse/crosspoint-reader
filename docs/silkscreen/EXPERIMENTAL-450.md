# Experimental 4.5-inch forced-controller tests

The later [UC8279 external-waveform experiment](EXPERIMENTAL-450-UC8279.md)
tests explicit initialization and external GC/DU tables at 800x480. The two
earlier recipes below did not produce readable output on the owner's sample:
UC8179 stayed blank; SSD2677 produced weak stretched pixels and BUSY timeouts.

These CrossPoint builds test the SE045ONQW24 sample on the usual Silkscreen
display connector. They assume 800x480 visible pixels. Neither controller choice
has been confirmed on this sample. Both tests use a 10 MHz display SPI clock.

| Environment | Forced controller | Initialization |
| --- | --- | --- |
| `silkscreen-450-uc8179-experimental` | UC8179 | Existing X4 driver; 800x480 visible, 800x600 addressed |
| `silkscreen-450-ssd2677-experimental` | SSD2677 | Existing monochrome OTP path; GDEH0576T81 reference timing adapted to 800x480 |

Each build selects its controller before display initialization and skips the
display-bus probe on every boot and wake. This is a diagnostic build choice,
not an automatic identification result. The regular 4.26/3.68 and large-panel
profiles retain their existing controller policy.

Both tests retain the normal Silkscreen front and side buttons, power-button
sleep/wake, FT6336U touch probing, frontlight policy, battery estimator and SD
storage. Bonded touch hardware must still match the supported touch wiring and
controller. These are separate peripherals from the display controller.

The SSD2677 test is monochrome: full/half requests use the full OTP waveform,
fast requests use differential refresh after a successful full paint, and a wake
requires a full paint. It retains one 48,000-byte old frame for differential
updates, allocated in PSRAM. Allocation failure falls back to full refresh.
Panel rails power off after each refresh; timeouts invalidate the reference and
require initialization/full refresh again. The reference timing and OTP selection
are experimental on this glass. UC8179 retains the existing X4 driver behavior.
No tasks, persistent settings or app-level display access are added.

Each image has a distinct board tag (`silk-450-uc8179` or
`silk-450-ssd2677`). SD/OTA updates reject the standard builds and the other
experiment. Switch tests using the matching external flash bundle, not the
on-device updater. The usual NVS and SD data are preserved by the flash scripts.

## Device check

1. Flash one matching bundle. Capture serial output across a reset. Expect
   `[XTDET] controller forced by the build: UC8179 (not probed)` or `SSD2677`.
2. Check a full paint of the boot/Home screen before testing fast refresh.
   Record whether it draws, flashes without drawing, paints only a strip,
   appears mirrored, or reports BUSY timeouts.
3. If it paints, open a book and test page turns and full refresh in all four
   orientations. The SSD2677 build has no grayscale. Check touch, keys and
   frontlight separately after confirming the first display paint.
4. Sleep with the power button and wake again. Confirm a complete repaint and
   repeat a few page turns. Check normal sleep current on hardware.
5. Repeat with the other controller bundle and compare logs and images. A blank
   result does not identify the fitted controller; keep the original working
   UC8279 panel/build as a comparison.

Host fixtures verify forced profiles, single-driver selection, wire geometry,
SSD2677 packing/history/timeout handling and update-tag separation. They cannot
verify this sample's controller, OTP contents, display rails or physical output.
