# Charger compatibility

The same Silkscreen reader images support the older TP4056 assemblies and the
Rev 1.04 BQ21040 assembly. There is no charger build option, setting, saved
charger identity or automatic part identification. CrossPoint and CrossInk use
the same SDK source and battery policy.

## What the firmware can observe

Both assemblies use the upper three IO9 bands: above 2600 mV is USB selected
with CHG released, 1800–2600 mV is the battery mux, and 800–1350 mV is CHG
asserted. The shared profile also retains the TP4056's 350–700 mV STDBY band.
Its existing stable-sample and blink checks distinguish Complete and NoBattery.
Sampling, debounce and the 30-sample unknown-state limit are unchanged.

The BQ21040 does not provide an independent STDBY signal. CHG released can
also describe a top-up or a removed cell whose P+ remains charged. CHG asserted
can persist during a temperature pause. IO9 and P+ cannot reliably identify the
charger, prove current flow, or identify an open socket at float. See the
[TI BQ21040 datasheet, sections 8.3.4 and 8.3.6](https://www.ti.com/lit/ds/symlink/bq21040.pdf#page=13).

## Percentage and power policy

- A trusted percentage is held during ambiguous USB idle, including across
  normal sleep. It is not replaced by the USB-lifted voltage.
- A cold USB-idle boot has no trusted percentage. After three quiet, consistent
  samples it seeds a voltage estimate capped at 99%, then holds it. The estimate
  appears on the next ordinary redraw, without a battery-only refresh. A node below
  2.5 V cannot seed the estimator; confirmed USB idle with P+ below 1 V displays
  No battery instead. An open node at float remains indistinguishable from a cell.
- Only the legacy decoder's confirmed Complete state sets 100%. BQ21040 USB idle
  alone stays at or below 99%; firmware does not fabricate a completion signal.
  Unplugging starts the existing relaxation hold, then quiet battery readings
  update the estimate under the existing deadband and rebound limits.
- Legacy NoBattery blinking still supplies the no-cell notice. No new battery
  calibration, persistent format, task, timer or heap allocation is introduced.
- The shared CHG band does not exempt a low P+ reading from cutoff. A weak USB
  source can still be using the cell. Confirmed USB idle and legacy Complete or
  NoBattery retain their external-power exemptions. Legacy Complete also retains
  its five-minute low-P+ trend disproof, so a clamped status pin cannot disable
  cutoff indefinitely. This is more conservative than the old charging exemption.
- Firmware writing requires freshly corroborated USB-idle power or P+ from
  3600 through 4250 mV, with no radio allowance. The SDK owns the fresh IO9 check;
  it does not advance the normal debouncer. OTA and SD paths recheck at erase
  boundaries and before selecting the new boot image. CrossInk retains its
  staged-image validation and flash readback. Other boards keep their policy.

## Device checks

Use both reader firmwares on one older TP4056 board and one Rev 1.04 board.
Cold boot with USB and a fitted charged cell: after boot settling and three quiet
samples, trigger an ordinary menu or page redraw to see the estimate. TP4056 completion should reach 100%;
BQ21040 CHG-released idle should not create confirmed 100%. Warm USB insertion
must retain the trusted value. Unplug, repeat normal sleep/wake, and confirm
there is no abrupt percentage jump. Exercise the same checks with the frontlight
and radio, allowing the existing quiet-sampling policy to hold the estimate.

Check the legacy empty-socket blink and a de-energized, verified cold-empty USB
setup. Do not infer absence by removing a cell on a powered board. T2 accepts
the legacy and BQ status alternatives; the manufacturing setup and power-budget
figures elsewhere in the manual remain specific to the stated board revision.
Verify power-gate aborts on a suitable bench fixture; host mocks cannot establish
real voltage margins, ADC calibration, current, temperature or sleep draw.
