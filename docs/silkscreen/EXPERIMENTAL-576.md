# Experimental 5.76-inch CrossPoint build

`silkscreen-576-experimental` targets the Good Display **GDEH0576T81**, a
920×680 monochrome SSD2677 panel, on Silkscreen's J2 connector. Its reference
circuit specifies a 24-pin 0.5 mm FPC, 3.3 V logic, a 47 µH inductor and a
2.2 Ω sense resistor. The bench check still needs to confirm the panel's
connector orientation and the display rail under load. Use keys on this build.
Touch, frontlight and grayscale are disabled. EPUB images use black-and-white
dithering, and the text anti-aliasing setting has no effect on this panel.
Only the four front keys are used; side and power inputs are disabled.
Physical Right wakes the device and its wake contact is consumed until
release. See [four-button controls](FOUR-BUTTON-CONTROLS.md) for keyboard entry,
the Sleep menu and the required wake/current checks.

Build and freeze the firmware from `crosspoint-reader` in Git Bash.

```sh
scripts/silkscreen/pio_locked.sh silkscreen-576 pio run -e silkscreen-576-experimental
python -I -X utf8 scripts/silkscreen/freeze_images.py silkscreen-576-experimental
```

The image has board tag `silkscreen-576`. Use the full USB flash bundle to
switch panel families. SD and OTA updates check the board tag. Disconnect
both the battery and USB before changing the panel on J2.

## Display path

FreeInk's SSD2677 driver uses this panel's 920×680 initialization, native scan
order, active-low BUSY and 10 MHz SPI. It uses the panel's OTP waveforms. The
first paint after boot, wake or resync uses full refresh. Half also uses the
full waveform. Fast sends the prior and current frames for a differential
refresh. A BUSY timeout resets the controller and invalidates the history.
The next paint reinitializes the controller and uses full refresh. If history
allocation fails, full refresh still works.
The driver waits for each refresh, then powers down the panel's analog rails.
This adds a power-on and power-off delay to each paint.

The full waveform uses the reference driver’s 21–30 °C selector. This first
build is for room-temperature testing. The renderer's 78,200-byte framebuffer
uses PSRAM first. The driver retains another 78,200 bytes in PSRAM for the
last displayed frame and streams the packed pixel pairs in 1 KiB chunks.

Panel references are the [Good Display panel specification](https://www.good-display.com/companyfile/1807.html)
and the [GxEPD2 GDEH0576T81 implementation](https://github.com/ZinggJM/GxEPD2/blob/master/src/gdeh/GxEPD2_576_GDEH0576T81.cpp).
The latter uses active-low BUSY, consistent with the SSD2677 driver. The
panel specification calls the pin `BUSY_N` and describes an active-high signal.

## Device check

On the first boot, inspect both edges of the first paint and check key
navigation in all four orientations. Alternate pages with different coverage
to make sure Fast refresh erases the previous page. A full refresh should
clear residual images. Sleep and wake once and confirm the first wake paint
uses full refresh. Check the panel supply during refresh and compare sleep
current with the usual panel. Record serial output and the FPC label if
BUSY times out, the scan is clipped or the panel stays blank.
