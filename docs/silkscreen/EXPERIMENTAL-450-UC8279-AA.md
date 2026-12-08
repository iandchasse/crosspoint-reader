# Experimental 4.5-inch UC8279 grayscale

Environment: `silkscreen-450-uc8279-aa-experimental`. This CrossPoint test adds
the existing UC8279d X3 grayscale pipeline to the manufacturer 800x480 panel
recipe. It is intended for comparison on the bare and bonded touch/frontlight
panels. Tone separation, ghosting and refresh duration still need device tests.

The November 27 monochrome fallback is preserved in
`flash/manufacturer-silkscreen-450-uc8279-experimental/` at the workspace root,
with archive `flash/silkscreen-450-uc8279-manufacturer-20261127.zip`.
The new bundle uses its own `flash/silkscreen-450-uc8279-aa-experimental/` folder.
Both use board tag `silk-450-uc8279`; the version suffix and startup banner
identify the recipe. Use the matching external flash bundle when switching.

## Display recipe

- Keep the manufacturer's PSR `3F 4A`, TRES 800x600, PWR `43 00 78 78 17`,
  booster `25 25 3C`, VCOM `2A`, PLL `0F`, gate setting `E1=02` and CDI `D7`.
- Keep the working X0..799/Y0..479 window, bottom-first 100-byte rows,
  48,000-byte framebuffer and 10 MHz SPI clock. The manufacturer GC/DU banks
  remain the B/W refresh and cleanup waveforms.
- Enable the existing X3 `XTF_PRE_BW_MID` conditioning pass (`E0=02`, `E5=5A`),
  `XTF_AA` text overlay bank and `XTH4` absolute/direct four-tone image bank.
  These grayscale banks are borrowed from the X3, not supplied or calibrated
  by this panel's manufacturer. No voltage retuning or MTP/OTP writes are added.
- Grayscale whole-plane and strip uploads use the active 800x480 dimensions
  and the same gate mapping as the working B/W path. The existing text-AA
  setting controls the reader overlay. Inverted rendering keeps the existing
  B/W fallback.
- Every experimental waveform powers off afterward, including conditioning
  and grayscale. Missing BUSY assertion or PON/refresh/POF timeout invokes the
  existing reset/power-off/deep-sleep fault latch. A reset is required before
  another paint. B/W startup clears and wake resynchronization are retained.

## Ownership and resources

`SILKSCREEN_PANEL_450_UC8279_AA=1` requires the existing external-UC8279
Silkscreen profile. The default is off. The SDK driver owns the existing
controller/plane/fault state; this adds no driver state, allocation, task,
setting, persistence or public API. Other profiles and the monochrome target
retain their existing grayscale and power policies.

CrossPoint already owns grayscale rendering through its HAL. On this PSRAM
board its tiled reader can retain two 48,000-byte gray planes in a single
96,000-byte PSRAM allocation alongside the existing framebuffer. If that
allocation fails, the existing path uses an 8,000-byte checked strip scratch;
if that also fails, it logs and skips refinement. This test introduces no new
allocation mechanism. Runtime heap, power and the extra waveform time require
measurement on the device. Both SDK worktrees carry the same changes; only the
new CrossPoint target is rebuilt. CrossInk binaries are unchanged.

## Device comparison

1. Flash the new bundle and capture startup. Expect
   `UC8279 AA test: 800x480, gates 0..479; SE0450 B/W + X3 gray banks`.
   Check that both edges are visible and alignment matches the fallback.
2. Use the same book, font, size and frontlight on both panels. Turn text AA
   off, then on. Expect intermediate gray edge pixels with AA on. Record any
   washed-out text, dark halos, missing tones, stripes or refresh failures.
3. Check a four-tone image as well as text. Compare with the same image on an
   SSD1677 panel; apparent gray separation and update time are separate results.
4. Test portrait, inverted portrait, landscape CW and landscape CCW. After ten
   fast page turns, request a clean refresh and inspect residual images. Return
   from a gray image to a B/W menu and check that no image or gray masks remain.
5. Sleep and wake from Home and the reader, including Quick Resume. Check keys,
   touch, frontlight, sleep current and internal/PSRAM free/largest-block values.
   A timeout or `external test stopped` log requires a reset; compare against
   the preserved monochrome bundle if output is poor.

Host checks verify the command/plane contract, not physical grayscale quality.
