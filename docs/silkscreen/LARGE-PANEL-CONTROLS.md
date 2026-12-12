# Large-panel controls and menu handedness

The experimental 5.76-inch and 7.5-inch CrossPoint builds use all Silkscreen
buttons, including both Up/Down pairs and the IO18 power button. The four-key
fallback remains disabled in source. The 4.26/3.68-inch controls are unchanged.

Choose **Settings → Controls → Menu handedness**. Right-handed is the default,
including when upgrading an older settings file. It rotates menus 180° from
their previous orientation. Left-handed keeps the previous menu orientation.
The choice is saved on the SD card. Reading Orientation remains a separate
book setting; returning from a menu restores the book's orientation.

| Physical key | Right-handed | Left-handed |
| --- | --- | --- |
| Up, either pair | Left | Right |
| Down, either pair | Right | Left |
| Left | Down | Up |
| Right | Up | Down |
| Back | Back | Back |
| Select/OK | Select | Select |
| Power | Power | Power |

Lists accept either directional pair. The keyboard has normal row/column
navigation again. Front-key remapping remains available; hints follow the
configured roles and selected hand. While remapping, the physical Up/Down
keys retain Reset/Cancel so assigning front keys cannot exit the screen. Side-button page layout now applies to
the mapped Up/Down roles. Handedness owns the directional mapping on these
two builds, so the separate front/side orientation-follow toggles are hidden.
Book rotation does not apply a second reversal to the requested key mapping.
The normal power-button sleep and wake behavior is restored; the old
Back+Select sleep chord and front-Right wake are disabled.

Menus and nested dialogs use the selected menu orientation, including sync
screens and both list and toolbar reader menus. Toolbar chrome temporarily
uses that frame while the underlying book keeps its own frame. Clipping, word
lookup and footnote selectors keep the book's frame, since their highlights
refer to already laid-out page coordinates. The reader menu's Reading
Orientation option changes the book on return, without rotating the menu.

This reuses the input manager, settings list and locked activity transitions.
Only these two builds add a saved preference byte and an orientation value
per activity. No task, framebuffer, network owner or heap allocation is added.
The shared SDK restores the base Silkscreen input profile for both panels;
both readers continue to pin the same SDK line. CrossInk has no experimental
5.76/7.5-inch target. Display drivers and waveforms are unchanged.

## Device check

On each panel, check both physical Up/Down pairs, Left/Right, Back/Select and
Power in both hands. Confirm the keyboard moves by row and column, cover-grid
navigation reaches every item, holds repeat normally, and a child screen does
not act on its opening key's release. Check the displayed hints against keys.
Change handedness, restart and confirm it persists. Open books in portrait,
portrait 180°, landscape CW and landscape CCW; open/close settings and reader
menus and confirm the book returns to the same orientation. Check clipping,
dictionary lookup and footnote highlights. Test power-button sleep and wake,
including a held wake key and the usual sleep-current measurement.
These physical results remain owner checks; host tests do not establish them.
