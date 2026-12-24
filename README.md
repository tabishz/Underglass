# UNDERGLASS

**one small jelly, one enormous cannonball**

![UNDERGLASS](media/hero.jpg)

## [Download the Windows demo](../../releases/latest)

Unzip, run `Underglass.exe`. No installer. Read [System requirements](#system-requirements) first.

**Mac:** an unofficial native port (Apple silicon, M2 or later) is in [this fork's releases](../../releases/latest). Build steps and notes: [MACOS.md](MACOS.md).

You're Pip. You're made of jelly, you're about as big as a hazelnut, and you've just decided to do a cannonball into the giant fountain at the end of the glasshouse.

It's empty. So first you'll have to flood a potting bench, smash a very large glass bell and trick a stag beetle into fixing the plumbing, all before Wren gets home from school.

| | |
|---|---|
| ![Sticky Pip has a thought](media/shot9-thoughts.jpg) | ![Swimming in the fountain](media/shot10-boat.jpg) |
| ![The village in a suitcase](media/shot3-village.jpg) | ![The machine](media/shot8-machine.jpg) |

[Watch the trailer](media/trailer.mp4)

## What you do

- **Roll, stick and squash.** Your body is soft all the way through. It clings, peels, stretches, hangs and lands with a splat.
- **Drink dew to grow.** As you get bigger, the things around you stop being walls and start being things you can move.
- **Fling yourself.** Aim, wind up and launch.
- **Melt flat** to slip under things, or **wring yourself out** to get small again.
- **Carry things inside you**, where you can see them, then fire them out.
- **Change what you are made of** with three essences: one makes you stickier, one hard and heavy, one glow.
- **Poke at everything.** Insects with their own routines, leaves, pots, a machine on an old school desk, a village built from odds and ends.

Three things have to happen before the fountain runs again. Pip's thoughts float up to the corner and stay there as bubbles; hold `TAB` to open them. There are also eight keepsakes to find; a warm light sits over each one. After the ending, every cannonball gets marks out of ten.

If spiders are not for you: `Esc`, Settings, **Fluffy spiders**.

## Controls

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| Roll | `W` `A` `S` `D` or arrow keys | Left stick |
| Look | Mouse | Right stick |
| Jump; hold against a wall to cling | `Space` | A |
| Aim a launch | Hold right mouse | Left trigger |
| Launch power | Mouse wheel while aiming | D-pad up / down while aiming |
| Launch | `Space` while aiming | A while aiming |
| Grip, or take a small loose thing into your body | Hold `E` | Right trigger |
| Fire what you carry | Left mouse | Right trigger while aiming |
| Go flat | `Q` | Left shoulder |
| Clench: wring yourself out, shake things (or ice) off | Hold `R` | Right shoulder |
| Camera distance | Mouse wheel | not mapped |
| Show goals | Hold `TAB` | Back / View |
| Menu | `Esc` | Start / Menu |
| Un-stick yourself | `Backspace` | not mapped |
| Put everything back, keep progress | `F5` | from the menu |
| Save a picture and a note of this moment | `F8` | not mapped |

Settings: mouse speed, invert look, volume, sharpness, quality, background blur, motion blur, window, V-sync, hints, fluffy spiders. Gamepad support is in the code but has not been tried by a person.

## System requirements

Tested on **one PC only**: NVIDIA RTX 5090, AMD Ryzen 9 9950X, 32 GB RAM, Windows 11, at 1080p and 1440p. **No other hardware has been tested.** We do not know the minimum.

- Windows 64-bit
- A graphics card and driver with DirectX 12 and Shader Model 6
- About 2.5 GB of free disk space after unzipping

Measured on 22 December 2026:

| Resolution | Mean frame rate, by area | Worst frame |
|---|---|---|
| 1440p, automatic sharpness (version 0.3.0) | 67 to 90 fps | 31 ms |
| 1440p, with a 3D render running on the same PC (earlier build) | 37 to 74 fps | 63 ms |

At 1440p the limit was the processor. If it runs slowly: `Esc`, Settings, **Sharpness**, **Faster**.

## Known issues

- This is a demo. It has been checked mostly by automated scripts, plus one 31-minute session by a person, which did not reach the ending. Feel, difficulty and sound have had the least human judgement.
- If you get stuck, press `Backspace`, or `F5` to put everything back.
- Frame rate dips and occasional hitches, mostly in the busiest areas. In that session the game once dropped to about 20 fps for ten seconds. A likely cause is fixed, but the drop itself was never reproduced. The first start takes longer.
- You can pass through the cogs of the machine on the school desk.
- The build is not code-signed, so Windows may warn you before it runs.

Found something else? Open an issue with your graphics card, processor, resolution and what you were doing. `F8` saves a picture and your position in `Underglass\Saved\Moments`.

## How it was made

- **A soft-body solver written for this game.** The jelly is a tetrahedral mesh solved with XPBD and a stable neo-Hookean material, with contact, friction and adhesion that can break. It is plain C++ with no Unreal types, so it can be tested on its own (`SolverLab/`).
- **A raymarched jelly material.** Each frame the body is turned into a signed distance field, and a custom shader (`Shaders/Jelly.hlsl`) traces rays through it: thickness, absorption, refraction, inner bubbles, and the things you are carrying.
- **Liquid splats.** Particles that form threads, necks and beads, skinned into one surface.
- **Sound made as you play.** Contact sounds are synthesised live from what is hitting what. Music and ambience are generated by Python scripts.
- **Models made in Blender by script.** The glasshouse, props, plants and creatures are built by Python, and textures are painted by Python. The level is assembled by script too.

Built in Unreal Engine 5.9. The full code is here; the finished art, sound and maps are not, so read [BUILDING.md](BUILDING.md) before you open it. See [BUILDING.md](BUILDING.md), [CREDITS.md](CREDITS.md) and [CHANGELOG.md](CHANGELOG.md).

## Licence

All the source code and scripts are [MIT](LICENSE). The art, sound, story, characters and name are not: all rights reserved, see [ASSETS_LICENSE.md](ASSETS_LICENSE.md). Videos and streams of the game are welcome, monetised or not.

## Who made it

Built with **Claude Code** (lead: Claude Opus 5.6, with Claude Sonnet 5.6 helpers), directed by **Matt (MattVidPro)**. The code, the art scripts and the sound scripts were written by the AI; Matt set the goal, the taste and the direction.

---

UNDERGLASS uses Unreal&reg; Engine. Unreal&reg; is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal&reg; Engine, Copyright 1998 - 2026, Epic Games, Inc. All rights reserved.
