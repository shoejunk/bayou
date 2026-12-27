# Bayou client UI review · 26 December 2026

The offline review covered **1,113 registered states at 20 sizes** in the regular Release client. A separate build repeated all 22,260 views with drawing measurements enabled. The review used the source changes included with this document, based on `641cdd1e30a253aa17aa243b3a0fda4fa5bcf359`.

[Open the local gallery](../output/ui-review/layout-20261226/report.html) · [Coverage](../output/ui-review/layout-20261226/coverage.csv) · [Layout checks](../output/ui-review/layout-20261226/layout-checks.csv)

## What changed and where to look

The gallery accepts a screen number, key or mission title. Its links and the evidence below work in this checkout while the ignored output folder is present. Use the display selector to compare sizes. Open the full-size image for letter spacing, thin lines and focus rings.

| Area | Changes | Examples |
| --- | --- | --- |
| Menus and accounts | Fit glyphs inside plates, keep keyboard focus clear of shared edges, separate messages from forms and draw moving particles behind titles. The profile and queue use existing Sylvara artwork with a sprite fallback. The search animation clears the opponent label. | [Keyboard tabs](../output/ui-review/layout-20261226/report.html#800x600/1106) · [Search ring](../output/ui-review/layout-20261226/report.html#800x600/30/139) · [Heading](../output/ui-review/layout-20261226/report.html#800x600/30/213) |
| Decks, store and administration | Fit long and pasted names, separate labels, handle loading and empty states, keep rules reachable using measured scrolling, and separate purchase and grant controls. | [Card details](../output/ui-review/layout-20261226/report.html#800x600/37) · [Dense card](../output/ui-review/layout-20261226/report.html#800x600/1113) · [Starter decks](../output/ui-review/layout-20261226/report.html#800x600/1091) |
| Card editor | Show complete rows, keep headings with their add buttons and inset focus outlines. Give the field, link, remove button and scrollbar separate space. | [Rarity](../output/ui-review/layout-20261226/report.html#1280x800/117) · [Action dropdown](../output/ui-review/layout-20261226/report.html#1280x800/118) |
| Matches | Share the board projection between drawing and hit testing. Make room for timers, health, floating numbers, stacked markers, hand and choice cards, control hints, popups and rewards. | [Board](../output/ui-review/layout-20261226/report.html#1920x1080/74) · [Choice cards](../output/ui-review/layout-20261226/report.html#1280x720/1064) · [Stacked effects](../output/ui-review/layout-20261226/report.html#800x600/1111) |
| Story | Position the dialogue around occupied areas, use a lower panel when needed and match paging and completion hints to the current action. | [Crowded board](../output/ui-review/layout-20261226/report.html#800x600/643) · [Final page](../output/ui-review/layout-20261226/report.html#1600x1024/796) |
| Conquest | Separate map labels, flags, routes, orders and pagination. Keep controls and countdowns readable through registration, planning and results. | [Map](../output/ui-review/layout-20261226/report.html#1920x1080/128) · [Orders](../output/ui-review/layout-20261226/report.html#800x600/139) |

## Verification

- The Windows display menu supplied 1024×768, 1280×720, 1280×768, 1152×864, 1280×800, 1360×768, 1366×768, 1280×960, 1280×1024, 1600×900, 1440×1080, 1600×1024, 1680×1050, 1600×1200, 1920×1080 and 1920×1200. The other runs covered the 800×600 reference, built-in 2560×1440, ultrawide 2560×1080 and 3840×2160. Available resolutions depend on the display.
- Both full runs validated screen order and input snapshots, decoded all PNGs and exercised the built-in interactions. They included 416 scripted Story action views, 28 missions driven through the board controls, both player views, the card editor and Conquest. The board test checks the center and four points near the corners of every square using the actual pixel conversion.
- The instrumented client measured 862,133 text and panel elements plus 275,316 outlines, ornaments and separators. After accounting for draw order, no visible text intersections, clipping or decoration collisions remained in these checks. Fully scrolled-out editor lines are hidden by the viewport. Modal controls may cover dimmed background labels. The exit button is drawn again above the end-of-match overlay.
- Hand and choice checks covered 4,760 card presentations including 3,480 two-line titles. The smallest gap between title lines was 1.24 logical units at 1280×720. The search ring stayed at least 3.85 units clear of its caption. Editor focus had 4.5 editor units of clearance at the form edge.
- Across 5,600 Story dialogues, the box stayed in place and off protected targets, bases, health counters and pieces in all 33,600 sampled frames. A further pass verified 2,100 prompts and 480 simulated mouse and keyboard inputs in 1,500 frames. The separate content checks covered 24 examples per size.
- Of 22,260 matched pairs, 22,205 were byte-identical. In 53 pairs the only differences were in Conquest countdowns. Two Story views differed by a single color step on seven pixels at 1600×1024 and one pixel at 1680×1050. The full sequence replay of screen 1059 and the earlier screen 741 matched the original measurement hashes. See `verified-final-recovered.csv` for the exact files.
- Debug passed 397 states at each of 800×600 and 1920×1080. Of 794 images, 782 matched Release byte for byte. Seven changed at Conquest clocks. Five varied by one color value on at most four pixels. The offline regression runs passed in `gametest --movement-only` (1,121 checks), `abilityobjecttest` (238), `conquesttest` (17 groups) and `storymodetest` (184 claim checks).
- Review combined automated measurements, image comparisons, contact sheets and selected native-size inspections. The tests used fabricated offline data on one Windows machine. Live accounts, purchases, online matches, independent physical displays and human play were outside this pass.

## Repeating a check

From the repository root, check `git status --short` and preserve any newer changes. The registry in `src/client/client_ui_capture.cpp` and the fixtures in `src/client/main.cpp` gained 80 states. Add a key in both locations for a missing case. Captures read the just-rendered back buffer before display and ignore desktop input except closing the window. The test suite intentionally requests `capture-missing-marker-art.png` to exercise the fallback.

```powershell
.\build_release_client.bat
$run = 'output\ui-review\check-' + (Get-Date -Format 'yyyyMMdd-HHmmss')
$arguments = @("--ui-capture=$run", '--ui-capture-size=1280x720', '--ui-capture-warmup=6',
    '--ui-capture-screens=deck-editor-drag-remove,card-editor-action-dropdown,story-seelie-reading-foresight-correction')
$client = Start-Process -FilePath .\build\Release\SteamTactics.exe -WorkingDirectory $PWD.Path -ArgumentList $arguments -WindowStyle Hidden -PassThru -Wait
if ($client.ExitCode -ne 0) { throw "Capture failed with exit code $($client.ExitCode)" }
Get-Content "$run\capture-manifest.json" -Raw | ConvertFrom-Json | Select-Object completed, sourceBinaryMatch, successCount
```

Omit the screen argument for the full registry. Use a fresh directory for each run. For the matchmaking regressions, capture `matchmaking` first at 800×600 with warmup 139 and then 213. For the editor clipping reproduction, run `card-editor-interactions` at 1280×800. The offline interaction checks run automatically when their named state is requested. For a drag, check that the ghost and highlight remain over the intended panel.

## Local evidence

The Git-ignored folder `output\ui-review\layout-20261226` holds the gallery, helpers, logs and `review-source.patch` backup. The client works without this folder. The backup contains the 30 source-file edits and is already applied to this checkout. The regular input snapshot is `d8e91c2700dc928aa46b66c331ac91875cdb50a94c9d90db629ddcedbc267017`. The measurement build under `probe` uses `bf5044cc8f0ae68a5176917ff126adf295e0483108e134e757b4ae803fbbbdba`.

- `final-<size>` holds the regular captures. The gallery retains 7,487 full-size PNGs and 900 contact sheets. All images are present at 800×600, 1280×800 and 1920×1080. Each other size has 244 full-size examples. A preview links to a full-size version from a labeled reference resolution. Identical archived PNGs share storage via NTFS hard links. Copy a file before editing it. The older `preview.html` predates the last fixes. The current gallery passed 15 search and navigation checks and validates all image references, including the shorter final sheets.
- `verified-analysis.log` covers the measured runs. `verified-final-regions.csv` locates differences. `eventisolated-events.csv` records Story input. `drag-test.csv` covers 72 artificial mouse movements in six matching captures. The faulty example remains at `hostinput-800x600/set-1/40-deck-editor-drag-remove.png`. The five-screen one-frame order check passed in `captureorder`.
- For another broad run, use `matrix.ps1` with a new round name and check that `all.txt` still matches the registry. Use `-Batch 1200 -Warmup 6 -Keep` for full-size originals or `-KeepHighlights` for selected images after validation. Allow about 24 GiB free for the 4K batch alone. Keep old and new binaries in separate rounds. Only the separate instrumented build writes geometry logs. The extra logging and event injection are confined to the local review folder.
