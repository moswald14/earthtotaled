# The First Watershed

Private Windows beta **1.26.0** builds on World Archive in Unreal Engine 5.8.4.

## Play the region

Launch **Play First Watershed.exe** from the extracted folder. At the globe, choose an empty survivor slot, pick a location and name the world. The launcher keeps its own profile in `%LOCALAPPDATA%\EARTHtotaled-FirstWatershedBeta\Profile`. On first launch it copies existing survivor slots and their backups there.

After the crash, Mara receives her pistol. Follow the marker to the three Drained at Shelter 09's south gate. Use the breaker at the West Ring street lift with **E** or **Xbox X**. The train starts running, Nora gives Mara water and wrappers, and Kit's trail remains available from the journal. The pause menu controls story guidance.

The county road leaves the south side of Shelter 09. Follow it to Switchback Mill, Pale Sound Reservoir, Nine Gates Dam and Ferry Steps. The road rejoins the street network outside Cinder Quay. The map shows the road, old shorelines and the Survey Gallery. Cinder Quay is also the first stop on the West Ring. Resetting the breaker leaves the other campaign and vehicle quests available.

At the gallery, the survey plate gives a spoken hint. Carry the Borer into the adit, aim into the right wall of the first chamber and follow the water reading. Opening a sealed pocket gives bottles once. The roadster needs its normal early repair quest. The jetpack uses the existing jump, airborne jump and hold controls.

## Generation and persistence

`WatershedEdition` selects the regional terrain and track survey. New worlds use edition 1. An older save deserializes with edition 0 and retains its original landscape, track alignment, mine coordinates and elapsed campaign. To visit the generated watershed while keeping a legacy survivor, create a second world in an empty slot.

The generator samples a longitudinal valley profile every 12 metres. Seed and globe coordinates determine the valley bends, reservoir exposure and mountain relief. The profile connects headwater tributaries, a former upland lake, a reservoir, a spillway and an estuary. Sediment, terraces, the high-bank county road, compact mill and ferry towns and beached boats all reference that survey. The larger Cinder Quay district uses its established campaign and street layout.

The railway survey connects level station approaches, straight runs and curves around faction grounds. It limits grades to 12.5%, cuts hillsides where necessary and carries the line above built-up streets. Shops beside low platforms share one address across their doors, salvage and map pins. The trains, tracks, map and pier protection consult the same alignment. Each village retains an open bell court. A shelf logistics reservation leaves room for the later accelerator approach. The deep shelf beyond the gallery remains available for the later life-sample vault.

The Borer and square cutter share the existing volumetric terrain and save pipeline. Shale gives way to denser limestone and basalt. Fracture progress, depleted pockets, terrain cuts, the town watch and station repair persist in the survivor slot.

## Display and loading

**Pause → Display / graphics** offers Low, Balanced and Detailed presets, render resolution, view distance, shadows and a 30 FPS, 60 FPS or uncapped limit. The existing 480-line scene treatment and sharp HUD remain active. The initial collision area loads around the survivor. Surrounding tiles stream during travel. Distant faction structures and regional landmarks have lightweight, non-interactive representations.

Native Unreal loading postcards appear during map travel. They use the original wordmark, regional banks from the selected save's survey, the destination, a travel tip and actual stages. Tile and rail counts appear when a total is available.

## Reproduce the packaged route check

From PowerShell, run `Tools/verify-watershed.ps1` with the Shipping executable and a fresh disposable profile path. `-WorldSeed`, `-Latitude` and `-Longitude` select the test world. `-Route math` checks the seeded survey. `-Route clearance` sweeps a passenger-sized capsule over the actual streamed colliders on all four services. The default field route exercises the gate, walking, roadster, train, jetpack, Borer and save reload. Its `Saved` directory contains the test log, loading trace and six screenshot views. `Tools/verify-ringline.ps1` also boards at street level, rides the full West Ring and resumes a moving checkpoint.
