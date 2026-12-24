# UNDERGLASS on macOS (unofficial native port)

Native Apple-silicon build of the Windows demo, produced from this repository's
source and generation scripts. Tested on an Apple M4 (10-core GPU, 16 GB) with
macOS 27.2, Xcode 27.3 and Unreal Engine 5.9. Nanite's Metal SM6 path needs an
M2 or later.

The code is MIT (see [LICENSE](LICENSE)). The art, sound, story and name remain
the original author's, all rights reserved (see [ASSETS_LICENSE.md](ASSETS_LICENSE.md)).

## Requirements

| Tool | Version used | Notes |
|---|---|---|
| Xcode (full app) | 27.3 | Plus the Metal Toolchain component: `xcodebuild -downloadComponent MetalToolchain` |
| Unreal Engine | 5.9 (Mac) | Via Epic Games Launcher; build from the launcher install, no source build needed |
| Blender | 5.3.1 | The author used 5.2; 5.3 works |
| Python | 3.13 | With `numpy`, `scipy`, `Pillow`, `opencv-python-headless`, `numba`, `matplotlib` in a project `.venv` |

Set `UG_ROOT` to the repo root with a trailing slash and
`UE_LocalDataCachePath` to `<repo>/_ddc` for the commands below.

## 1. Generate art, textures and sound

Same scripts as the Windows build (see [BUILDING.md](BUILDING.md)), in dependency
order — surfaces first (the props lane reads `terracotta_BC.png`), and debris
last (it needs the props and moonflower exports):

```
.venv/bin/python Tools/art/surfaces/build.py
bash Tools/blender.sh Tools/art/creatures/build.py            # woodlouse beetle snail
bash Tools/blender.sh Tools/art/props/build.py
bash Tools/blender.sh Tools/art/flora/build.py
bash Tools/blender.sh Tools/art/life/build.py wax soil garden dandelion mint strawberry sundew puffball ant ladybird spider moth worm web feather watch oddments
bash Tools/blender.sh Tools/art/foes/build.py
bash Tools/blender.sh Tools/art/friends/build.py
bash Tools/blender.sh Tools/art/garden/build.py
bash Tools/blender.sh Tools/art/light/build.py
bash Tools/blender.sh Tools/art/machine/build.py
bash Tools/blender.sh Tools/art/toysa/build.py
bash Tools/blender.sh Tools/art/tree/build.py
bash Tools/blender.sh Tools/art/village/build.py
.venv/bin/python Tools/art/props/textures.py
.venv/bin/python Tools/art/flora/textures.py
.venv/bin/python Tools/art/creatures/textures.py
.venv/bin/python Tools/art/life/textures.py
.venv/bin/python Tools/art/foes/textures.py
.venv/bin/python Tools/art/toysa/textures.py
.venv/bin/python Tools/art/village/tex.py
.venv/bin/python Tools/art/tree/paint.py
.venv/bin/python Tools/art/debris/build.py
.venv/bin/python Tools/audio/build.py
```

macOS script fixes already applied on this branch: font lookups search
`/System/Library/Fonts/Supplemental/` with a Windows→Mac filename map
(`georgiab.ttf` → `Georgia Bold.ttf`, etc.; tree labels fall back to Comic Sans
MS where Segoe Print/Ink Free don't exist), `blender.sh` falls back to
`sysctl hw.memsize` instead of `/proc/meminfo`, and `machine/build.py` creates
its export directory.

## 2. Compile for Mac

```
<UE_5.9>/Engine/Build/BatchFiles/Mac/Build.sh UnderglassEditor Mac Development -Project=<repo>/Underglass.uproject
<UE_5.9>/Engine/Build/BatchFiles/Mac/Build.sh Underglass Mac Development -Project=<repo>/Underglass.uproject
```

Clang fixes already applied: `popen`/`pclose` in `Bot.cpp` (Windows `_popen`),
`using Super::Reset;` in `Friends.h`/`UGHud.h`, braces for a dangling else in
`Beam.cpp`, and per-module warning settings in `Underglass.Build.cs`
(`UnreachableCodeWarningLevel=Off` for the first-match iterator idiom clang
warns on, `DanglingWarningLevel=Warning`).

## 3. Import and build the world

```
<UE_5.9>/Engine/Binaries/Mac/UnrealEditor-Cmd <repo>/Underglass.uproject -run=pythonscript -script=<repo>/Tools/ue_import.py -unattended -nosplash -nosound -AllowCommandletRendering
<UE_5.9>/Engine/Binaries/Mac/UnrealEditor-Cmd <repo>/Underglass.uproject -run=pythonscript -script=<repo>/Tools/ue_audio.py -unattended -nosplash -nosound -AllowCommandletRendering
<UE_5.9>/Engine/Binaries/Mac/UnrealEditor-Cmd <repo>/Underglass.uproject -run=pythonscript -script=<repo>/Tools/ue_all.py -unattended -nosplash -nosound -AllowCommandletRendering
```

First editor run compiles the engine's Metal shaders (tens of minutes; cached
in `_ddc` afterwards). The jelly material (`Shaders/Jelly.hlsl`, injected as a
UE Custom node) compiles for METAL_SM6 as-is.

## 4. Cook and package

```
<UE_5.9>/Engine/Build/BatchFiles/RunUAT.sh BuildCookRun -project=<repo>/Underglass.uproject -noP4 -platform=Mac -clientconfig=Development -skipbuild -nocompileeditor -cook -unversionedcookedcontent -stage -pak -iostore -compressed -package -archive -archivedirectory=<repo>/_build -nodebuginfo -utf8output -unattended -AdditionalCookerOptions=-cookprocesscount=1
```

Note `RunUAT.sh` lives in `Engine/Build/BatchFiles/` in 5.9, not in the `Mac/`
subfolder. Output: `_build/Mac/Underglass.app` (~2.5 GB). It is ad-hoc signed
by the linker; for local play remove quarantine if present
(`xattr -dr com.apple.quarantine Underglass.app`).

## 5. Playing on the M4

Defaults (Epic scalability at your display's native resolution) are too much
for a base M4. The settings that play well: 1920×1080, 70% internal resolution
scale, scalability groups low, and Lumen GI/reflections, virtual shadow maps
and Nanite tessellation off. The cvar half is baked into Mac builds by
`Config/Mac/MacEngine.ini` (a user-level `Engine.ini` is deleted by Unreal
after each run, so launching the `.app` directly keeps the profile);
`./play-mac.sh` still applies the same cvars for the editor/_build binary.
The scalability half lives in
`~/Library/Containers/com.YourCompany.Underglass/Data/Library/Application Support/Epic/Underglass/Saved/Config/Mac/GameUserSettings.ini`
— or just set it in the game's own Settings menu (`Esc`), Sharpness → Faster
included.

The mouse is captured for looking around: `Esc` opens the menu, `⌘Tab`
switches away and releases the cursor, `⌥⌘Esc` force-quits if hung.

Not done here: a Shipping-config cook (the author's Windows demo is
Development; Shipping is the remaining perf lever), code signing/notarization
for distribution beyond your own machines, and any use of the bot/video
tooling (`Tools/ue.ps1` is PowerShell/Windows-only; the game's bot scripts run
fine against the Mac binary with `-UGBot=<script>`).
