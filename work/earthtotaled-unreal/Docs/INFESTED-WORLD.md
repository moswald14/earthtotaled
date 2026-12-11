# The Infested World · private Windows beta

Extract the whole ZIP and open **Play The Infested World.exe** alongside its `Windows` folder. The launcher starts fullscreen and makes a private copy of your installed saves on first launch. For the new settlement layouts and earned-equipment start, create a world in an empty slot and choose **Explore freely**. The beta keeps its progress in `%LOCALAPPDATA%/EARTHtotaled-InfestedWorldBeta/Profile`.

A new survivor leaves Shelter 09 with the Drifter pistol. The shared freight service runs immediately. Clear the three Drained by the south gate to earn the local breaker reward. At a street lift, interact to go up. On the platform, the front call point shows the regular arrival time and confirms a summons. Jump across the yellow edge to board. The rear lift returns to street level. Track beds support pedestrians. Working crossings flash and ring; damaged crossings carry an out-of-service sign.

The Reclamation Bell draws the surviving Drained in its district. Kills made on the way to the bell count. The final defender's death reopens trade and plugs the city back into Rail Command. Shelter 09 is a sanctuary. Gun frames, including scoped rifles, can drop with independent weights in `Content/Data/expansion.json`. Hold aim and scroll to adjust the Longwatch or Ranger scope. Use the regular magazine reloads. Supertech salvage includes charged cells, components, armor fragments and ammo cassettes.

At any workbench, assemble a Borer for 4 scrap or a jet rig for 14 scrap. A charged cell lowers the jet price to 8 scrap. The Shelter survey also issues a Borer. Older survivors keep access. Survey Gallery contains three finite pockets. Their returns are 3, 4 and 5 bottled water. Drink sealed water with the existing hydration control.

Field bicycles can be found at station lifts, refuges and selected homesteads. Interact to mount or dismount. Move forward to pedal, steer with left or right, and hold sprint for a faster ride. Brake with backward input. Stamina recovers while coasting or pedalling normally. Each 500 metres of actual pedalling trains cycling, to rank 6. Running has a separate training distance. Parked bikes and trained skills stay in the slot.

In the World Archive, drag to rotate and use the mouse wheel or Xbox LT/RT to zoom. In New World, teal survey dots indicate low threat, amber contested, and rust severe. The selected location names the threat class. That class affects enemies. Natural resource placement follows its own geology. Open Pause, Music & sound, then Audio mixer for independent levels. Menu narration begins at zero.

## Intaglio geometry

The private development copy of Intaglio Studio 1.1.0 provides the reviewed adaptive cubic sampler. Run `node Tools/export-intaglio.cjs <Intaglio Studio directory>` to reproduce `ETIntaglioPaths.h`. The exporter verifies the source SHA-256 before invoking the vector API. Only two newly authored pen paths are exported. No personal Intaglio projects are inputs. Unreal builds physical trail and bridge surfaces from paired edges and extrudes the closed arch profile along accessible county workshops.

## Building and checking the private beta

Use the existing Unreal 5.8.4 project with its private opening soundtrack provisioned locally. Generate original props and sounds with `python Tools/make-infested.py` and run `Tools/import-infested.py` with Unreal's Python commandlet. Build Win64 Shipping with BuildCookRun, including cook, stage, pak, iostore and archive. Compile the existing native beta launcher with `ET_INFESTED_WORLD`. Its separate beta profile copies the normal saves at first launch.

`Tools/verify-infested.ps1` accepts an absolute game executable, a fresh disposable profile and one of four modes. Features checks the release mechanics. Track walks across the rail bed. Boundaries tests physical crossing gates, geothermal heat and bedrock. These three modes use isolated fixtures. Walk selects ordinary menu and movement actions and records real elapsed time, station arrivals, encounters and screenshots. Existing archive, mining, storyline, rail journey and performance checks remain available.
