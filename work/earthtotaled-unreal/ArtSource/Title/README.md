# EARTHtotaled title assets

These two image files are the exact embedded source assets from the approved
`EARTHtotaled-World-Archive.html` prototype. They have not been redrawn or resized.
The native title uses Unreal Canvas and a material; it does not embed HTML.

| Source | Size | SHA-256 |
|---|---|---|
| `T_TitleWordmark.png` | RGBA, 1420 × 262 | `eb4cdd6813d1e37d0b049454acdefb190995b5c9f5dcde9ad45b0385ed671a0e` |
| `T_TitleEarthSurface.jpg` | RGB, 1440 × 720 | `fe3467c33c3fa82f175263a1ba7753c518e682f5808ff979ba9da8e4b148b5d6` |

The wordmark includes the approved stepped teal underline. Its source was the
original EARTHtotaled concept artwork generated for this project.

## Terrain attribution

The approved prototype identifies its terrain as recolored ETOPO1 shaded-relief
imagery distributed with Matplotlib Basemap (`basemap_data/etopo1.jpg`). The
prototype changed the land and seafloor palette to dry ochre and copper. This
repository carries that exact resulting texture, not new terrain measurements.

Underlying relief model: NOAA National Centers for Environmental Information,
ETOPO1 Global Relief Model. See the [NOAA ETOPO Global Relief Model page](https://www.ncei.noaa.gov/products/etopo-global-relief-model)
and the [ETOPO1 model documentation](https://doi.org/10.7289/V5C8276M).
The Basemap toolkit's [ETOPO documentation](https://matplotlib.org/basemap/stable/api/basemap_api.html#mpl_toolkits.basemap.Basemap.etopo)
describes its shaded-relief image display.

Texture coordinates are equirectangular: U=0 corresponds to -180° longitude,
U=0.5 to 0°, V=0 to the north pole and V=1 to the south pole. The map is a
stylized dry-Earth presentation; it is not a physical simulation of removing
water or ice. The shader's cyan cities, amber hives and battle glows are fictional
decorations copied in position from the approved prototype. They are not live
players, network traffic, actual save content, or real conflict reports.

## Import into Unreal

Compile the project's Editor target and open `EARTHtotaled.uproject`. In the
Unreal Python console, run:

```python
import runpy, unreal
from pathlib import Path
runpy.run_path(str(Path(unreal.Paths.project_dir()) / 'Tools' / 'import-title.py'))
```

The full project's content bootstrap also runs this importer when hooked by the
title-screen integration. Re-running the script refreshes only the title assets.
It does not alter world saves or gameplay materials.

Expected native assets:

- `/Game/EARTHtotaled/Title/T_TitleWordmark`
- `/Game/EARTHtotaled/Title/T_TitleEarthSurface`
- `/Game/EARTHtotaled/Title/M_TitleGlobe`
- Optional: `/Game/EARTHtotaled/Title/S_TitleOpening`

The importer fails when required art or shader source is absent, import creates
the wrong asset type, graph connections fail, an asset cannot save, or a present
WAV is invalid/truncated. A successful import writes `Saved/title-import.json`
and logs `ET_TITLE_ART_READY`. The report records source hashes and the exact
soundtrack status: `imported`, `retained`, or `missing`.

## Soundtrack kept private

The user's purchased soundtrack is intentionally excluded from public source
control. Supply a licensed, uncompressed 16-bit PCM WAV, mono or stereo, at:

```text
ArtSource/Private/S_TitleOpening.wav
```

Alternatively, set `EARTH_TITLE_MUSIC_WAV` to its absolute path before launching
Unreal. The environment variable takes precedence. The supplied recording is
imported as a looping `SoundWave` and retains its duration and samples; this
script does not generate substitute music or assert a seamless loop.

If the source file is absent, the importer logs a warning and leaves any existing
`S_TitleOpening` asset untouched. If no sound has ever been imported, native UI
must remain usable and display the unavailable soundtrack state. An existing,
invalid WAV fails preflight before any title asset is changed.

Keep both the raw source and its imported sound package out of public Git. For
the current repository layout, the root `.gitignore` entries are:

```gitignore
/work/earthtotaled-unreal/ArtSource/Private/
/work/earthtotaled-unreal/Content/EARTHtotaled/Title/S_TitleOpening.uasset
```

Those exclusions do not decide packaged-game distribution rights. Verify the
purchased track's license before a public release containing the recording.

## Runtime material interface

`M_TitleGlobe` is a **Surface**, **Unlit**, **Translucent** material for a square
Canvas quad, with depth testing disabled. UV (0,0) is the quad's top left. The
opaque sphere occupies a radius of 0.467 of the quad width; outside it is
transparent. Connect the native pin projection and hit testing to this same
radius and latitude/longitude convention.

| Parameter | Type | Meaning / initial value |
|---|---|---|
| `EarthTexture` | Texture object | The supplied equirectangular image |
| `CenterLongitude` | Scalar, degrees | Longitude facing the camera; initial -35 |
| `CenterLatitude` | Scalar, degrees | Latitude facing the camera; initial 10 |
| `AnimationTime` | Scalar, seconds | UI time advanced by the title screen; initial 0 |
| `AnimateConflict` | Scalar, 0–1 | Battle pulse intensity; 0 disables motion, initial 1 |

Create a dynamic material instance once, retain it, and update its four scalars.
Draw it on a square; a rectangular quad distorts the sphere. The material samples
the original map once and overlays a finite set of settlements and bounded,
low-frequency glows. No scene capture, world actor spawning, replication, physics,
WebBrowser module or frame-by-frame texture upload is required.

The native menu owns rotation, selection easing, reduce-motion behavior and pins.
Reduced motion should stop auto-rotation, snap selection, and set
`AnimateConflict=0`. `AnimationTime` is explicit so the menu can animate while the
single-player world is paused, and stop cleanly when the menu closes.

## Verification before release

1. Run the importer and check all asset paths plus `Saved/title-import.json`.
2. Check the Unreal log for shader compilation errors; a saved material graph
   alone does not establish a compiled shader or correct rendered output.
3. View the title with the camera centered at (longitude, latitude) = (-35,10),
   then at a saved location. The Americas are west/left of the Atlantic and Africa
   is east/right. Verify pin and surface motion stay aligned at ±180° longitude.
4. Verify the quad corners are transparent, the logo keeps its alpha, cities are
   cyan, hives are amber, and conflicts stop when reduced motion is enabled.
5. Listen to the imported music, its menu fade and end-to-start transition. Test
   mute/volume and confirm it stops when gameplay begins. Test missing-audio
   behavior on a clean import, then ensure a missing source does not erase a
   previously imported track.
6. Cook a Windows build and verify the three required title assets are present.

API references: [custom material expressions](https://dev.epicgames.com/documentation/en-us/unreal-engine/custom-material-expressions-in-unreal-engine),
[MaterialExpressionCustom](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/MaterialExpressionCustom),
[Texture2D](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/Texture2D),
and [EditorAssetSubsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/EditorAssetSubsystem).
