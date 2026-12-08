# Forced SSD1677 test build

`silkscreen-ssd1677-experimental` uses the normal 800x480 Silkscreen profile
and its existing `SILKSCREEN_DISPLAY_CONTROLLER=ssd1677` override. It forces
SSD1677 before display initialization and skips controller probing on every
boot and wake. The SDK sources and the normal combined build are unchanged.

The standard driver configuration, 20 MHz display SPI, button/power controls,
touch probing, frontlight safeguards, battery and storage policies are retained.
This is separate from the 10 MHz UC8179/SSD2677 4.5-inch experiments. It tests
SSD1677 compatibility; the fitted controller remains unconfirmed.

The application-only tag `silk-ssd1677` separates this experiment from normal
and other experimental SD/OTA updates. A compile-time check requires that tag
to use a single-device standard Silkscreen profile with SSD1677 forced. Switch
builds using the external flash scripts or their matching web manifests.

The flash folder contains bootloader at 0x0, partitions at 0x8000, boot_app0 at
0xe000 and the app at 0x10000. The generated PowerShell script writes these
four parts while preserving NVS and SD contents.

On hardware, capture startup across a reset. Expect
`controller forced by the build: SSD1677 (not probed)`. Check the first full
paint, then page turns, full refresh and all four orientations. Check touch and
frontlight separately, then power-button sleep/wake and sleep current. Record
BUSY waits/timeouts, any flashes without pixels, strips or inverted output.
The earlier UC8179/SSD2677 experiments were reported blank; logs are pending.
Host/build checks cannot establish which controller is fitted or prove physical
panel operation.
