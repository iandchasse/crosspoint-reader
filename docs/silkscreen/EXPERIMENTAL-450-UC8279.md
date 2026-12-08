# Experimental 800x480 UC8279 manufacturer-waveform build

`silkscreen-450-uc8279-experimental` tests the bonded touch/frontlight
SE045ONQW24 sample on the normal Silkscreen connector. It forces the UC8279d
external-waveform driver at 10 MHz and skips controller probing on boot and wake.
It is monochrome. The regular 4.26/3.68 images and previous experiments keep
their existing driver recipes.

The working bare panel reports `VER=00 0F 68 00 00 FLG=13` with a populated
factory-settings header beginning `A5 A5`. The bonded sample reports
`VER=00 00 45 03 01 FLG=13`; its first 48 MTP bytes are zero except the
`45 03 01` stamp. This motivates host-supplied initialization; it does not
prove the exact controller or that all waveform storage is empty.

## Initialization and waveform choice

The manufacturer supplied `SE0450NQW01-MNG-A0_参考代码_V0.1(2)(1).txt`,
SHA256 `a342b078fb7fb7402816cb0bdb36eb030fe51e7781296a871d4121406595887a`,
and said the same reference supports the bare and bonded samples. This experiment
uses its PSR `3F 4A`, TRES `03 20 02 58`, GSST `00 00 00 00`,
PWR `43 00 78 78 17`, booster `25 25 3C`, VCOM_DC `2A`, PLL `0F`,
gate-scan setting `02` and CDI `D7` from the first paint. All five GC and five
DU tables are copied byte-for-byte from the reference: 42 data bytes per table.
These replace the provisional VCOM `24` and borrowed 3.68-inch waveforms.
No MTP/OTP programming is performed.

The owner confirmed the earlier experiment's alignment correction works.
Keep its X0..799, Y0..479 partial window inside the 800x600 address space,
bottom-first row order and 48,000-byte framebuffer. The manufacturer's active
scan direction uses PSR `3F 4A` without an explicit window; its commented
`37 4A` and `33 4A` alternatives use gates 120..599. A 120-gate window is
therefore not a universal requirement for these panels. PFS `20` is retained
from the tested recipe; the reference does not explicitly program PFS.

This is a waveform/settings comparison, not a literal port of the demo.
Keep separate power-on, refresh and power-off commands with bounded BUSY
checks, and explicit old-plane synchronization. The reference instead uses
AUTO `17 A5`, clears white twice, then sends new-plane data only. Its automatic
old-plane behavior has not been established for these samples. This build
retains the existing first-two-paints GC policy rather than adding two white
startup flashes. It also retains the tested reset timing. The new recipe still
needs hardware comparison on both samples, including contrast and ghosting.

The first two paints after boot or wake use GC, including Quick Resume;
later fast paints use DU against the last
successfully displayed frame. Full and half requests use GC. Both old and new
planes contain 48,000 bytes. The controller retains the old plane; no extra
framebuffer, task, setting or host history allocation is added. Normal
Silkscreen controls, power-button sleep/wake, touch probing, frontlight
safeguards, battery estimator and SD storage remain in place.
Driver-free early/crash sleep uses the UC8279d driver's 60 ms reset settle.

Panel power is switched off after each refresh. A stuck BUSY or missing refresh
assertion logs the failed stage, invalidates the old-frame reference, attempts
reset/power-off/deep-sleep and disables further paints until reset. This
best-effort command sequence is not proof of physical rail shutdown.

The compact tag `silk-450-uc8279` separates SD/OTA updates from all other
Silkscreen builds. Switch experiments with the matching external flash bundle.
Its PowerShell script writes bootloader at 0x0, partitions at 0x8000, boot_app0
at 0xe000 and firmware at 0x10000, preserving NVS and SD contents.
The manufacturer bundle is stored separately in
`flash/manufacturer-silkscreen-450-uc8279-experimental/` at the workspace root.
The earlier aligned bundle remains in `flash/silkscreen-450-uc8279-experimental/`
as a fallback. Both experiments use the same board tag; the version suffix,
startup banner, manifest and source provenance distinguish their recipes.
Both SDK worktrees contain this change. Only the experimental CrossPoint
binary is rebuilt; this does not create a CrossInk manufacturer build.

## Hardware test

1. Close the serial monitor, flash the matching bundle and capture startup.
   Expect `controller forced by the build: UC8279 (not probed)` and
   `UC8279 manufacturer LUT test: 800x480, gates 0..479; SE0450 GC/DU banks`.
2. Check the boot and Home paints. Record BUSY timings, blank or weak output,
   strips, stretching, mirroring, and any `external test stopped` message.
   A stop requires a reset before another paint can be attempted.
   Confirm both edges are visible and the broad left strip/right clipping are
   gone. Check a full refresh as well as page turns.
3. If it paints, test black/white book pages, fast page turns and a full refresh
   in all four orientations. Grayscale/AA is unavailable in this first test.
   Compare contrast, ghosting and refresh times with the earlier aligned build.
   The manufacturer demo performs GC after ten DU updates; use a full refresh
   after ten fast page turns during this comparison and record residual images.
4. Check keys, touch and frontlight separately. Sleep and wake with the power
   button, confirm the initial full paints, then check sleep current.

Host fixtures verify initialization bytes, window/plane sizes, GC/DU choice,
old-plane synchronization, fault handling, facade frame lifetime, forced-profile
policy and update-tag separation. Software checks cannot verify the panel's
voltage requirements, waveforms, orientation, output quality or sleep current.
