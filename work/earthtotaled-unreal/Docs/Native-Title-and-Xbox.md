# Native World Archive and Xbox controls

This feature brings the approved EARTHtotaled World Archive into the existing
Unreal Windows game. It uses the original wordmark and dry-Earth texture in a
Canvas HUD and a native globe material. There is no browser runtime or new game
engine. Existing saves, worlds, campaign and mouse/keyboard bindings remain the
foundation.

## Windows beta

Extract the complete private beta and run **Play EARTHtotaled Beta.exe**. The first launch copies the stable survivor slots and their previous checkpoints into a separate beta profile. Subsequent launches keep beta progress there. The launcher uses the native fullscreen executable. Find the beta profile under `%LOCALAPPDATA%/EARTHtotaled-WorldArchiveBeta/Profile/Saved`.

On the archive, LB and RB select a pin. Press the Xbox Menu button to play the selected survivor or create a world in an empty slot. A selects the focused control and B goes back.

## Build and play

Use Unreal Engine 5.8 and the existing Windows C++ build prerequisites described
in the project README. Use the integrated EARTHtotaled source. From the repository root:

```powershell
Set-Location work\earthtotaled-unreal
.\Build-Unreal.ps1 -Mode Play
```

This builds the Editor target, imports the required artwork, then launches the
native game window. A checkout with an existing `Saved/content-ready.txt` still
runs the focused title importer; it cannot skip the new artwork just because the
older world content has already been imported. `-Mode Content` imports all
content, and `-Mode Package` follows the existing Windows packaging path.
`-Mode Editor` only compiles C++.

### Add the purchased opening music

The owner's recording is supplied separately as `EARTHtotaled-Title-Audio.zip`.
Extract that archive into this Unreal project directory, so the resulting path
is:

```text
work/earthtotaled-unreal/ArtSource/Private/S_TitleOpening.wav
```

Then run the build/play command above. Alternatively, point
`EARTH_TITLE_MUSIC_WAV` at an existing 16-bit PCM WAV before launching Unreal.
The source and imported `S_TitleOpening.uasset` are ignored by Git. The importer
preserves a previously imported sound if its source is subsequently unavailable.
Missing audio is shown honestly in Settings; the menu remains usable.

The supplied WAV is the original purchased MP3 decoded to PCM, without cuts,
new composition or volume changes. The imported sound loops, but the recording's
end-to-start transition still needs a listening check. Playback begins on the
native title, fades in, has independent volume/mute controls, continues through
title-origin settings and guides, and stops when leaving the title context. The
ordinary world score/weather are muted while the title context is active.

## World Archive behavior

- The ten existing survivor slots are shown five at a time. Cards display real
  name, seed, level and played minutes. Empty and unreadable saves are explicit.
- Existing saves receive deterministic, distinct globe positions without being
  rewritten. New saves store a name, latitude and longitude with their seed.
  Each new pin also selects a landing point on the approach to Shelter 09. The world seed drives terrain generation. Loading an existing world uses its stored checkpoint.
- Selecting a card or visible globe pin frames its location and stops automatic
  rotation. Mouse drag or right stick rotates the sphere. Reduced motion stops
  automatic rotation and conflict effects and snaps location changes.
- New World offers a generated name/seed, an optional controller-operated
  character picker, location selection and guided campaign/free exploration.
  Keep the defaults to create a world without typing. New locations must be at
  least eight degrees from another occupied slot.
- New-world creation uses the existing slot writer and level travel. Replacing
  an occupied slot still requires confirmation and preserves its previous bytes.
  Removing a save requires a separate confirmation and first writes a uniquely
  named recovery copy in `Saved/SaveGames`. Cancelling a draft cannot leak its
  metadata into a subsequent save operation.
- Open More for transfers, the field guide, mods and updates. With a pad, import and export use `Saved/Transfers/EARTHtotaled-slot-NN.etsave` for the selected slot. Mouse and keyboard retain the Windows file picker.
- Title-origin panels never autosave the startup world, including after removing
  the active slot or opening an unreadable save.
- Materials Exchange is explicitly unavailable until a real service exists. It
  changes no balances or inventories. No lobby, co-op or shared-world networking
  is introduced.

The decorative cyan cities, amber hives and battle lights reproduce the approved
prototype's geography. They are fictional title art, not live player locations
or a visualization of a particular save's buildings.

## Rendering

The world camera renders a 480-line PS2-style image before the Canvas HUD is drawn. The existing display option selects clean or dithered color. The opening and rail observation cameras share the field pass. The native globe uses the approved dry-Earth texture and a limited color palette. The wordmark, save markers, focus indicators and text retain the display resolution.

## Xbox mapping

The native player controller uses Unreal's Windows gamepad path and Xbox-style
buttons. Keyboard/mouse remain usable and the hints follow the last meaningful
input. Stick drift is filtered with one configurable radial dead zone; look speed
is time-based. Controller settings are stored on this PC.

| Context | Control | Action |
|---|---|---|
| Menus | D-pad or left stick | Choose an action |
| Menus | A / B | Select / Back |
| Inventory | X | Star or unstar the focused owned gun or usable supply |
| Menus | Y | Read context aloud through the existing guide |
| Title globe | Right stick | Rotate Earth |
| World Archive | LB / RB | Select previous / next save |
| New World | X | Choose the location at globe center |
| Archive | X | Frame the selected save |
| Gameplay | Left stick / click | Move / toggle sprint |
| Gameplay | Right stick / click | Look / flashlight |
| Gameplay | RT / LT | Fire / aim; use the equipped tool |
| Gameplay | A | Jump; existing air-jump/jet controls |
| Gameplay | Hold B | Crouch and loot sweep |
| Gameplay | X / Y | Interact / next weapon |
| Gameplay | RB / LB | Reload or rotate tool / Field Tools menu |
| Gameplay | View / Menu | Inventory / Pause |
| Gameplay | D-pad up / down | Map / Journal |
| Gameplay | D-pad left / right | Heal / Drink |
| Builder | RT / LT | Place / salvage |
| Builder | RB / Y / B | Rotate / next piece / cancel |
| Boring tool | RT / LT / RB | Bore / survey / change cutter |
| Map | Left stick / LB-RB | Pan / zoom |
| Map | A / X / Y / B | Place pin / remove tracked pin / center / Back |
| Map | R3 | Open the 1.25 rail command desk |

Field Tools exposes the builder, boring tool, winch, skills, building material,
building upgrade, supplies, guidance and controller settings without keyboard
shortcuts. Vehicle controls call the existing vehicle actions and display their
own hints. Look speed, dead zone, vertical inversion and hold/toggle aiming are
available in Settings → Xbox Controller and from Pause. **Remap gameplay buttons** lets the player select an action and press its new button. Conflicting actions swap places. Menu navigation keeps its fixed A/B controls. Press LB in the field and open Favorite kit to reach starred gear.

Menu transitions release fire, aim, sprint, jumping and movement. Held buttons
must be released before they can activate a different context; sticks must return
to neutral. Disconnecting the active controller pauses ordinary single-player
gameplay, releases held controls and offers keyboard/mouse fallback. Reconnecting
does not automatically resume the world.

## Original feature-branch checks

The original draft was prepared in a Linux workspace. The standalone checks below cover globe projection and controller math. Native Windows runs exercise the real Canvas, input, audio, saves and level travel.

Completed checks use the actual production math headers:

```bash
g++ -std=c++17 -Wall -Wextra -Werror -pedantic Tools/title-math-check.cpp -o /tmp/et-title-check
/tmp/et-title-check
g++ -std=c++17 -Wall -Wextra -Werror -pedantic Tests/controller_math_test.cpp -o /tmp/et-pad-check
/tmp/et-pad-check
python3 -m py_compile Tools/import-title.py Tools/bootstrap-content.py
```

- Globe math: 5,567 checks, including 1,598 visible projection round trips,
  dateline and polar limits, invalid values, easing and distinct legacy pins.
- Controller input rules: 32 checks covering drift, diagonal bounds, look at
  30/60/120/144 FPS, navigation repeat and held-input transition guards.
- Python syntax and WAV preflight checks, including rejection of malformed and
  truncated recordings. The original logo/texture hashes are preserved.
- Source review of native API signatures, unique UI hitbox IDs, title save
  isolation, draft metadata, existing backed-up slot writes and audio state.

### Repeating Windows validation

1. Build the Editor target; import title content. Read `Saved/title-import.json`
   and check the Unreal log for material/shader errors. A saved material graph
   does not by itself prove that its shader compiled.
2. Launch at 1280×720 and 1920×1080. Check logo alpha, planet lighting/continents,
   pin alignment across ±180°, visible focus, all submenus and reduced motion.
3. Use an isolated test save directory to create, reload, replace, cancel,
   import/export and remove a test save. Verify seed/name/location persistence,
   retained previous/recovery bytes, and that visiting the title never recreates
   a removed save. Do not perform destructive checks on personal survivors.
4. With a real Xbox controller, navigate the complete title/create/load/settings
   flow, map, inventory and Field Tools. Play the opening vehicle and on-foot
   sections. Check disconnected/reconnected controllers, pause, alt-tab, hotplug,
   and switching back to mouse/keyboard. Hold A, RT and a stick during menu and
   level transitions and confirm they do not leak into the new context.
5. Listen to initial playback, mute/unmute, mute-on-start, volume changes,
   controller settings/back, entering gameplay and returning to the title.
   Verify both missing-source and already-imported soundtrack cases.
6. Cook/package Windows and run the existing `Tools/verify-startup.ps1` with its
   disposable startup fixtures. The opt-in title screenshot probe is preserved.
   Confirm the cooked package contains the title textures/material and the local
   soundtrack when supplied.

Asset provenance and material/import details are in
[`ArtSource/Title/README.md`](../ArtSource/Title/README.md).

## Native input and save checks

Run `Tools/verify-archive.ps1` with the path to the packaged shipping executable, a new test profile, an existing disposable legacy survivor and `-Scenario tour`. It launches the game and plays the checked-in script through Unreal input. The tour records screenshots and a native text report. The fixture places the survivor beside vehicles and supplies a miner for coverage. It selects visible Canvas actions and sends controller confirmation through Slate. Directional navigation, stick movement, driving, flight, aiming and held-input transitions use engine input events. The script also exercises the controller disconnect and reconnect callbacks. Physical controller feel and the speaker mix need a hands-on pass.

For the transfer run, use another fresh profile and `-Scenario files`. Supply the named slot 02 created by the first run as `-NamedSave`. The verifier checks an old save byte for byte, confirms recovery of an unreadable slot, and exercises import, replacement, removal and restoration. Testing uses only the explicitly supplied disposable profile.

The private beta launcher source is in `Tools/Beta/ArchiveBeta.cpp`. Build it in a Windows x64 Visual Studio developer shell with a static C++17 runtime, the Windows subsystem and the ole32, shell32 and user32 libraries. Place the launcher next to the packaged `Windows` directory. Private audio and packaged beta binaries stay outside public source control.
