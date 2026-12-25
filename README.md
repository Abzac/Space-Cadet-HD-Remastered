# Space Cadet HD Remastered

**A Windows remaster of 3D Pinball: Space Cadet.** The mission targets still drop with the same clack, the arrows still lead you to the launch ramp, and an ill-timed flip can still cost you the ball. The difference is easiest to see in motion. Send the ball past a lit bumper and watch its colour travel across the polished steel.

![The Space Cadet table during play, with the original backglass layout and live mission display](docs/screenshots/table.webp)

[7.6.2 — Playfield Lighting](docs/releases/7.6.2.md) · [7.6.1 — Christmas Update Hotfix](docs/releases/7.6.1.md) · [Christmas Update features](docs/releases/7.6.md)

## At a glance

- **4× upscaled artwork** with HDR and SDR support and three playfield saturation settings.
- **Dynamic lighting** with soft shadows, warm light in the launch lane and lamp reflections on the steel ball.
- **Three rule sets** on the familiar table. Windows XP is the default. Choose Maxis Full Tilt! or Maxis (manual) for multiball.
- **120 Hz physics** with interpolated ball and flipper motion. Auto follows your display up to 240 FPS.
- **Smoother animations** for the plunger spring and both spinners. Fast shots send the white blades spinning more rapidly before they coast to a stop.
- **4× as many sound-effect channels** (8 → 32), with all 60 original effects.
- **[Five music options](#one-theme-five-versions)** — Original MIDI and four selectable SoundFont recordings.
- **22 languages** for menus, controls, help and the dot-matrix displays.
- **Controller support** for Xbox, DualShock 4, DualSense and Steam Input.
- **Optional Meditative mode** with unlimited fuel and rearming kickbacks.

The artwork may feel unfamiliar on the first launch, especially if you know the Windows table by heart. Give it a ball or two. The old routes, sounds and lamp cues are good landmarks while your eye adjusts to the new materials.

The screenshots on this page were captured in SDR from version **7.3** using the default **Low** playfield saturation. On an HDR display, the lamps and dot-matrix displays have additional brightness headroom.

## The table

https://github.com/user-attachments/assets/eb8e63a9-61d9-4f9d-af39-a0f3922615e8

[Download the gameplay clip (0:27, MP4, 10 MB)][gameplay] · Look for the lightning at the slingshots and the reflections moving across the ball.

[gameplay]: https://raw.githubusercontent.com/Abzac/Space-Cadet-HD-Remastered/master/docs/videos/Space-Cadet-HD-7.3-Gameplay.mp4

- **Rules and scoring.** Press **Esc** and choose **Table rules** to set the rules for the next game. Each rule set has separate Classic and Meditative high scores. Your previous scores stay with Windows XP.
- **Four-times-resolution artwork.** The HD set combines AI-assisted enlargement with redrawn and aligned artwork. The artwork and its masks follow the original mechanisms as they move. Spinner blades rotate about their axles, the plunger spring compresses between its original poses, and raised rails pass in front of the lamps below. HD graphics and lighting stay on. You can toggle edge smoothing in Settings.
- **Light with a source.** On compatible Windows displays, Direct3D 11 outputs linear scRGB HDR. Lit inserts, the dot-matrix displays and electrical flashes can rise above the brightness of the printed playfield. The steel ball traces reflection rays against relief reconstructed from the original depth data. Nearby lights and metal guides contribute to what you see as it rolls. The game also runs in SDR.
- **More precise rebounds.** The solver locates the first contact in each step and uses the outgoing speed for the remaining time. A second contact can happen in the same step. Left and right flipper strokes receive the same angular precision. Friction at the table, rails and flippers gives the ball its own angular velocity. Side spin can change the direction of a glancing rebound, and the polish turns with the ball.

![An electrical discharge at a slingshot during play](docs/screenshots/electric-rebound.webp)

The plunger can be drawn before the ball arrives. Release it with the ball seated for a normal launch. If a weak shot rolls back down the launch lane, you can catch it with a second stroke.

### Watch between shots

The galaxies turn independently, carrying their red star belts. The green planet turns slowly on the backglass. Current travels down the blue veins in the playfield and through the softly breathing central disc. The two stars behind the flippers light in turn while you wait to launch. Hit a slingshot to see its faint electrical pattern break into a flash. On the backglass, look for a glint crossing the title or a brief flare from the rocket exhaust. The cabinet wear setting adjusts occasional loose-contact flickers in lit inserts and individual display dots. Set it to zero for a steady cabinet.

![The ball among the upper bumpers, rails and mission lanes](docs/screenshots/upper-playfield.webp)

### Playing with Maxis rules

Choose **Maxis Full Tilt!** and start a new game. Match the wormhole colour three times to start Meteor Storm with three balls. Complete Maelstrom with one ball in play to release three more. A mission pays 100,000 points on acceptance. Finishing a mission other than Time Warp awards a Replay and the jackpot.

Choose **Maxis (manual)** to try the printed rules where they differ from the original Full Tilt! game. For example, the manual asks for 12 hits in Alien Menace and 5 in Satellite Retrieval. The game uses 8 and 3.

### Meditative mode

Open **Esc**, tick **Meditative**, then select **Play** to start a new game. Both outlane kickbacks rearm, fuel stays full, and nudges are gentler and rate-limited with no tilt penalty. A well-timed stroke at the tip of a flipper can reach an otherwise unreachable centre shot. Leave the flippers down or press too late and the ball can still drain. Switch between the two high-score tables with the mouse or the controller shoulders.

## Sound and music

All 60 original WAV effects are preserved. The mixer has **32 simultaneous effect voices**, up from eight, so a flipper, a bumper and a long mission cue can finish together even when the table gets busy. A stereo-linked peak limiter protects loud combinations while keeping individual hits at their recorded level.

Ball impact sounds are on by default and add speed-sensitive clicks at the rails, flippers and other impact surfaces. Rubber contacts have a softer tone. In **Esc → Settings**, enable **Positional table stereo** to hear mechanical sounds follow the ball across the table, or **Table reverb** to add a short room response. Both effects are experimental and start switched off. **Listen** plays the left flipper, a right rail hit and the plunger through the selected settings while the game stays paused. Switch off ball impact sounds to hear the same sequence without the rail click.

### One theme, five versions

Each version plays the same four bars of the Space Cadet theme at matched loudness. With the table sounds muted, it’s easy to hear how the vibraphone and muted guitar change from one version to the next.

https://github.com/user-attachments/assets/46925937-05e4-4691-8196-5baffc88ad2f

[Download the full-quality music comparison (0:42, MP4, 15 MB)][music-comparison]

[music-comparison]: https://raw.githubusercontent.com/Abzac/Space-Cadet-HD-Remastered/master/docs/videos/Space-Cadet-HD-7.3-Music-Comparison.mp4

**You can choose any of the five versions in the game.** Press **Esc**, open **Settings**, turn on **Music** and pick your favourite under **Instrument bank**.

**Original MIDI** uses your system’s MIDI synthesizer, so it may sound different from the Windows example in the video. **GeneralUser GS**, **Arachno**, **FluidR3 GM** and **TimGM6mb** are stereo recordings of the same 28-bar loop, matched at about −18.8 LUFS. Switching between these four recordings keeps your place in the music.

New profiles start with music on. The Windows package uses **GeneralUser GS** by default. Existing profiles keep their saved settings. Music and table sounds have separate volume controls, set to **50/128** and **128/128** respectively. Table sounds are on by default.

When music is enabled, the opening light show plays to the sounds of the table. The theme starts after the first ball reaches the plunger and its feed sound finishes. Starting another game keeps the music in the same phrase.

## At the cabinet

Open the in-game menu with **Esc**. **F1** opens the controls. **Guide** has 31 topics, and **Missions** covers all 17 missions. The playfield highlights the relevant targets as you browse. During a mission, the pause menu shows the current objective. Choose a proportional window size, cycle the presets or fill the display. Maximizing the window enters fullscreen. Switching away pauses the game. When a ball is in play, an optional countdown and a brief cue around the ball help you find it again.

| In-game menu | High scores |
| --- | --- |
| ![The English cabinet menu with Resume and the Meditative option](docs/screenshots/cabinet-menu.webp) | ![The high-score panel with Classic and Meditative tabs](docs/screenshots/high-scores.webp) |

### Frame rate

Open **Esc → Settings → Frame rate**. Auto follows the current display up to 240 FPS and uses 60 FPS if the refresh rate is unavailable. You can also select 30, 60, 75, 90, 120, 144 or 240 FPS. The simulation always runs at 120 Hz.

### Default controls

| Action | Keyboard or mouse | Controller |
| --- | --- | --- |
| Flip left / right | Left: **Left Shift**, **Left Ctrl** or **Z**. Right: **Right Shift**, **Right Ctrl**, **.** or **/**. Keys follow physical positions on a US keyboard across layouts. Mouse: left / right button | **LB / RB** on Xbox, **L1 / R1** on PlayStation |
| Launch the ball | Hold **Space** or the **Down Arrow (↓)** to pull back the plunger, then release the key to launch. The middle mouse button works the same way. | Hold and release **A / Cross**, or pull the **right stick** down and let it return |
| Nudge left / right / up | **X / → / ↑**, or the side mouse buttons for left and right | **D-pad** or **left stick** in that direction |
| Open the menu or go back | **Esc** | **Menu / Options** |
| Open in-game help | **F1** | Choose **Guide** or **Missions** in the menu |
| Start a new game | **F2**, or **Space** after game over | **Cross** (PlayStation) or **A** (Xbox) after game over |
| Pause or resume | **F3**, or **Space** to resume a manual pause with the menu closed | Can be bound in Controls |
| Toggle fullscreen / cycle window sizes | **F4 / F7**. Double-clicking the backglass also toggles fullscreen. | Can be bound in Controls |
| Toggle table sounds / music | **S** or **F5** for sounds, **M** or **F6** for music | Can be bound in Controls |
| Rebind controls | **F8** or **Esc → Controls** | Choose **Controls** in the menu |

Xbox controllers, PlayStation DualShock 4 and DualSense, and standard controllers exposed by Steam Input use SDL's game-controller mappings. In **Controls**, you can assign up to four keys to each action. To edit a keyboard binding, choose slot **1**, **2**, **3** or **4**. Select an action and press the physical key, mouse button, trigger or controller button you want. Left and right modifiers have separate bindings. In menus, use the left stick or D-pad to move the highlight and press **Cross / A** to confirm. **Controller vibration** adjusts feedback from rail and rubber impacts, posts, bumpers, slingshots, the spring release and launch, table nudges and tilt. Stronger hits give stronger feedback, including with table audio muted. The default strength is **50%**. A flipper gives a short click on each stroke and a heavier knock when it hits the ball. A served ball gives a lighter tap when it lands on the plunger. Both outlane kickbacks, a lost ball and tilt have distinct feedback. **Space effect vibration** follows the full opening light show and the melody when a ball drains. The physical drop takes priority, then the motors pick up the melody in time with the sound. Mission cues and other table effects give shorter rhythmic accents so flippers and impacts stay distinct. Game over has a distinct descending vibration when the original data omits its final sound. You can turn it off independently. Set the slider to zero for silent motors. The analog plunger remembers the deepest pull before release. Analog nudging and analog launching can be switched independently.

## Language support

The game starts in English on a fresh profile. Select a language by its native name in **Esc → Settings → Language**. The menu, control labels, help, high scores, shortcut hints and current table messages switch during play.

| | Languages |
| --- | --- |
| Latin alphabet | Czech, Danish, Dutch, English, Finnish, French, German, Hungarian, Italian, Norwegian Bokmål, Polish, Portuguese (Brazil), Portuguese (Portugal), Spanish, Swedish, Turkish |
| Greek and Cyrillic | Greek, Russian |
| East Asian scripts | Chinese (Simplified), Chinese (Traditional), Japanese, Korean |

All 22 languages have dot-matrix status and mission text, including accented letters, kana, kanji, hangul and Chinese characters. Long messages wrap and can span several display pages. The original bitmap font in the upstream engine covered ASCII. This version supplies fixed dot patterns for the other scripts.

Each language has a UTF-8 XML catalog in `SpaceCadetPinball/Locales` (the `Locales` folder next to the executable in a distribution). To edit wording, preserve the entry IDs and format placeholders and restart the game. If a translation needs new characters, regenerate the font subsets with `tools/build_cabinet_bitmap.py`. The guide text is compiled from `SpaceCadetPinball/FlightGuideText.inc`. Arabic and Hebrew are outside the current language set.

## Run or build on Windows x64

Windows x64 is the verified platform for 7.6.2. Linux and macOS builds are experimental and untested. You may encounter build errors or differences in fullscreen behaviour, input and audio. The HDR output currently requires Windows.

The repository contains the engine, remastered artwork masters and build recipes. Supply the original Windows game data from your own installation. The original executable, WAV effects, MIDI score and game DAT are distributed separately from this source tree.

1. Install Visual Studio 2022 with the Desktop development with C++ workload, the Windows SDK and CMake.
2. Extract the Visual C++ development ZIPs for [SDL 2.32.10](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10) and [SDL_mixer 2.8.1](https://github.com/libsdl-org/SDL_mixer/releases/tag/release-2.8.1) into `deps`. The build script expects `deps/SDL2-2.32.10` and `deps/SDL2_mixer-2.8.1`.
3. Run the following in PowerShell from the source root. Replace the example path with the folder containing your own `PINBALL.DAT`.

```powershell
.\BuildForWindows.ps1
$original = 'D:\Games\Pinball'
$data = New-Item -ItemType Directory -Force .\bin\Release\Data
Get-ChildItem -LiteralPath $original -File | Where-Object Extension -In '.DAT','.MID','.WAV' | Copy-Item -Destination $data.FullName
```

**HD artwork.** Copy the complete `HD` folder from the 7.6.2 distribution beside the executable. It includes the additional artwork and the `playfield-light.bin` map required for the new lighting. To generate the base texture set, follow the Python setup and weights download in [the artwork build notes](BUILD-HD.md), then run the command below in that Python environment. It builds the texture set from the original Windows DAT, the included art masters and the Real-ESRGAN weights.

```powershell
python tools/art-v2/bake.py bin/Release/Data/PINBALL.DAT bin/Release/HD --weights realesr-general-x4v3.pth
```

**Music.** Original MIDI uses the score in `Data`. Copy the packaged `Music` folder alongside the executable or rebuild the four Ogg loops from your own MIDI. The [soundtrack build guide](tools/BONUS-MUSIC.md) lists the instrument banks, exact output filenames and rendering commands.

```powershell
.\bin\Release\SpaceCadetHD.exe
```

Scores, bindings and settings are stored in `%APPDATA%\SpaceCadetHD\imgui_pb.ini`. For implementation details, see the [physics notes](PHYSICS-HD7.md) and [mixer measurements](AUDIO-HD7.md).

## Roadmap

Future platform work includes:

- Bring the SDR remaster to Linux and macOS and verify window and fullscreen behaviour, controller input and audio on each platform.
- Explore a PortMaster release for Linux-based retro handhelds, with particular attention to playfield readability and rendering performance on small screens.

## Where it comes from

The engine license covers its source code. Original game assets, title artwork and third-party projects retain their respective notices. The Real-ESRGAN license is included in `tools/Real-ESRGAN-LICENSE.txt`. Screenshots show the remaster running with the original game data.

Space Cadet HD Remastered is a fork of k4zmu2a's **SpaceCadetPinball**, the reverse-engineered engine for *3D Pinball for Windows – Space Cadet*. Its reconstruction makes it possible to keep the original table logic and build the remaster around it. The source snapshot is `cb9b7b886244a27773f66b0b19fdc2998392565e`. For the engine's history, credits and MIT terms, see the [upstream project notes](docs/upstream-project.md), [license](LICENSE) and [original repository](https://github.com/k4zmu2a/SpaceCadetPinball).
