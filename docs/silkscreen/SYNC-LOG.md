# Silkscreen sync log

One entry per sync, written by `scripts/silkscreen/sync.sh --accept`: what moved, what the census listed, what the builds took.
The procedure is [UPSTREAM-SYNC.md](UPSTREAM-SYNC.md); older, hand-written records are in [PORTING.md](PORTING.md#upstream-merges).

## 2026-10-20  SDK +9 (e67e889), CrossPoint +10 (upstream/develop 51089beb)

- Merged: SDK +9 (e67e889), CrossPoint +10 (upstream/develop 51089beb). Total 2m25s; census items: 4.
- Reviewed: Preserved Silkscreen touch-driver selection and long-press key paths; BLE discovery remains in its existing connection flow and clipping deletion stays key-accessible. All three CrossPoint images passed and were frozen (12m08s, 16m52s, 18m38s); this 2m25s record-only validation recovers a runner interruption after freezing, with two documented Windows host-test skips.

## 2026-10-22  SDK +5 (28edea3), CrossPoint +10 (upstream/develop 83df537d)

- Merged: SDK +5 (28edea3), CrossPoint +10 (upstream/develop 83df537d). Total 3m05s; census items: 0.
- Reviewed: Validation-only pass after separate final combined-tree reader builds/checks (batlog 924s, reader 1536s, 368 1120s), all green with zero compiler warnings and frozen images. Reconciled the incoming sparse-font/advance-table incompatibility (42 production-host checks plus negative control), took SDK main 28edea3 explicitly, and preserved the uncommitted cleanup patches; CrossInk follows its separate manual sync.

## 2026-10-23  SDK +11 (059275e), CrossPoint +13 (upstream/develop facaa87e)

- Merged: SDK +11 (059275e), CrossPoint +13 (upstream/develop facaa87e). Total 1m30s; census items: 11.
- Reviewed: Read the 11 census additions and 3 removals: panel-probe GPIO changes are Picco/Sticky gated; EEGO frontlight detection is board gated; the ActivityManager presence check preserves Silkscreen key/gesture access without probing the light at boot. Plugin-only sync and sleep session delivery retain cutoff/awake bounds and radio teardown. Resolved SDK BoardConfig field ordering/testing docs and CrossPoint dictionary-history assertions while retaining cancelled-selection coverage. Owner requested latest FreeInk main (059275e), including the three commits beyond CrossPoint pin 37d272d. CrossInk development 3d815cf was already included; its gitlink now matches the shared SDK 7326126. Prior local cleanups, owner documentation and supported default-Off Standard HALF Refresh patches were restored before all six builds; these pre-existing edits remain uncommitted. SDK profile/display/battery/UI and targeted settings tests pass; routine app host tests pass with two known Windows skips (trusted_time and patch_animatedgif). The new, unused ProgressiveJpeg fixture suite needs absent cjpeg/djpeg tools and was not run. CrossInk retains seven known narrowing warnings per build, identical to the previous build; no new compiler warnings. Combined working-tree builds: cp silkscreen-batlog exit=0 flash=5396870 ram=112724 (562 s including guards/image checks); cp silkscreen exit=0 flash=5432070 ram=112204 (581 s including guards/image checks); cp silkscreen-368 exit=0 flash=5416058 ram=112044 (638 s including guards/image checks); ci silkscreen-batlog exit=0 flash=5381713 ram=122360 warnings=7 narrowing=7 (743 s including guards/image checks); ci silkscreen exit=0 flash=5372997 ram=121824 warnings=7 narrowing=7 (806 s including guards/image checks); ci silkscreen-368 exit=0 flash=5247205 ram=118072 warnings=7 narrowing=7 (792 s including guards/image checks). Warm caches retained; no other-board builds, push, website publication or flashing.

## 2026-10-25  SDK +8 (8a6573b), CrossPoint +11 (upstream/develop 116195b4)

- Merged: SDK +8 (8a6573b), CrossPoint +11 (upstream/develop 116195b4). Total 1m34s; census items: 6.
- Reviewed: The scripted total above is the clean-tree checks/census run without builds or freezing; the final combined-tree checks and builds followed. Read the six census additions and one removal: the upstream control-center icon row retains key entry and brightness/warmth controls; plugin uninstall supports touch hold and physical Confirm hold with confirmation. No new wake, radio or automatic-light activation paths. Resolved the SDK testing-doc and IMU Wire stub conflicts by retaining both local shared-bus support and upstream BMI270 coverage; added the new reserveFullRecord no-op to the existing HTTP test fake. Resolved the CrossPoint panel comment around the upstream icon row. Took latest FreeInk main 8a6573b as requested; shared SDK is 4020a66. CrossInk development 3d815cf was already included and its SDK gitlink now matches. All prior local cleanups, 250 ms deferred light restore, 1-100 interpolated brightness mapping with downward migration, supported Standard HALF Refresh toggle in both apps and watchdog-checker corrections were restored before the final checks and all six builds; that work remains uncommitted. Final app host checks and clipping sync pass with two established Windows skips (trusted_time and patch_animatedgif). SDK profiles (41 cases), IMU, battery, haptic, input variants and panel sleep checks pass. SecureNet HTTP harness passes; HTTPS full-record buffer behavior still needs device validation. Final status lenses pass except expected dirty-tree notices. No new compiler warnings; any emitted CrossInk warnings match the established narrowing-warning baseline. Combined-tree builds: cp silkscreen-batlog exit=0 flash=5402418 ram=112764 (628 s including guards/image checks); cp silkscreen exit=0 flash=5437654 ram=112244 (643 s including guards/image checks); cp silkscreen-368 exit=0 flash=5421626 ram=112084 (674 s including guards/image checks); ci silkscreen-batlog exit=0 flash=5382645 ram=122408 warnings=7 narrowing=7 (1127 s including guards/image checks); ci silkscreen exit=0 flash=5374065 ram=121872 warnings=7 narrowing=7 (924 s including guards/image checks); ci silkscreen-368 exit=0 flash=5250549 ram=118120 warnings=7 narrowing=7 (974 s including guards/image checks). Six complete flash bundles verified against fresh factory images and partition bounds. Warm caches retained; no other-board builds, push, website publication or flashing.

## 2026-10-26  SDK +5 (83f8e01), CrossPoint +3 (upstream/develop 0727f9f0)

- Merged: SDK +5 (83f8e01), CrossPoint +3 (upstream/develop 0727f9f0). Total 0m39s; census items: 6.
- Reviewed: The scripted total above is the clean-tree checks/census run without builds or freezing; the final combined-tree checks and builds followed. Read the six census additions and seven removals: panel entry now follows touch availability, absent-light guards avoid light persistence/input on boards without a light, and the shorter quick-control row is layout only. Existing key routes in settings remain available, including Bluetooth. No panel entry enables the light. Resolved the plugin fetch conflict by hoisting the existing watchdog/browser/low-battery callback and passing it to both http.connect() and fetchResumable(); this preserves battery aborts while taking upstream connect-before-header-copy behavior. Kept upstream OPDS render locks and member-owned page props without adding a nested releaseEntries lock. Took latest FreeInk main 83f8e01 as requested; shared SDK is 2d7f674. CrossInk development 3d815cf was already included; both gitlinks match the shared line. SDK option-dialog window fields default to the previous behavior for current app callers, and display changes are confined to the A4 driver with no public API break. All prior local cleanups, 250 ms deferred light restore, 1-100 interpolated brightness mapping with downward migration, Standard HALF Refresh toggle in both apps and watchdog-checker corrections were restored before final checks and all six builds; that work remains uncommitted. Targeted app checks for frontlight callers, Standard HALF Refresh and keyed settings pass (zero skips). FreeInkUI host tests pass (295951 checks); the real A4 driver host harness passes four-gray/Gray3 encoding and per-refresh power-off checks. No hardware waveform or Bluetooth/OPDS/TLS device test is claimed. Clean-tree sleep/wake, watchdog, status lenses and battery-log analyzer checks pass. No new compiler warnings; any emitted CrossInk warnings match the established narrowing-warning baseline. Combined-tree builds: cp silkscreen-batlog exit=0 flash=5403786 ram=112772 (523 s including guards/image checks); cp silkscreen exit=0 flash=5439322 ram=112252 (550 s including guards/image checks); cp silkscreen-368 exit=0 flash=5423082 ram=112092 (428 s including guards/image checks); ci silkscreen-batlog exit=0 flash=5382661 ram=122408 warnings=7 narrowing=7 (446 s including guards/image checks); ci silkscreen exit=0 flash=5374065 ram=121872 warnings=7 narrowing=7 (464 s including guards/image checks); ci silkscreen-368 exit=0 flash=5250565 ram=118120 warnings=7 narrowing=7 (517 s including guards/image checks). Six complete flash bundles verified against fresh factory images and partition bounds. Warm caches retained; no other-board firmware builds, push, website publication or flashing.

## 2026-10-27  SDK +5 (252e9bb), CrossPoint +11 (upstream/develop a790b144)

- Merged: SDK +5 (252e9bb), CrossPoint +11 (upstream/develop a790b144). Total 40m07s; census items: 1.
- Reviewed: Integrated the landed FreeInk main pin required by CrossInk. Preserved deferred touch and ladder detection alongside LilyGO input, upstream spacing migration and Silkscreen strings; added the cutoff poll to plugin ETag hashing. Builds are run after restoring the uncommitted local feature changes.

## 2026-10-28  CrossPoint +5 (upstream/develop 60d3c8bb)

- Merged: CrossPoint +5 (upstream/develop 60d3c8bb). Validation checks 1m56s; census items: 3.
- PIO build total: 1915.81s.
- silkscreen-batlog: PIO 688.30s, exit=0 flash=5385230 ram=114316
- silkscreen: PIO 646.93s, exit=0 flash=5419802 ram=112756
- silkscreen-368: PIO 580.58s, exit=0 flash=5403502 ram=112596
- Reviewed: Retained the shared SDK (both required pins already contained), wake/light safeguards and keys beside touch; BMP long-press retains Confirm. Affected native tests (18) and local feature tests (5) passed; battery work remains uncommitted and unchanged CrossInk binaries were verified by source fingerprints.

## 2026-10-30  SDK +38 (f1e1d2b), CrossPoint +9 (upstream/develop ad53eb64)

- Merged: SDK +38 (f1e1d2b), CrossPoint +9 (upstream/develop ad53eb64). Validation checks 2m03s; census items: 17.
- CrossInk +6 (upstream/development 88f311be); shared SDK contains both app pins.
- crosspoint-reader/silkscreen-batlog: PIO 451.57s, exit=0 flash=5388098 ram=114308
- crosspoint-reader/silkscreen: PIO 473.77s, exit=0 flash=5422618 ram=112756
- crosspoint-reader/silkscreen-368: PIO 499.54s, exit=0 flash=5406218 ram=112588
- crossink/silkscreen-batlog: PIO 892.07s, exit=0 flash=5659081 ram=130224
- crossink/silkscreen: PIO 876.05s, exit=0 flash=5649417 ram=128672
- crossink/silkscreen-368: PIO 1019.51s, exit=0 flash=5522889 ram=124912
- PIO build total: 4212.51s; all six matching flash folders frozen.
- Reviewed: Census read: captive redirect does not renew the awake lease; upstream generic sleep/light and Metalio touch changes preserve Silkscreen gates. Kept TXT key access, battery estimator, capped light/restore safeguards and SSD1677 refresh toggle. Both apps share the SDK containing their required pins; USB waits now poll the Silkscreen cutoff. Affected host checks passed (one optional supplied-font fixture skipped), and all six builds passed; battery work remains uncommitted.

## 2026-10-30  CrossPoint +3 (upstream/develop e93f8d1f)

- Merged: CrossPoint +3 (upstream/develop e93f8d1f). Validation checks 2m07s; census items: 3.
- CrossInk already current at upstream/development 88f311be; shared SDK contains both app pins.
- crosspoint-reader/silkscreen-batlog: PIO 221.38s, exit=0 flash=5390914 ram=114308
- crosspoint-reader/silkscreen: PIO 216.42s, exit=0 flash=5425526 ram=112756
- crosspoint-reader/silkscreen-368: PIO 235.03s, exit=0 flash=5408998 ram=112588
- crossink/silkscreen-batlog: PIO 317.43s, exit=0 flash=5659065 ram=130224
- crossink/silkscreen: PIO 253.49s, exit=0 flash=5649385 ram=128672
- crossink/silkscreen-368: PIO 275.27s, exit=0 flash=5522885 ram=124912
- PIO build total: 1519.02s; all six matching flash folders frozen.
- Reviewed: Census read: plugin fetch and catalog changes preserve cutoff polling and radio release. CrossPoint +3 through e93f8d1f; CrossInk already current. Both apps retain shared SDK 4ae83f5, battery estimator, local cleanups, light limits/restore and SSD1677 refresh toggle. Battery-only Silkscreen redraw fix and all earlier battery WIP remain uncommitted. Redraw regression and catalog paging host tests passed; six firmware builds and image checks passed. Incoming plugin method/body requests inherit the SDK transport retry behavior; the code-level non-idempotent retry caveat is recorded in the run audit.

## 2026-11-01  SDK +2 (2d383f8), CrossPoint +10 (upstream/develop 91e9efc3)

- Merged: SDK +2 (2d383f8), CrossPoint +10 (upstream/develop 91e9efc3). Validation checks 1m19s; census items: 3.
- CrossInk +5 through upstream/development 72e5c574; shared SDK contains both app pins.
- crosspoint-reader/silkscreen-batlog: PIO 176.90s, exit=0 flash=5372922 ram=114332
- crosspoint-reader/silkscreen: PIO 344.91s, exit=0 flash=5407642 ram=112796
- crosspoint-reader/silkscreen-368: PIO 343.91s, exit=0 flash=5391042 ram=112628
- crossink/silkscreen-batlog: PIO 742.10s, exit=0 flash=5663405 ram=130224
- crossink/silkscreen: PIO 748.27s, exit=0 flash=5653713 ram=128672
- crossink/silkscreen-368: PIO 735.62s, exit=0 flash=5527461 ram=124912
- PIO build total: 3091.71s; all six matching flash folders frozen.
- Reviewed: Census read: kept cutoff callbacks on mapped/retried catalog requests and guarded the new CrossInk streak download. CrossPoint +10, CrossInk +5; SDK takes app-required font pin 2d383f8, both apps share f5b453d. Original battery estimator/passive redraw, light safeguards and refresh toggle preserved. RV-8263 driver fix and all earlier WIP remain uncommitted; RTC sanitizers, 193 targeted native tests, font suites and six firmware builds passed. Physical RTC ticking/sleep retention still needs the owner test.

## 2026-11-01  SDK +7 (5e94fe7), CrossPoint +6 (upstream/develop e8299b5f)

- Merged: SDK +7 (5e94fe7), CrossPoint +6 (upstream/develop e8299b5f). CrossInk development already current (72e5c574); shared SDK pointer updated in both apps.
- Standard checks passed; census: 4 added, 3 removed. Supported app host tests: 0 failed, 2 known Windows skips.
- crosspoint-reader/silkscreen-batlog: PIO 515.87s, exit=0 flash=5406710 ram=114340
- crosspoint-reader/silkscreen: PIO 471.84s, exit=0 flash=5441266 ram=112804
- crosspoint-reader/silkscreen-368: PIO 559.24s, exit=0 flash=5425090 ram=112636
- crossink/silkscreen-batlog: PIO 691.89s, exit=0 flash=5663449 ram=130224
- crossink/silkscreen: PIO 450.12s, exit=0 flash=5653757 ram=128672
- crossink/silkscreen-368: PIO 447.02s, exit=0 flash=5527477 ram=124912
- PIO build total: 3135.98s; all six matching flash folders frozen.
- Targeted refresh/light/battery/dictionary/translation regressions and display/battery/RTC/font host suites passed. Untouched upstream reproduces stale Picco assertions; test expectations corrected in both SDK working copies. Standalone PaperS3 host compile supplies initializer_list for the Arduino stub.
- Reviewed: Census read: retain relay cutoff with upstream heap reserve; route registration does no transfer; light filtering does not enable the rail; dictionary Back remains key-accessible. Shared SDK 7162174 contains both app-required pins. All six builds passed; RTC, battery, frontlight and refresh work remains uncommitted. No publication or flashing.

## 2026-11-08  SDK +38 (fb7e926), CrossPoint +24 (upstream/develop 818a1540)

- Merged: SDK +38 (fb7e926), CrossPoint +24 (upstream/develop 818a1540). CrossInk +32 (crossink/development 4a397886). Both apps share SDK fe3c495.
- Standard sync checks passed; CrossPoint census: 10 added, 3 removed; CrossInk census: 84 added, 33 removed, 1 moved. Both censuses read.
- SDK display/battery/frontlight/input/SD/network/BLE/RTC suites, board profile assertions, targeted app regressions, and selected native font/library/text/stats/drawer/HTTP/streamed-download tests passed. Two known Windows skips; two OpenSSL-dependent clipping suites could not configure on this host. Host-only fixture adapters recorded in task cache.
- crosspoint-reader/silkscreen-batlog: PIO 1001.97s, exit=0 flash=5415442 ram=114108 warnings=0
- crosspoint-reader/silkscreen: PIO 1071.05s, exit=0 flash=5450130 ram=112572 warnings=0
- crosspoint-reader/silkscreen-368: PIO 936.74s, exit=0 flash=5434078 ram=112404 warnings=0
- crossink/silkscreen-batlog: PIO 988.46s, exit=0 flash=5697781 ram=130144 warnings=7
- crossink/silkscreen: PIO 1195.24s, exit=0 flash=5688057 ram=128576 warnings=7
- crossink/silkscreen-368: PIO 1156.05s, exit=0 flash=5561473 ram=124816 warnings=7
- Initial CrossInk battery-log build stopped at 296.12s: an extra begin(seamless) argument introduced during conflict resolution did not match the SDK. Restored begin(); seamless wake policy remains in the HAL. Warm retry used the existing cache.
- Successful PIO build total: 6349.51s; initial failed attempt: 296.12s. All six flash folders frozen and hash-checked. Existing battery, frontlight, refresh and RTC fixes remain uncommitted. No push or flash.
- Reviewed: Censuses read. Preserve real Silkscreen profiles beside upstream legacy-profile naming; retain cutoff/awake limits, key controls, refresh toggle, delayed/capped frontlight, battery estimator/redraw and RTC fixes. Picco power/estimator paths stay device-gated; Silkscreen avoids early frontlight initialization and duplicate panel probing. Shared SDK contains both required app pins; later unpinned main changes excluded. All six builds passed. Existing fixes remain uncommitted; no publication or flashing.

## 2026-11-12  SDK +14 (e88ebd5), CrossPoint +24 (upstream/develop 20c08611)

- Merged: SDK +14 (e88ebd5), CrossPoint +24 (upstream/develop 20c08611). Total 3m39s; census items: 97.
- Reviewed: Read both censuses. CrossInk +34 through 959e3d15. Both apps share SDK ccd7e91, including the FreeInk main keypad API needed by CrossInk. CrossInk uses its display compatibility paths with the shared SDK. Preserved frontlight controls and safeguards, cutoff and battery redraw policy, the SSD1677 refresh toggle, and the RTC fix.
- App and SDK host checks passed, with two documented CrossPoint skips on Windows. Sleep/wake, watchdog, panel identity and OTA slot checks passed for their applicable targets.
- crosspoint-reader/silkscreen-batlog: PIO 289.05s, exit=0 flash=5421758 ram=114108 warnings=0
- crosspoint-reader/silkscreen: PIO 287.84s, exit=0 flash=5456118 ram=112572 warnings=0
- crosspoint-reader/silkscreen-368: PIO 288.55s, exit=0 flash=5440574 ram=112404 warnings=0
- crosspoint-reader/silkscreen-750-experimental: PIO 287.01s, exit=0 flash=5412823 ram=112164 warnings=0
- crossink/silkscreen-batlog: PIO 295.42s, exit=0 flash=5764381 ram=130152 warnings=4
- crossink/silkscreen: PIO 785.74s, exit=0 flash=5754485 ram=128576 warnings=7
- crossink/silkscreen-368: PIO 784.32s, exit=0 flash=5625909 ram=124816 warnings=7
- Successful PIO builds took 3017.93s in total. Froze and verified all seven flash folders and their manifests. Device testing remains pending.

## 2026-11-16  SDK +77 (77ae8c7), CrossPoint +13 (upstream/develop 8df647a7)

- Merged: SDK +77 (77ae8c7), CrossPoint +13 (upstream/develop 8df647a7). Total 2m52s; census items: 18.
- Reviewed: Read the census. The OPDS transport delegates to a download that polls the low-battery cutoff. Checked the new panel-probe pin release, USB/key access, and upstream power-button classification against the Silkscreen power, battery redraw, and frontlight policies. CrossInk was current at 959e3d15 and now shares SDK 147b23e with CrossPoint.
- CrossPoint host suite: zero failures and two Windows skips. SDK display, storage and board profile tests passed, including the uncommitted 5.76-inch adaptation. Applicable image guards passed.
- The first CrossPoint build caught a missing wake-button release declaration in the merge. Restored it to preserve wake gesture handling and reused the build cache. CrossInk completed all three builds and image checks before its outer launcher hit a trailing parse error.
- The 7.5-inch compilation filled the system drive. Freed space by removing generated object and archive files from the six completed builds, then retried the 7.5-inch build.
- crosspoint-reader/silkscreen: PlatformIO 1191.45s, app 5475712 bytes, RAM 112724 bytes, 0 warnings.
- crosspoint-reader/silkscreen-batlog: PlatformIO 321.05s, app 5441456 bytes, RAM 114268 bytes, 0 warnings.
- crosspoint-reader/silkscreen-368: PlatformIO 930.75s, app 5453520 bytes, RAM 112404 bytes, 0 warnings.
- crossink/silkscreen: PlatformIO 1039.23s, app 5757632 bytes, RAM 128792 bytes, 7 warnings.
- crossink/silkscreen-batlog: PlatformIO 1253.80s, app 5767296 bytes, RAM 130368 bytes, 7 warnings.
- crossink/silkscreen-368: PlatformIO 1179.63s, app 5620672 bytes, RAM 124880 bytes, 7 warnings.
- crosspoint-reader/silkscreen-750-experimental: PlatformIO 1113.42s, app 5424496 bytes, RAM 112164 bytes, 0 warnings.
- crosspoint-reader/silkscreen-576-experimental: PlatformIO 836.18s, app 5425152 bytes, RAM 113180 bytes, 0 warnings.
- Verified all eight four-part flash bundles, their manifests, panel tags, OTA slots and checksums. The 5.76-inch app and SDK changes remain uncommitted. Device testing is pending.

## 2026-11-23  SDK +15 (995d9bd), CrossPoint +27 (upstream/develop f63fa849)

- Merged: SDK +15 (995d9bd), CrossPoint +27 (upstream/develop f63fa849). Total 2m33s; census items: 18.
- Reviewed: Read the census. CrossInk took 92 commits through 1bf5878d. Both apps use shared SDK 2c6760b, which contains CrossPoint's 995d9bd and CrossInk's 9d5bba3 pins. Kept the battery estimator and passive redraw policy, frontlight controls and safeguards, SSD1677 refresh toggle, RTC fix, SD parking and watchdog hooks.
- Moved clipping cutoff checks into the new sync transport and progress engine. Sleep-time Wi-Fi joins poll the existing background limits. Unattended safety sleeps skip book sync. Sleep-time sync uses the trusted Silkscreen percentage. The catalog still delegates to the checked downloader. Header layout follows upstream while retaining unknown-battery labels.
- Restored the storage readiness and bounded-buffer HAL APIs used by local battery logging and bench tests. The first two CrossPoint battery-log compile attempts exposed removed readiness callers; both were resolved.
- SDK profile, display, storage, experimental-panel and affected app host checks passed. The CrossPoint host runner retains its two documented Windows skips. CrossInk's boot, USB sleep and plugin tests passed after fixture updates. The 3.68-inch guard follows upstream's removal of refreshDisplay.
- crosspoint-reader/silkscreen: PlatformIO 710.02s, app 5562208 bytes, RAM 113292 bytes, 0 warnings.
- crosspoint-reader/silkscreen-batlog: PlatformIO 585.62s, app 5526864 bytes, RAM 114852 bytes, 0 warnings.
- crosspoint-reader/silkscreen-368: PlatformIO 711.51s, app 5539520 bytes, RAM 112972 bytes, 0 warnings.
- crossink/silkscreen: PlatformIO 1032.61s, app 5867232 bytes, RAM 129400 bytes, 7 warnings.
- crossink/silkscreen-batlog: PlatformIO 1159.10s, app 5877024 bytes, RAM 130976 bytes, 7 warnings.
- crossink/silkscreen-368: PlatformIO 1155.44s, app 5727552 bytes, RAM 125488 bytes, 7 warnings.
- crosspoint-reader/silkscreen-750-experimental: PlatformIO 709.47s, app 5510592 bytes, RAM 112732 bytes, 0 warnings.
- crosspoint-reader/silkscreen-576-experimental: PlatformIO 706.45s, app 5511344 bytes, RAM 113748 bytes, 0 warnings.
- Verified eight flash bundles, four parts per bundle, board identities, OTA slot sizes, manifests and SHA256 values. The adapted 5.76-inch app and SDK work remains uncommitted. Device testing is pending.

## 2026-11-29  SDK +30 (57cd928e), CrossPoint +23 (upstream/develop 22ac5b74)

- Merged: SDK +30 (57cd928e), CrossPoint +23 (upstream/develop 22ac5b74). Total 0m20s; census items: 5.
- Reviewed: Record-only clean-tree validation follows the actual final combined-working-tree tests and builds below. The validation delta starts at the already merged heads to avoid rerunning unchanged checks; the accepted state uses the saved pre-sync heads to report the actual SDK +30 and CrossPoint +23 commits. CrossInk separately merged85 commits through b49c55fa. Both applications pin shared SDK e5fe90ae, containing the incoming de19f154 and57cd928e SDK pins.
- Reviewed CP census5 additions/2 removals: local EPUB ZIP reads, checked SDMMC read errors and board-gated active-low USB detection. Reviewed CI census36 additions/17 removals: bounded sleep sync with cutoff/join checks and owned radio teardown, checked storage shutdown/USB ownership, output-suspended frontlight and footnote key access. Preserved the battery estimator/passive redraw policy, brightness cap/restore/probe safeguards, SSD1677 HALF toggle, RTC repair, ADC presence/parking, deferred touch and watchdog/battery-log hooks.
- Manual integration retained OnePage and local profiles, SD parking with upstream interrupted-save contracts, transport cancellation plus cutoff polling, and shared charging-preparation sleep ownership. Follow-up source fixes remain uncommitted: remove duplicate early Library token consumption, account for new window refresh load, restore KOReader cutoff preflight and gate local USB policy by capability. A bench-only goToPlugins stub now matches the incoming no-argument declaration. The two bench source filters exclude the new reader sync directory, preserving their no-reader-initializer contract. The new checked percentage API delegates to the trusted cached view on Silkscreen without extra ADC sampling; unknown remains distinct from0, and other boards/cutoff logic are unchanged. CrossInk4.26 now selects HALF on first Home wake paint without restored baseline, retaining valid Quick Resume FAST and3.68 behavior. Physical sleep-image overlay confirmation is pending.
- Four independent read-only reviews completed with targeted follow-up. Relevant SDK/app tests pass, including 75 board profiles,76 CI GTests,96 frontlight boot cases, USB policy0/1, storage/USB overlay/plugin tests, window/token/wake regressions with old-source negative controls and86 watchdog checks with negative controls. CP native host runner OnePage string-address comparison was corrected and passed a targeted rerun; clipping/sync suites passed under WSL. Two established native skips remain: POSIX trusted_time header and patch_animatedgif CRLF comparison. Final source/ELF guards and3.68 no-touch audits/control pass.
- The CrossInk ELF verifier now demangles Xtensa GCC dollar-suffixed constprop/isra/part clones through c++filt. The existing hook requirements and call-site checks are unchanged. All three final CI images pass; all96 deliberately wrong hook pairings fail. This verification-script-only correction followed the builds and does not alter the packaged firmware. Five existing CI narrowing warnings per build remain visible in the logs.
- crosspoint-reader/silkscreen: PlatformIO 971.31s, app 5658448 bytes, RAM 114084 bytes, 0 compiler warnings.
- crosspoint-reader/silkscreen-batlog: PlatformIO 1154.97s, app 5623520 bytes, RAM 115644 bytes, 0 compiler warnings.
- crosspoint-reader/silkscreen-368: PlatformIO 1390.76s, app 5635872 bytes, RAM 113716 bytes, 0 compiler warnings.
- crosspoint-reader/silkscreen-test: PlatformIO 169.50s, app 2876320 bytes, RAM 101820 bytes, 0 compiler warnings.
- crosspoint-reader/silkscreen-368-test: PlatformIO 166.77s, app 2840832 bytes, RAM 101420 bytes, 0 compiler warnings.
- crosspoint-reader/silkscreen-750-experimental: PlatformIO 1280.15s, app 5608496 bytes, RAM 113500 bytes, 0 compiler warnings.
- crosspoint-reader/silkscreen-576-experimental: PlatformIO 1091.21s, app 5608992 bytes, RAM 114516 bytes, 0 compiler warnings.
- crossink/silkscreen: PlatformIO 1258.50s, app 5836384 bytes, RAM 130400 bytes, 5 compiler warnings.
- crossink/silkscreen-batlog: PlatformIO 1251.53s, app 5845984 bytes, RAM 131968 bytes, 5 compiler warnings.
- crossink/silkscreen-368: PlatformIO 942.44s, app 5696592 bytes, RAM 126448 bytes, 5 compiler warnings.
- Verified ten complete flash bundles, matching four-part manifests/offsets, OTA slot bounds, board identities, SHA256 values and archives. The manufacturer4.5-inch Nov27 bundle is retained byte-for-byte (15 held hashes), excluded from rebuild/freeze/deployment changes. All earlier local WIP and new fixes remain uncommitted. No push, PR, website publication or device flashing. Device testing pending. Deferred advisory: parked SD mount failures retain generic recovery text; pre-existing failed-sleep watchdog/frontlight recovery issue recorded separately in the task review record.

## 2026-12-08  SDK +16 (07e4430e), CrossPoint +32 (upstream/develop 59ac4d9f)

- Merged: SDK +16 (07e4430e), CrossPoint +32 (upstream/develop 59ac4d9f). Total 0m18s; census items: 35.
- Final builds were run separately before the approved source commits, on the exact reviewed source trees.
- cp:silkscreen-batlog: silkscreen-batlog exit=0 flash=5358362 ram=116052, warnings=0.
- cp:silkscreen: silkscreen exit=0 flash=5393154 ram=114516, warnings=0.
- cp:silkscreen-368: silkscreen-368 exit=0 flash=5372098 ram=114204, warnings=0.
- cp:silkscreen-test: silkscreen-test exit=0 flash=2767554 ram=101804, warnings=0.
- cp:silkscreen-368-test: silkscreen-368-test exit=0 flash=2733598 ram=101460, warnings=0.
- cp:silkscreen-750-experimental: silkscreen-750-experimental exit=0 flash=5344383 ram=113988, warnings=0.
- cp:silkscreen-576-experimental: silkscreen-576-experimental exit=0 flash=5344843 ram=115004, warnings=0.
- ci:silkscreen-batlog: silkscreen-batlog exit=0 flash=5879917 ram=132032 warnings=5 narrowing=5, warnings=5.
- ci:silkscreen: silkscreen exit=0 flash=5869881 ram=130456 warnings=5 narrowing=5, warnings=5.
- ci:silkscreen-368: silkscreen-368 exit=0 flash=5730537 ram=126552 warnings=5 narrowing=5, warnings=5.
All ten linked-image audits, both no-touch negative controls and the isolated recovery watchdog checks passed.
- Reviewed: Read the incoming and final census and conflict PR intent. Preserved local power, battery, key and SDK contracts; promoted the owner-tested manufacturer UC8279 alignment/B/W plus X3 AA path for normal 4.26-inch builds. Repaired the isolated CrossInk recovery power/watchdog path and consumed its first wake release. Four initial independent reviews and one targeted follow-up are recorded; affected host checks and all ten final builds/image audits passed. Both historical 4.5-inch experiments remain unchanged. Final synced images still need hardware checks.

## 2026-12-12  SDK +29 (ebbd3f59), CrossPoint +23 (upstream/develop 5937ec3a)

- Merged: SDK +29 (ebbd3f59), CrossPoint +23 (upstream/develop 5937ec3a). Total 0m33s; census items: 18.
- Final builds ran separately before the integration commits, on the exact reviewed source trees; final SDK pins and the preserved upstream host-script executable bit are publication-only differences.
- cp:silkscreen-batlog: PlatformIO 246.13s; flash=5379622, RAM=116052, warnings=0; image checks passed.
- cp:silkscreen: PlatformIO 245.16s; flash=5414226, RAM=114516, warnings=0; image checks passed.
- cp:silkscreen-368: PlatformIO 244.99s; flash=5392166, RAM=114204, warnings=0; image checks passed.
- cp:silkscreen-test: PlatformIO 144.83s; flash=2773558, RAM=101780, warnings=0; image checks passed.
- cp:silkscreen-368-test: PlatformIO 713.78s; flash=2738730, RAM=101436, warnings=0; image checks passed.
- cp:silkscreen-750-experimental: PlatformIO 832.43s; flash=5365059, RAM=113972, warnings=0; image checks passed.
- cp:silkscreen-576-experimental: PlatformIO 659.77s; flash=5365523, RAM=114988, warnings=0; image checks passed.
- ci:silkscreen-batlog: PlatformIO 1041.57s; flash=5896957, RAM=132376, warnings=5; image checks passed.
- ci:silkscreen: PlatformIO 979.66s; flash=5887217, RAM=130792, warnings=5; image checks passed.
- ci:silkscreen-368: PlatformIO 1111.12s; flash=5746049, RAM=126896, warnings=5; image checks passed.
All ten linked-image audits, both live no-touch negative controls and isolated recovery watchdog checks passed. Selected host suites: CP388, CI629 native tests; SDK16 suites; profile78 cases; six serial-hook positives and six expected negative controls; app power/input/display checks. Hardware checks remain with the owner.
- Reviewed: Read incoming/final census and conflict PR intent. Preserved accepted charger compatibility, battery, frontlight, SSD1677 toggle, manufacturer UC8279 and shared SDK contracts; kept Silkscreen368 at10MHz and X3 rebase separate. Fixed serial WiFi cutoff/upload cleanup/awake-ceiling gaps using existing APIs, excluded its server from bench builds, and kept hybrid physical key access. All four independent reviews and one targeted follow-up are clear. Host checks and ten final builds/images passed; held4.5-inch fallbacks unchanged. FreeInk main has two later unpinned commits, intentionally excluded by sync policy.

## 2026-12-12  no merge (tree as it was)

- Merged: no merge (tree as it was). Total 0m29s; census items: 0.
- Final two experimental controls builds ran before their commits, on the exact reviewed source trees; only final SDK pins differ from these source commits.
- cp:silkscreen-750-experimental: PlatformIO 663.80s; flash=5364727, RAM=113948, warnings=0; image checks passed.
- cp:silkscreen-576-experimental: PlatformIO 684.21s; flash=5365195, RAM=114964, warnings=0; image checks passed.
Both final large-panel linked-image/watchdog/driver audits passed. Affected checks:13440 mapping frames, all5page layouts, custom percent/timeout/WiFi caller checks, menu/book/chrome restoration in both hands/all4frames,16SDK suites,80profiles, existing keyboard/Home/settings/dictionary/layout and sleep/watchdog checks. Thirteen nonlarge target-compiler mapping bodies are byte-identical. Owner device checks remain.
- Reviewed: Completed owner-requested full controls and menu handedness for experimental576/750 only. Retained archived four-key source; restored base IO18 power/IO4 ladder. RH menus180degrees/default, LHprior menu frame; book/page overlays retain their own frame. Inline toolbar chrome restores book orientation; custom captions match actions and all5page layouts. Four initial reviews plus one targeted follow-up clear. Host checks and both final experimental builds/images passed. Other eight upstream-sync bundles remain valid and held450 fallbacks unchanged. Both readers pin the same canonical shared SDK.
