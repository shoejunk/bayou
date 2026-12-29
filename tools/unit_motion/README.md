# Unit animation sheets

The playable art lives in `assets/animations`. The game reads a row of
square frames. The middle 256 pixels of a cell have the same registration
as the resting token. Additional transparent padding keeps tips, wings and
sparks in bounds. Each strip is at most 8192 pixels wide.

The CMake target `client_animation_frames` reads PNG headers each time a
client or Story test is built. `src/client/client_animation.hpp` uses this
index for card and snapshot data, including clients connected to an older
card catalog. At draw time the loaded texture determines the count.
Rectangular custom sheets use the count in the card. Frame counts do not
change match timing or the network format.

## Rebuilding the artwork

Run these PowerShell commands from the repository root with a configured
CMake build. The renderer uses the project's SFML and C++ toolchain.
Packing requires Node 22.2+ and verification uses Python, Pillow and NumPy.

Use the original pose drawings as input. Reprocessing a finished strip
would add the effects twice. The revision below contains the 392 source
strips. Use a fresh staging folder for a full pass.

```powershell
$work = 'output/unit-rebuild'
New-Item -ItemType Directory -Path $work
git archive --format=zip --output=output/unit-rebuild/keys.zip 496f9a2614ac6c7203f4103dd8cfbe2b354bf5f2 assets/animations
Expand-Archive "$work/keys.zip" "$work/original"
$keys = "$work/original/assets/animations"
cmake --build build --config Release --target unitmotion
.\build\Release\unitmotion.exe $keys "$work/render"
node tools/unit_motion/pack.mjs "$work/render" "$work/packed"
python tools/unit_motion/verify.py "$work/packed" --source $keys
```

Review the packed files before replacing art. For a smaller pass, append
one or more case-sensitive sheet name fragments to the renderer command,
such as `marrowind` or `-attack`. Pack to a fresh directory and omit
`--source` from the partial check.

- `tracks.hpp` assembles the original poses, registers the bow and rifle,
  grades older opaque spell flashes and defines extra sequences for
  units missing a sheet. The [painted
  atlases](prompts.md) are offline inputs.
- `motion.hpp` matches adjacent drawings in both directions. Sampling and
  compositing happen in premultiplied alpha, independently for each cell.
- `src/client/client_attack_art.hpp` holds the original contact pose, the
  release point in token coordinates, palette, facing and optional second
  strike for each attack. `effects.hpp` paints the weapon effect.
  `src/client/client_combat_effects.cpp` connects it to a board target.
- The normal cycle has 30 walking or idle poses and 24 combat poses.
  Oversized characters use fewer frames to stay within the texture limit.
  The impact cue is at 180 ms during a 420 ms attack. Movement is 950 ms.
- `pack.mjs` recompresses PNG data losslessly, checks the scanlines and
  writes the actual frame count into each PNG. `verify.py` checks for
  blank or repeated poses, dirty alpha, missing gutters and loop seams.

Once the files are reviewed, install the approved PNGs, rebuild and check
playback. The two capture fixtures use a fixed 60 Hz clock. Try warmups
of 6, 11, 18 and 39 frames in separate output directories to inspect
windup, contact, recovery and the end of a fall.

```powershell
Get-ChildItem "$work/packed" -File -Filter *.png | Copy-Item -Destination assets/animations
.\build_debug_client.bat
cmake --build build --config Debug --target storymodetest audiotest
.\build\Debug\storymodetest.exe
.\build\Debug\audiotest.exe
.\build\Debug\SteamTactics.exe --ui-capture=output/unit-rebuild/impact --ui-capture-screens=game-attacks,game-weapon-stances --ui-capture-warmup=11 --ui-capture-size=1920x1080
```
