# VanaheimEngine Windows test instructions (v0.9.9 DX11 editor + Coldwatch prototype 01)

The Windows CI artifact is built from the commit recorded in BUILD-COMMIT.txt. A development artifact is not a promoted release candidate.

1. Extract the entire archive to a writable folder; do not move Vanir.exe outside the Vanir directory.
2. On Windows 10/11 with DX11 support and Microsoft Visual C++ 2015–2022 runtime matching **BUILD-ARCH.txt** (x64 or x86) installed, double-click Launch-Vanir.cmd.
3. In the scene viewport, hold right mouse button and use WASD and mouse to navigate the industrial lighting benchmark.
4. Open Lighting and diagnostics. Change sun intensity, ambient color, exposure and fog; toggle directional shadows. Compare the concrete and textured steel; HDR exposure is applied during the full-screen composite. Compare the scene and confirm the shadow pass status.
5. Check hierarchy, inspector, content browser, camera preview, scene save/open and normal editor exit. Report any freezes, visual artifacts, crashes or unexpected changes with screenshots, GPU/driver and BUILD-COMMIT.txt.

CI sets VANAHEIM_SMOKE=1 to request DX11 WARP, small window, 15 baseline frames and 60 editor interaction frames, nonzero indexed/shadow submissions, shadow status and a non-black scene-target BMP readback and independent opaque HDR geometry coverage. This is a startup/render/exit check, not a hardware performance or image fidelity test. The diagnostics window reports frame interval, delayed GPU render duration when available, indexed draws and shadow draws.
Do not enable that environment variable for normal play.

## VE-QOL-12 | Command palette

The existing Ctrl+P palette now keeps unavailable selection commands visible. Search for Duplicate with nothing selected and press Enter. The selection hint stays visible and nothing runs. Select a child and check Detach, then lock it and verify the unlock hint. Enter runs the first enabled match. Escape closes the palette.

Frames 69–75 and `smoke-qol12.txt` cover mixed-case filtering, a disabled Enter attempt, no matches and opening History. The smoke test feeds filter text directly and queues Enter through ImGui. Check typing, mouse selection, shortcut remapping and focus manually.

## VE-QOL-10 | Autosave and recovery

The v0.7.6 baseline already supports rotating snapshots and atomic scene writes. Accepting startup recovery now tries committed backups of the interrupted document newest first. The marker stores their slot numbers in order. A legacy single-slot marker identifies only that slot. For a damaged marker, use Recovery to choose a copy manually. A recovered scene remains unsaved. Review it and use Save As outside Recovery.

Run `g++ -std=c++17 tests/RecoveryChainTests.cpp -o recovery-test && ./recovery-test` to check the marker and rotation. In Windows diagnostics, check `smoke-interruption.txt` for the writer exiting between flush and replacement and `smoke-qol10.txt` for fallback, original byte equality and legacy loading. Frames 65–68 show two real snapshots and recovery after deliberately truncating the newest copy in the disposable editor. On a desktop, separately check timer behavior, declining the recovery prompt and Save As cancellation with a copy of a project.

## VE-QOL-11 | Keyboard shortcuts

Open Edit > Keyboard shortcuts, click a binding and press a letter, digit, Delete or F1–F12 with optional Ctrl and Shift. Esc cancels. F8 is reserved for the profiler. Assigning an occupied combination identifies its current command and leaves both bindings unchanged. Changes write immediately to the editor's Recovery/shortcuts file under the existing lock. Restore defaults resets the bindings. The instructions below assume defaults. Runtime input, mouse gestures and fly controls are independent of editor commands.

Frames 60–64 and `smoke-qol11.txt` cover an occupied Play key, assigning F6 to History, reloading settings from disk and actually opening History through the ImGui key queue. Run `g++ -std=c++17 tests/ShortcutMapTests.cpp -o shortcut-test && ./shortcut-test` for malformed files and conflict checks. Manually check keyboard layouts, text fields, file dialogs and relaunch.

## VE-QOL-04 | Navigation cube

Click a face for its orthographic view or right-click for the opposite face. Click the view name below the cube to return to the previous perspective. View also lists all six directions and Perspective. Select an object to orbit its bounds centre. Orthographic zoom is retained between faces. The cube controls the editor camera only.

Check frames 53–59 and `smoke-qol04.txt` for six directions, projection matrices, restored perspective pose, unchanged history and an independent active game camera. Check that orthographic skies have parallel rays without radial streaks and that perspective still shows the sky gradient. Check face hit areas and right-click behavior on a desktop.

## VE-QOL-02 | Advanced snapping

Enable Snap or hold Ctrl. Options > Move snap selects Grid, Surface or Vertex. Drag the Move centre handle to align the current pivot to the grid, a triangle hit or the closest corner of that triangle. For contact at the base, use a custom base pivot. Moving objects and descendants are excluded. Missing CPU triangle data gives no target. Axis and plane handles constrain grid snapping to the chosen world coordinates, or step along the local axes. Rotation snaps the drag angle. Move snap mode resets to Grid on launch.

Check frames 49–52 and `smoke-qol02.txt` for alignment on a scaled primitive, undo and redo. Test pointer placement and occlusion by hand as well.

## VE-QOL-01 | Transform spaces

Select a rotated object. W, E and R select Move, Rotate and Scale. X changes the space for all three. Check the badge, drag one axis, undo and redo. Move applies to unlocked selection roots. Rotation and scale use the primary selection. With a custom pivot, check that its world position stays fixed. A world-space stretch on an oblique axis can require shear. Vanir rejects unrepresentable matrices and suggests local or uniform scaling. Save and reopen the scene and check viewport preferences after a normal exit.

Frames 43–48 and `smoke-qol01.txt` cover the two spaces on a quarter-turned mesh, independent matrix expectations, retained selection, undo, redo and disk reload. Frame 11 continues to exercise handle hit tests. Physical mouse use remains a manual check.

## VE-QOL-09 | Grouped history

Open History and note the undo and redo counts. Create a primitive with a collider. Select two objects and add Spin, then paste or reset their transforms. Each command should use one revision. Delete the parent and child together. Undo should restore the hierarchy, mesh visibility and components without reviving the deleted selection. Redo should remove the branch again. Undo and make a different edit to discard redo. A no-op keeps redo. Geometry replacements are still outside the replayable history and mark the scene dirty.

Check `smoke-qol09.txt` and consecutive frames 38–42. The packaged editor checks nested commands, a stale drop target, parent and child identity, registered components, branching, external edits and format 3 reload. Human input and drag/drop acceptance remain separate.

## VE-UI-02 | Grouped editor

Use the arrows to fold hierarchy search, viewport transforms, camera controls and asset navigation. Inspector keeps Add component above the Transform and Physics and gameplay sections. Try Folder, Project and Favorites with an asset search. Path opens parent folders. Filter resets hidden filters. Toggle panels under Window, close normally and reopen. Check panel visibility, folded groups, asset tab, dock layout and previous viewport preferences. Reset layout or Ctrl+Shift+L restores the default groups and panels.

Inspect smoke-ui02 frames 24 through 26 for normal and compact groups. Check smoke-ui02.txt for a successful disk round trip. Run the independent preference tests with `g++ -std=c++17 tests/EditorLayoutTests.cpp -o layout-test && ./layout-test`.

## VE-UI-03 and VE-UI-04 | Component browser and native discovery

Select an unlocked object. In Inspector choose Add component. Search by category, name or stable key. Space-separated words narrow the results. Enter adds the first eligible match. Hover over a row to check how many selected objects qualify. Test a mixed selection, undo, redo, save and reopen. Character Behaviour moves along the parent Z axis only during Play.

To add a native component, copy VanaheimEngine/Custom/CharacterBehaviour.component.h to Identifier.component.h in that directory. Match the Custom::Identifier namespace to the filename and give the inline constexpr schema a unique permanent key. Keep property keys stable. Supply a concrete default-constructible Component and non-throwing property accessors. Use the same hooks and schema contract as the example. Regenerate the solution for new .cpp files. Build the engine and restart Vanir. Premake discovers opted-in headers at generation and before engine compilation. Only compiled native code is loaded. No arbitrary DLL loading or live patching is involved.

Duplicate types, duplicate keys and invalid field metadata fail compilation. Unknown or incompatible records must leave the open document intact. Inspect smoke-ui03 frames 17 through 20 for the catalog and filtered results, and smoke-ui04 frames 21 through 23 for attachment and the Inspector. The diagnostics check Enter, visibility, lock and duplicate handling, undo/redo, runtime movement, serialization and rejection of an invalid speed.

## VE-UI-01 Control help

Hover over Play, the title bar icons, hierarchy visibility and lock icons, viewport transforms, folder arrows and menu commands. Check the fade, accent border, brighter pressed state, delayed description and shortcut where available. Move off the control to dismiss the hint. With no selection, Duplicate should explain what is required. Empty Undo, Redo and folder history must stay disabled.

The editor WARP run feeds mouse positions to ImGui at its 960 by 540 smoke resolution. Inspect smoke-ui01.txt for actual hover hits and smoke-ui01-2.bmp, 3.bmp and 10 through 15 for disabled Duplicate, Play, the minimize control, Redo, pointer exit and the Add menu. Smoke mode removes the tooltip delay. Check normal timing and clicks separately.

## v0.9.9 Shadow submissions

Press F8 in the editor or standalone game. Each object may submit one draw per cascade. The skipped count covers static casters outside a light projection. Animated meshes and scatter groups remain eligible in both cascades. The CSV appends shadow_culled after present_status.

The x64 standalone WARP run renders simulation tick data twice. Frame 11 uses full material updates without shadow culling. Frame 12 uses depth-only matrix bindings and per-cascade culling. CI compares the resolved game images byte for byte via SHA256 and requires fewer shadow draws, total draws and submitted indices. See smoke-shadow-comparison.txt and smoke-v099-reference.bmp / smoke-v099-optimized.bmp. Consecutive smoke-v099-shadows-12.bmp through 16.bmp show the F8 overlay. It displays the previous completed frame.

For portable checks, compile tests/ShadowVisibilityTests.cpp and tests/FrameProfilerTests.cpp separately with C++17 and the VanaheimEngine include directory. On physical hardware, check offscreen casters, moving shadows, switching cameras and toggling shadows. Measure representative gameplay after warm-up with capture disabled. WARP timings include readbacks and cannot establish a hardware FPS gain.

## v0.9.8 Packed runtime assets

1. Extract coldwatch-windows-x64 into a clean folder. Confirm Coldwatch/Coldwatch.pak, Coldwatch/assets.json and Coldwatch/Coldwatch.exe are present. No loose Game or VanaheimEngine tree is required by the game. Keep both trees in the full editor package for Vanir.
2. Launch from another working directory. Check the lit station, animated Keeper and readable text. F8 displays the mounted pack name, file count and size. Check the offline WARP captures smoke-v098-pack-08.bmp through 10.bmp, smoke-pack.txt and smoke-pack-rejections.txt.
3. The distribution test removes the pack from a disposable copy, checks the missing file message, flips a payload byte, checks the damaged asset message, restores the exact staged pack and starts a fresh process. The runtime has no fallback to editor files.
4. For local builds run `python scripts/pack_coldwatch.py path/to/Coldwatch.pak --manifest path/to/assets.json` from the repository root with Python 3.9 or newer. Put the pack beside the built executable. The JSON is an inventory for inspection. The game reads the pack directly. Use `g++ -std=c++17 -IVanaheimEngine tests/AssetPackTests.cpp -o pack-test && ./pack-test path/to/Coldwatch.pak` for portable validation.
5. The current packer accepts the station's embedded-buffer glTF, Roboto Regular and the two self-contained FX11 sources. Add future dependencies explicitly in scripts/pack_coldwatch.py. CRC32 detects accidental damage. Distribution signing and Steam integration are separate release tasks.

## v0.9.7 Standalone Coldwatch

1. On x64, Launch-Coldwatch.cmd starts Coldwatch/Coldwatch.exe. The separate coldwatch-windows-x64 archive contains no editor. Extract to a path containing spaces, launch the executable from another working directory and check that Signal 07 loads directly. Check that no editor layout or recovery files appear.
2. Use Esc for pause, audio, restart and quit. Check Alt+Tab pause and F8 profiling. Complete both fuse objectives, restore the signal and replay with Enter. Verify input, output audio, window focus and GPU behaviour manually.
3. Vanir.exe --coldwatch remains the editor preview path on both architectures. The x86 launcher uses that path and Esc returns to editing. References to opening the editor from a mission below apply to this preview.
4. The Windows x64 WARP job launches a separate copy of the game with no Vanir directory. Check smoke-standalone.txt, 35 rows in smoke-runtime-profile.txt and consecutive captures smoke-v097-runtime-02.bmp through 07.bmp. The test advances movement, pauses, resumes and starts a fresh session.

## v0.9.6 Frame profiler

1. Open Performance and press F8. Check that the overlay also works during F5 Play and a direct Coldwatch launch. F8 toggles the read-only overlay without pausing gameplay. The panel retains the most recent 240 completed frames even when hidden. Clear history before recording a new scenario.
2. Watch mean, nearest-rank P95, peak and the count above the 60 FPS budget (16.67 ms). Times are wall-clock milliseconds on the CPU thread. Update includes input and fixed steps. Render includes frame setup, scene submissions and resolves. UI includes drawing and submission. Present includes the swap chain call. Fixed steps count engine iterations, independent of Play's internal ticks.
3. Choose Export CSV to replace frame-profile.csv in the working directory. Check chronological frame IDs, editor/play transitions, phase totals, draw calls, 64-bit index totals, shadows, culling and signed Present status. GPU queries resolve asynchronously against their original frame. Empty GPU cells indicate unavailable or outstanding results. Recheck the file after Clear history to ensure no older rows return on the next export.
4. In the runtime diagnostics, smoke-profile.txt is CSV for 15 editor smoke frames including Play on frame 8. Inspect smoke-v096-profile-12.bmp through smoke-v096-profile-15.bmp for consecutive views of the profiler over the rendered editor. The overlay displays the last completed frame. WARP, fixture work and image readbacks affect timings. Assess performance separately on a physical GPU.
5. Portable checks run from the repository root with `g++ -std=c++17 -IVanaheimEngine tests/FrameProfilerTests.cpp -o profiler-test && ./profiler-test`.

## v0.9.5 Signal Keeper behaviour

1. Launch Coldwatch and watch the Keeper turn and wave. The blue dot on the N map tracks the Keeper. In editor Play, the runtime inspector and session log show its current state and transitions.
2. Walk left of the central divider and hide behind it. The wave should end even within the detection radius. The Keeper faces a visible player in range from any direction. The default 6 m entry and 6.75 m exit distances prevent rapid switching near the boundary.
3. Walk to the signal desk. After losing sight the Keeper watches for 1.25 seconds, patrols around the divider, stops at the west post for 1.5 seconds and returns. Watch both footsteps and the map. The Keeper uses the safe mesh, never routes through the cable and waits if the destination is blocked. In editor Play, try moving a solid box onto the west post at X -1.72, Z 8. Restore the box and check that patrol resumes.
4. Approach again to interrupt patrol. P freezes movement, Step advances one tick in editor Play and R resets the Keeper to its start. Finish, replay and Stop. This friendly character has no collision body and cannot block objectives or deal damage.
5. The generated station adds a third stride clip to its copy of the rig. The source glTF, older two-clip saves and custom clip selections retain their existing animation behaviour. Use a fresh station for the AI test.
6. Check smoke-keeper.txt in the runtime diagnostics for the packaged Play test. Portable test command is `g++ -std=c++17 -IVanaheimEngine tests/KeeperTests.cpp -o keeper-test && ./keeper-test`. Confirm motion, sight lines and readability manually on hardware.

## v0.9.4 station navigation

A ring marks the next waypoint. Check the signed turn hint as you turn in place. The HUD keeps guiding around close corners until a capsule can safely reach the following waypoint. SAFE means the route avoids damage zones. RISK means the fallback path may cross them. Small maps retain the route colour and distance when the label does not fit.

The x64 standalone smoke run starts a new mission at frame 24. Frames `smoke-v094-route-24.bmp` through `smoke-v094-route-35.bmp` show the west cable detour, first pickup and new route to the east fuse. These are consecutive rendered frames with multiple normal controller ticks per movement frame. Check `smoke-route.txt` for positions, distance, target change and health. The editor still tests the complete mission on both architectures.

1. Launch Coldwatch from the extracted Windows package. N hides or shows the north-up station map. The white arrow shows your position and facing. Gold marks the objective and red shows damage zones. Follow the mint line and the next waypoint hint. The map distance follows the entire route to a reachable stopping point. Aim at the object and press F when prompted.
2. Walk toward the west fuse. The route should go around the cable. If you enter the red zone, an orange route can cross hazards until you reach safe ground. R resets movement and recalculates the path. Back away from a wall if the controller is inside the extra 4 cm navigation margin.
3. Collect the fuses in either order. The route should update to the remaining fuse, the signal desk, then evacuation. The gate blocks the mesh until raised. No route means the query has no usable path. Pause, resume, finish and replay. Check that the gate and pickups reset.
4. In editor Play, enable Navigation cells with the map visible. Pause and move a station obstacle using the runtime inspector. Check that cell boundaries and guidance refresh. Stop should discard runtime changes. The station uses one flat, unrotated Platform 07 box and static box obstacles. The mesh accounts for the player capsule and uses conservative bounds for rotated obstacles. It does not cover stairs, stacked floors or moving crowds.
5. The packaged smoke test also follows a second route through the actual mission using controller input, aim and interaction. Check smoke-navigation.txt for successful extraction at full health. Portable checks run with `g++ -std=c++17 tests/NavigationTests.cpp -o nav-tests && ./nav-tests`. Verify map readability, controls and hardware rendering separately on a Windows desktop.

## v0.9.3 spatial audio

Press F7 in standalone Coldwatch to inspect the cable and heater stereo gains. The numbers show the linear mix after Effects and Mute. The mirrored bars use a square-root scale for quiet sources. The panel hides while paused. Change Effects or Mute during pause and confirm that the new mix applies immediately on resume.

The x64 DX11 WARP run records a stationary half-turn in consecutive frames `smoke-v093-stereo-17.bmp` through `smoke-v093-stereo-23.bmp`. Compare the displayed gains with `smoke-stereo.txt`. The two sources must trade sides. The packaged editor on both architectures also checks mixer changes before the first resumed tick. Output remains offline in smoke mode. Audible playback still needs a device.

1. Launch Coldwatch from the extracted Windows package. Use stereo headphones at low volume. In Audio, lower Music and Ambience separately. Check that the electrical crackle is left of spawn and the heater hum is on the right. Turn 180 degrees to swap sides. Walk closer to each source and then to the exit to check attenuation.
2. Collect both fuses. Each plays a different chime once. The locked desk should stay quiet. Opening the gate produces a short mechanical sound at the gate. Check that Effects changes these cues independently of wind and music.
3. Check Mute, P to pause and resume, completion, replay and Esc. In editor Play, Step while paused should stay silent. There should be no overlapping sound after replay or audio after Stop. Mixer settings last for one Play session.
4. Start without a working output device. Audio offline should allow normal gameplay. Restore the device and restart Play. The native Windows XAudio2 output uses a stereo mix with 3D distance and listener yaw. This is not HRTF or occlusion. The station binds to named physics objects (Faulted cable, Heater, West fuse, East fuse and Track gate) when Play starts.
5. The station smoke test runs offline, verifies generated PCM, source direction, cutoffs, pause and cue counts, and writes smoke-audio.txt. Run the separate portable checks with `g++ -std=c++17 tests/SpatialAudioTests.cpp -o audio-tests && ./audio-tests`. Neither check establishes audible output or physical GPU acceptance.

## v0.9.2 animation controllers

1. Launch Coldwatch. The Signal Keeper starts within range and waves. Walk toward the signal desk, look back and check the change to Platform watch. Return or press R to trigger the wave again. This visual reaction does not change the mission or physics.
2. In the station editor, select Signal Keeper and expand Skeletal animation. Clip is the base pose. Nearby clip selects an optional response. The default 6 m entry radius has a 6.75 m exit distance to avoid rapid switching. Crossfade blends local joint positions, rotations and scales over 0.35 seconds. Reverse direction during the transition to test smooth recovery.
3. In regular F5 Play, check the event log for state changes and one marker per active wave at 25% of its duration. Pause freezes both clips and the transition. Step advances one tick. A disabled loop holds the final pose. Speed 0 freezes playback. The response restarts after fully returning to the base clip.
4. Save, reopen, undo and redo changes. For a single clip choose Off under Nearby clip. Older v0.9.1 scenes default to Off. The controller measures 3D distance from the player or the free camera when no player exists. It uses two clips per mesh and one configurable marker on the response clip.
5. The packaged controller test checks the mission snapshot, first blended step, freeze, full wave, marker, return at the desk and re-entry after reset. Check smoke-controller.txt in the diagnostic archive. The portable tests also check interruption, threshold hysteresis, loop seams and invalid settings.

## v0.9.1 skeletal animation

1. Run Launch-Coldwatch.cmd and watch the orange Signal Keeper on the right of the central divider. The three-second wave should repeat smoothly while nearby. Check the moving arm and its shadow as you walk past. This character is decorative and has no collision or dialogue.
2. Pause with P and check that motion stops. Resume and finish the mission. Press Esc to edit the station. Select Signal Keeper in the hierarchy. The Skeletal animation inspector lets you select a clip, scrub its Start pose, set speed from 0 to 4 and choose whether to loop. Zero speed holds the starting pose. With Loop clip off playback holds its last frame.
3. Try a start of 0.75 seconds, speed 0.5 and Loop clip off. Check undo and redo. Save a copy, reopen and press F5. Check Pause, Step, Resume and Stop. The editable pose and playback settings must survive. Snapshots include the bind mesh, hierarchy, weights and animation keys.
4. To try your own model, place a trusted .gltf or .glb under Game/Assets. Use the existing asset importer and scale the resulting object in the editor. Each skinned primitive supports up to 100,000 vertices, four influences per vertex, 128 parent-first nodes after importing ancestors, 32 clips and 100,000 keys combined. Use TRS nodes with positive scale, affine inverse binds, JOINTS_0 and WEIGHTS_0, LINEAR or STEP translation, quaternion rotation and scale channels. Keep prefab scale at 1. Sparse animation data, cubic splines and morph targets remain unsupported.
5. The CPU samples the pose and deforms vertices once per changed rendered pose. Color and shadow passes share a dynamic DX11 buffer. Check frame time on hardware before using crowds. The packaged editor test writes smoke-skeleton.txt with the snapshot, pause, single-step and pose upload results. The portable tests exercise the actual glTF and invalid data.

## v0.9.0 lighting and materials

- In the yard, switch the Lit menu to Sun visibility. Inspect lit surfaces and cast shadows, then use Shadow cascades to check the green near and orange far regions. Move the camera across their transition. Black on geometry indicates no coverage. Return to Lit to judge the result.
- In the Environment controls, adjust Toward sun, Sky fill and Sky reflections separately. A directional light component overrides the scene sun. Under Shadow settings, try Softness at 0 and 1.5, inspect contact edges, then check Center, Radius and Depth bias. Save a copy, reopen it, and compare. Older scenes receive the new defaults.
- In Signal 07, check snow grain, painted substations, steel reflections and colored spill at the red fault and green heater. Press Esc to inspect the materials and lighting in the editor.
- Packaged WARP checks custom lighting values, rejected out-of-range values and legacy settings. Frames 13 and 14 individually disable diffuse sky fill and filter spacing. Each must change the yard capture. Frame 15 restores both controls and must match frame 5 exactly.

## Coldwatch prototype 01 — Signal 07

Extract the entire ZIP into a writable folder. Run **Launch-Coldwatch.cmd** to start the mission directly in Vanir Play. **Launch-Vanir.cmd** still opens the industrial yard. Both use the same Windows executable and runtime requirements above.

1. Restore the signal so the evacuation train can leave. Hover over the game view. Use WASD to move, hold right mouse to look or use Q/E to turn. Shift sprints and Space jumps. P pauses. The objective hint gives horizontal direction and distance, without routing around obstacles.
2. Recover both glowing cyan fuses with F, one from each substation. Either order works. Cross the blue line to save a checkpoint. The west cable deals 20 damage each second. Jump or circle around it. The green east heater restores 20 HP every half second.
3. Return around the central divider. Use F on the amber signal desk left of the gate marked 07. The gate stays locked until both fuses are secured. Reach the lit evacuation platform beyond the gate.
4. Death preserves fuses. R returns to the start with full health and clears your checkpoint. Enter after extraction starts a fresh mission. Esc opens the editable station in Vanir. F5 there uses the regular editor Play controls. Changes to a saved copy do not overwrite the built-in station.
5. Check on a physical GPU for readable prompts, movement, pause, replay and exiting to edit. Scenery beyond the platform is decorative. This is a short gameplay prototype with no saved campaign or Steam integration.

CI drives the mission using input commands, checks the early lock and extraction, then starts a second packaged process with --coldwatch for a DX11 WARP frame capture. See smoke-station.txt, smoke-station.bmp and smoke-launch.bmp. The portable tests/StationTests.cpp also exercises both pickup orders and validates generated mesh indices.

## v0.8.5 relay run

1. In a scene without an enabled player, move the camera into open space. Choose **Hierarchy → + → Relay run**. The deck spans 7 × 21 m and extends along world +Z. Save and reopen to check the setup. Press **F5** and hover over the viewport. The objective display shows the next target and its horizontal direction and distance. Show colliders starts off in objective scenes.
2. Aim at the cyan Cell A directly ahead and press **F**. Strafe right of its plinth with D, then walk forward with W. Blue saves your position. The red conduit deals 25 HP each second, so keep moving. Stand on it for a death test. The checkpoint restores your health and keeps secured cells.
3. On the right, step onto the green repair pad and use **F** on Cell B. Approach the amber console left of the orange gate. Aim with right mouse and press **F**. Walk through the gate onto the white exit pad. Verify that the result shows both items, elapsed simulation time and deaths. The clock stops at the finish. **Esc**, then **F5**, starts over. **R** resets the player and checkpoint only.
4. Try skipping a cell. The console stays locked. Either cell may be collected first. The object list, designer settings, gate and pickups must return unchanged after Stop.

### Authoring an objective

Add one Interaction set to **Finish zone** on a static trigger that detects the player. Set a positive channel. Give one or more Pickup interactions the same channel. All matching pickups are required. Other channels do not count. To gate the exit, use doors and a button, switch or pressure plate on the same channel. All linked doors must be open to finish. Channels only acquire these requirements in scenes with a matching Finish zone. Keep all required pickups and controls accessible from outside the gate.

The Windows test in smoke-relay.txt drives the Play copy by movement and use commands. It checks a death, retained progress, healing, completion, elapsed time freeze and clean replay. Tests in tests/ObjectiveTests.cpp cover invalid setup, early exits, unrelated items and door locks. Use the same build command as for InteractionTests.cpp.

## v0.8.4 player health and effect zones

1. Move the editor camera to open space in a scene with no active player. Use **Hierarchy → + → Recovery course**. The course extends 12.5 m along world +Z. Save and reopen to check the component values. Press F5 and hover the viewport. Turn off Show colliders for a clearer view.
2. Walk forward with W. Blue saves a checkpoint while grounded. Orange removes 25 HP on entry and every second. Stand still and use P to pause. Only a deliberate F10 step should advance a paused timer.
3. Walk on green to regain 25 HP every half second, up to 100. Red deals 100 damage. Release W and check the return to blue with full health. Falling 20 m below the active spawn also returns you there. R clears the checkpoint and restores health at the original start. Esc and F5 start a fresh run, including the death count.
4. To build your own course, add **Player health** to the enabled Player controller. Add **Effect zone** to each static Physics body with Trigger enabled. Use filters that admit the player (category bit 1). Choose Damage, Heal or Checkpoint. Set Repeat to 0 for one pulse per entry, or use a positive interval rounded to a physics tick. Keep spawn locations clear of obstacles.
5. Checkpoints store the grounded player position and facing on activation. A simultaneous damage overlap blocks saving. A lethal hit takes priority over healing. Health and checkpoints last for one Play run. Existing scenes without these components keep their previous behavior.

Windows CI walks the generated course, checks component restoration and runs Play twice. See smoke-health.txt. The portable tests/HealthTests.cpp covers reversed body order, overlap priority, timers, falls and resets with the pinned physics solver.

## v0.8.3 interaction bay

1. In a scene without an enabled player, choose **Hierarchy → + → Interaction bay** and press F5. The bay uses the current camera location and faces +Z. Use open space. Toggle **Show colliders** off to see the surfaces clearly.
2. Hover the viewport. Aim the center dot at the green button. Press **F** once to raise the orange gate. Strafe right to try the yellow switch. It toggles the gate. Stand clear of the doorway when closing it.
3. Walk toward the open gate and aim at the green power cell on the stand. Press F to collect it. The item count increases once. Stop with Esc and restart to restore the gate and item.
4. To author an interaction, add a Physics body and an Interaction component. Use one Player controller per scene. A ray from the camera finds the nearest solid collider within the object's reach. Solid walls block use. Meshes without colliders do not. Triggers are ignored by aiming.
5. A door needs a static root body. Channel 0 allows direct use while the door remains in reach. Use matching positive channel numbers for remote controls and doors. A button opens the group, a switch toggles it, and a pressure plate opens it on player entry. Enable Trigger only for the plate. A pickup removes the object for this Play session. Use a single object without children for a pickup.
6. Doors move instantly along world Y. The solver checks the swept bounds against dynamic bodies before moving a group. Leave space above the gate. There is no animation, persistent inventory or save-game state yet.

CI checks the generated meshes, prompt, range, occlusion, pause, button, switch, pickup and restart in smoke-interaction.txt. The portable tests/InteractionTests.cpp also covers pressure plates and blocked closing. Compile it with Interactions.cpp and PhysicsWorld.cpp plus the pinned solver.

## v0.8.2a floor collision

The default yard now includes a solid static box on **Rail bed**. The box follows the 280 × 260 m slab centered at (0, −0.26, 32). Its top is at −0.01 m. The smaller rails, sleepers and decorative objects are still visual geometry.

1. For an older save, select **Rail bed** in Hierarchy, click **Make solid floor** in Inspector, then save a copy. Existing saves keep their original colliders until edited. This action replaces the selected object's body with a solid static box and resets material and filters. Ctrl+Z reverses it.
2. Select another mesh and use **Fit box to mesh** to match its local bounds while preserving body settings. Enable Dynamic and Gravity for a falling object. Start fully above the floor, away from edges. Press F5 and check it comes to rest. Verify the scene again after saving and reopening.
3. Check the selected collider outline in Edit and use **Show colliders** in Play. Blue means static, green dynamic, amber trigger and white runtime selection. Center X/Y/Z are local coordinates. Transform scale applies once to both the center offset and dimensions.
4. For a flat horizontal plane, **Make solid floor** extends the box downward to at least 0.25 local units, keeping the top at the mesh's highest point. A single fitted box fills holes and gaps. Use separate boxes for complex levels. Physics still uses discrete steps, so extremely fast objects may tunnel.
5. The Inspector flags visual-only meshes, triggers, disabled bodies and empty masks. The Play warning reports the absence of any solid static body. It cannot guarantee that a given object is above a compatible collider.

Check smoke-floor.txt for a probe dropped on the reloaded yard and a second drop on a rotated, scaled platform with an offset pivot. The standalone tests/FloorTests.cpp runs with the same compiler command as PhysicsWorldTests.cpp below, changing the test filename.

## v0.8.2 first-person movement

1. Choose **Hierarchy → + → Player movement course** in an open area or empty scene. Press Play. The course is built from collider outlines, so keep **Show colliders** enabled. The camera starts facing +Z.
2. Hover the viewport. Move with WASD, sprint with Shift, turn with Q/E or drag the right mouse button to look. Press Space to jump, P to pause, F10 to step, R to reset and Esc to stop. Scenes without a player keep free camera controls and Space to pause.
3. Walk through the first amber gate. Check the trigger log and try to walk through the tall blue wall. Sidestep around it, jump over the low hurdle and cross the finish gate. Watch the inspector for speed and grounded state. Falling 20 units below spawn resets the player.
4. Stop and edit **Player start → Player controller**. Try a different speed, sprint multiplier or jump speed. Save, reopen and check the values. Undo the course creation in one action before making other edits.
5. For a custom level, add **Player controller** to one empty root with unit scale, yaw only and no enabled Spin or Physics body. Place its center about one unit above a static floor collider. The controller supplies an upright capsule 1.8 units tall with a radius of 0.35. Only authored colliders block movement. The camera follows at 0.72 units above the capsule center.

The motor runs at 60 Hz. It uses contact normals for ground support and allows horizontal air steering. There is no automatic stair stepping, crouching or continuous collision detection. See smoke-player.txt in CI diagnostics for the simulated Play test. Check real keyboard and mouse focus, the overlay and hardware rendering separately.

## v0.8.1 physics in Play

1. Aim the scene camera into open space. Choose **Hierarchy → + → Physics drop test**. This inserts four editable objects ten units ahead. They have no meshes. Press Play to see their outlines.
2. Watch the green sphere and capsule pass through the amber trigger and settle on the blue floor. Check the log for trigger entry, exit and contact. Select an object in the runtime inspector to see its ID, velocity and white outline.
3. Press Space to pause. Drag the sphere’s position upward in the inspector. F10 advances one 60 Hz tick. Resume and check that it lands again. Toggle **Show colliders** to hide the outlines. The overlay displays the first 64 bodies.
4. Esc stops Play. Confirm the editor still has the original heights. Undo removes the group. Redo, save a copy, reopen and repeat Play to check persistence.
5. For your own meshes use **Inspector → Add component → Physics body**. Default bodies are static. Enable Dynamic for falling objects. Use a scene root with Spin disabled for dynamic bodies. A trigger reports overlaps without pushing the other body. Both category and mask must permit a collision. Category 2 with mask 1 interacts with category 1 if that body's mask includes 2. A zero mask disables contacts.
6. Shapes default to the object origin and support a local center offset. Box values are half extents. A sphere uses the largest scale axis. A capsule uses the largest horizontal scale for radius and local Y for cylinder height, excluding the two caps. Use positive scale without shear. Stop Play before changing shapes, scale or filters. This milestone uses discrete primitive collision. Fast bodies can tunnel through thin geometry. Mesh colliders, character movement and continuous collision remain open.

The engine wraps [ReactPhysics3D v0.10.2](https://github.com/DanielChappuis/reactphysics3d/tree/cd958bbc0c6e84a869388cba6613f10cc645b3cb) behind PhysicsWorld.h. It builds from source for both architectures, supplies the three primitive shapes, overlap and contact callbacks, and filtered ray queries. Fetch-Physics.ps1 generates a separate MSVC-compatible logger header with explicit standard includes and a byte conversion. The pinned checkout stays intact. The bundled PhysX binaries target Win32. ReactPhysics3D-LICENSE.txt travels with each packaged editor. Existing scenes stay on format 3 with optional versioned physics records. Use the new editor to open scenes with those records.

Windows CI checks the drop in a runtime snapshot, including pause, step, filtered queries, rejection of a parented dynamic body and cleanup. Read smoke-physics.txt in runtime diagnostics. For an independent C++17 check from the repository root with GCC and the pinned dependency present, run

```sh
g++ -std=c++17 -I.deps/reactphysics3d/include tests/PhysicsWorldTests.cpp VanaheimEngine/PhysicsWorld.cpp $(find .deps/reactphysics3d/src -name '*.cpp') -o .deps/physics-tests
.deps/physics-tests
```

## Building x64 and Win32

Use Visual Studio 2022 with Desktop development with C++, a Windows 10/11 SDK, CMake 3.20+ and Git. From the repository root in PowerShell:

```powershell
./scripts/Build-Graphics.ps1
./scripts/Fetch-Physics.ps1
./Libs/Premake/premake5.exe vs2022
```

Open VanaheimEngine.sln and choose x64 Release or Debug. The script builds the pinned Microsoft FX11 and DirectXTex sources under .deps. Win32 uses bundled graphics binaries and skips Build-Graphics.ps1. Both architectures require Fetch-Physics.ps1. Visual Leak Detector and the legacy DX_Error binary are Win32 Debug only. The vendored x86 PhysX and FMOD binaries are not linked. Debug requires the development tools and DX11 debug layer.

Each clean CI job checks its PE machine type before packaging the Release editor. Run the tests above on a physical GPU with the x64 package. Use copies of your existing projects. Load a Win32 scene with a mesh cache, save under a new name, reopen on both architectures and compare the mesh, materials, transforms and rendering. Repeat Play/Stop and check keyboard focus, window close, DPI and GPU memory. Record both BUILD files, GPU and driver with the result. Keep the prior Win32 package available until these checks pass. This is the editor build. Standalone game distribution remains a later milestone.

## v0.8.0 — Play in Editor

1. Select a mesh, add Spin and set its speed. Leave the change unsaved. Click **Play** or press **F5**. The runtime starts from the current editor view. Startup takes a snapshot in memory and can pause briefly for large scenes.
2. Hover over the game image. Use **WASD** to fly and **Q/E** to turn. Pick a mesh or choose an object in the runtime inspector. Drag its position or change Spin. The session log shows the current tick at each action.
3. **Space** pauses or resumes. **F10** while paused advances a single 1/60 second tick. Check that the tick count, Spin and water animation otherwise stay still. **Esc** stops play. Verify the original transform, selection, viewport camera, unsaved marker and Undo/Redo.
4. Close the window while playing with unsaved edits. Play ends before the save prompt. Cancel returns to the authored scene. The runtime has no file commands. Editing, imports and autosaving resume after Stop.
5. Check smoke-play.txt for ten small sessions, rejected startup, close cleanup, input, edit history and a full-scene render on frame 8. Compare smoke-play.bmp with the restored scene. Live-object counts do not measure graphics-driver allocations. Repeat on a physical GPU with the debug allocator.

Play uses scene format 3, including its 128 MiB limit. It needs memory for a second scene and separate mesh resources in the editor process. A missing asset or invalid snapshot cancels startup. This version supports Spin, camera controls and optional physics bodies.

## Vanir v0.7.9

- Keep Recovery with the project. Back up your project before upgrading. The first writable scan backs up a legacy index as asset-index.txt.v1. New scene and prefab saves pair a project ID and local number with a readable path. Old path-only files use redirects until resaved. Save a copy before reusing a legacy path.
- Use Move or rename inside the editor. Moves journal both the index and redirects. A restart rolls an unfinished move back if exactly one endpoint exists. If both or neither exist, preserve Recovery and repair the conflict manually.
- Choose Filter > Find missing assets > Restore to copy a matching file into a missing slot. Its folder must exist. Reload the affected scene. The source keeps its own ID.
- Verify two scenes with a shared texture, a same-named unrelated file and a moved prefab source. Inspect smoke-asset-identity.txt and smoke-asset-move.txt. These tests run only in the disposable Windows package.

## v0.7.8 — Registered components

1. Open a copy of a format 3 scene. Select a mesh, then choose **Add component > Spin**. A second Spin on the same object is blocked. Set Degrees / second to -90. Right-click a value to restore its default. Spin only advances on runtime updates.
2. Select two matching objects, lock one, and edit from the unlocked one. Copy and paste values, toggle Enabled, remove the component and undo/redo. The hierarchy component filter includes Spin.
3. Save a copy, reload and duplicate the branch. Values must survive and both instances must remain independent. Camera projection controls and local light values use validated bindings. The original lens and light file keys remain unchanged.
4. Check `smoke-components.txt` for current results. The packaged test checks rejected edits, duplicate registration, lifetime balance, undo/redo, copies, camera and light values, a real scene round trip, rejected future schemas and isolated spin updates.

### Adding a registered behaviour

Define a native Component and a `Components::Schema<T,N>` in ComponentRegistry.h. Give each property a stable key, type (toggle or scalar), bounds, reset value, getter and setter. Register the schema in `Components::Visit`. The Inspector, hierarchy filter, history, branch copy and scene I/O visit the same schema. Keep instance state in the registered fields. Constructors supply defaults for missing optional properties. A new component needs a transform and owns no editor state. RuntimeUpdate runs separately from authoring updates.

The optional format 3 Components map stores a version per registered type. Unknown types, duplicate properties, invalid numbers and unsupported versions reject the candidate scene. Older builds may discard new records when saving. Keep original scenes.

## Shared v0.7.6 and v0.7.7 verification

### v0.7.6 — Mesh visibility

- In a copy of the benchmark, parent Barrier 1 to Track. Disable **Render mesh** on the child. Duplicate Track and reopen a saved copy. Both children should stay off, with their parents still on. Check colour and shadows, then try hiding the parent and isolating the selection. Neither should edit the mesh checkbox.
- The smoke test checks the disabled child after duplication, an older clipboard entry without renderer data and a real format 3 scene reload. It restores the original child before the existing final image comparison. Look for `meshVisibilityRoundTrip=1` in `smoke-roundtrip.txt` and a passing `smoke-visibility.txt`.

### v0.7.7 — Editor workflow

- Select an enabled and a disabled mesh, then add a locked mesh. The dash shows that the editable values differ. Click once to enable both editable meshes. Undo restores their individual values. Redo reapplies them. The locked mesh must stay unchanged, even if selected last.
- In Viewport, change Snap, local axes (X), move, rotation and scale steps, and View > Fly speed. Rearrange the docked panels. Close normally and relaunch in the same writable directory. Confirm the settings and layout return. Options > Reset snapping and axes restores the gizmo defaults.
- The optional `viewport1` record follows the existing recovery preferences. Older files use defaults. `smoke-viewport.txt` records a round trip in the isolated smoke directory. Manual desktop docking, relaunch and physical GPU checks are separate from CI.

## Editor workflows in v0.7.5

| Action | Controls |
| --- | --- |
| Find a command | Ctrl+P opens the palette. Type part of a name. Enter runs the first enabled match. Escape closes it. |
| Focus the workspace | F11 toggles a maximized viewport. I isolates the selected objects and their descendants. Press I again to show everything. Isolation does not change saved visibility. |
| Move in local space | X toggles local and world move axes while the viewport is active. The pointer label identifies the object under the cursor. |
| Reparent several objects | Ctrl-click rows to select them, then release Ctrl and drag one selected row onto the parent. Selected descendants move with their selected ancestors. Drop on Scene root to detach. |
| Reorder siblings | Hold Ctrl at drop time to insert before the target in its group. Undo restores the previous order and parents. |
| Organize the hierarchy | Use the T filter beside search. Right-click a root, open Folder and type Industrial/Props to create nested groups. Lock branch applies to descendants. |
| Personalize the editor | Choose an accent under Recovery. Reset layout restores the default docking arrangement. |
| Edit several components | Add component lists camera and light types. Unlocked matching objects receive edits together. Filter scalar fields in Properties. Right-click a value to reset. Copy and paste surface values, light settings or a camera lens. |
| Browse assets | Use the back and forward arrows, Up, Project search and Filter. A right-click opens favorites and Details and references. Apply a collection name or show matching assets. |

### Component and asset limits

- Rotate a spot or directional light to aim along its local forward axis. The first enabled visible directional light replaces the scene sun for the frame. The eight local light slots include the scene lights. Object lights fill remaining slots in scene order. Disable unused lights before adding more. Each object supports one light and one camera.
- Local project IDs, favorites and one collection per file are written to Recovery/asset-index.txt. Use Move or rename inside the editor to preserve identity. Explorer renames may create new identities. Keep the Recovery folder with the matching project. Concurrent editing of a project is discouraged.
- The references panel checks live models, imports, scene and prefab fields under Assets. External mesh manifests use conservative filename matches. External scenes, encoded URIs and dependencies outside the project can be missed. The search stops at 32 MiB. A file with known matches or an incomplete scan stays in place. Move to trash archives eligible files under Recovery/Trash. Restore by moving the file back and removing the timestamp prefix.
- Existing format 3 scenes load with optional object light and camera preview fields. Older editor versions can discard new fields on save. Keep originals.

### Validation and handover

- Windows CI exercises 2,048 objects at depth 16, bulk parenting and ordering, isolation, replay, history pruning and object counts before and after teardown. See smoke-stress.txt and smoke-lifetimes.txt. Timings depend on the runner.
- The isolated autosave fixture advances the deadline and denies replacement of a backup. A second process exits immediately after flushing a temporary file. The editor must reopen the previous generation. Further diagnostics cover legacy data, asset lookup, catalog persistence, component history and the full rendered scene round trip.
- Prioritize desktop soak tests, physical GPU and per-monitor DPI coverage, reference tracking for external manifests and profiling retained mesh resources. Retain the verified v0.8.0 Win32 package until x64 desktop acceptance.

## Scene editing

Extract the complete package before launching. Preserve your Recovery directory when updating a portable installation. Work on a copy of existing scenes until you have checked your assets.

| Action | How to use it |
| --- | --- |
| New, Open, Save | Ctrl+N, Ctrl+O, Ctrl+S. File > Save As writes a separate copy. Save * indicates unsaved changes. |
| Undo and redo | Ctrl+Z and Ctrl+Y work across selections. Click a revision in History to return to it. Editing there discards later revisions. Set the limit from 4 to 256 edits. |
| Copy a branch | Ctrl+C on the active object, then Ctrl+V. Pasting creates a new root with fresh IDs. Ctrl+D duplicates in place. Delete removes selected branches. |
| Adjust a pivot | Open the transform ... menu in Inspector. Set a local custom pivot and rotate or scale with the viewport gizmo. Alt-drag a move handle to duplicate. Alt-drag away from a handle to orbit. |
| Align the view | Click a cube face to align the view. Right-click for its opposite. |
| Inspect an object | Pin keeps its properties visible as selection changes. Add component filters cameras and lights. The Surface sphere approximates material response. |
| Organize assets | Hover for a larger preview. Right-click a supported asset and use Move or rename. Enter a path under Assets with the same extension in an existing folder. |

### Saving and recovery

- Recovery controls automatic snapshots (15–1800 seconds, 2–12 rotating slots). Defaults are 120 seconds and five slots. Edits are checked after a drag. Use Save snapshot now before risky edits. Backups and preferences live in the Recovery folder next to Vanir.exe.
- On startup accept the unclosed snapshot prompt or choose a backup manually under Recovery. A restored document is unsaved. Review it and use Save As. Cancel at the unsaved changes prompt to stay in the current scene. A second editor using the same directory cannot write snapshots.
- Try a missing mesh or texture on a copy. Choose an appropriate replacement on open and save the repaired document. Check that rejecting a corrupt file leaves the active scene intact.
- Undo covers object lifetime, hierarchy, transforms, folders, visibility, locks, supported component and material properties and lighting. Generated geometry, source reloads and filesystem edits are outside history. Keep external model manifests and their dependencies together. Move redirects are stored locally in Recovery/asset-links.txt. Save affected scenes before transferring them.
- Windows smoke automation checks command replay, branch copying, asset moves, a two-slot recovery rotation, malformed data, pre-ID loading, picking, gizmos and scene image equality. The recovery probe exercises the snapshot writer and loader directly. Separately test wall-clock autosave, interruption of a full desktop session, the startup dialog, close cancellation, multi-monitor scaling and GPU drivers on a Windows desktop.

## Vanir editor v0.7.5

- Drag an object row onto a parent. Drop it on Scene root to detach. Children follow parent transforms. Cycles, singular parent transforms and reparenting that requires shear are rejected. Delete removes a whole unlocked branch. Detach children first to keep them in the scene. Previously saved scenes without ObjectId load as roots. Keep a backup before saving in this version.
- Shift-drag a box in the viewport to select visible objects. Ctrl-click additional objects. Shift-click also toggles a row. The eye hides the branch and the padlock protects local edits. F2 renames the active object. Right-click a root and choose Folder to organize selected roots without parenting. Use the + menu to expand or collapse all. Ctrl+D duplicates a basic mesh branch in place. Move the copy to see both.
- W moves. Drag an axis, coloured plane or white centre. E rotates with X, Y and Z rings. R scales the active object. Options controls snapping increments, handle size, move axes and handle anchor. Hold Shift for precision or Ctrl for temporary snapping. Escape cancels an active drag.
- Drag Inspector fields to edit the selection. Ctrl-click for numeric entry. Right-click an axis to reset. The ... menu links scale or copies, pastes and resets local transforms. With multiple selected objects you can also align origins on a world axis. One continuous drag creates one edit.
- Search ContentBrowser by name or type. Project includes subfolders. Refresh rebuilds previews. Model previews use sampled triangles and are limited to 48 cached entries. Double-click a model to place it ahead of the camera. Drag onto a mesh to place on its surface. Hold Ctrl when dropping to use the nearest corner of the hit triangle. Large meshes above 250,000 vertices or 750,000 indices use ground-plane or six-unit fallback placement. The ray test uses base geometry, so moving water and instanced vegetation may differ. Drop up to 64 local model and image files from Explorer onto the main window to copy into the current asset folder. Drop linked glTF files together with their dependencies. Existing names are skipped. Dropping a texture onto a mesh changes its base map. Texture slots also accept normal and roughness/metal maps.
- Right mouse + WASD flies. Scroll while flying to change speed. Scroll alone to dolly or zoom. Middle drag pans. Alt + left drag orbits the selection. F frames it. View includes a ground grid, four session bookmarks and orthographic front, side and top views. G hides selection and grid. The view menu next to Frame offers mesh diagnostics including wireframe. Post-processing still applies to diagnostic colours.
- Reset layout or Ctrl+Shift+L restores docking. Font sizing uses the startup monitor DPI. Restart after moving to a different display scale.

## v0.5 asset workshop

1. Open ContentBrowser > Workshop and drag Marker.prefab, Marker.gltf, Barrier.glb or Wedge.obj onto Viewport. Placement follows the viewport cursor. The inspector selects the first part. Use the coloured handles to position it.
2. Open Lighting > Asset sources. Expand the source for dependencies. Editing a source or an external dependency triggers a reload about once per second while watching. The CPU importer runs asynchronously, with texture decode and GPU creation on the main thread. The queue accepts one job. Reload replaces source material values and geometry but retains object transforms. Drop the source again if the number of primitives changes. A failed multi-part GPU reload can update earlier parts.
3. For a single-part source, edit the surface and click Save surface prefab under Asset sources. This creates a sibling .prefab with the model filename and numeric surface properties, without replacing an existing file. Refresh the browser. The prefab does not store texture overrides or transforms. Saving a scene bakes the meshes and surfaces, ending live source tracking when reopened. Texture references remain external.
4. In Textures, drag an image onto a Surface > Texture slots button. Albedo uses sRGB. Roughness is green and metallic blue. Right-click a PNG, BMP or JPG and choose Bake BC3 DDS to generate a separate mipmapped texture. Use multiples of four up to 4096 pixels per side. The browser caches image previews for small files among its first 48 entries. Meshes use icons.
5. The static importer uses cgltf 1.15 (MIT, licence in Libs/cgltf/cgltf.h). Use trusted local assets inside Game/Assets. Supported inputs include triangle glTF/GLB with ordinary, non-sparse accessors, external UV0 images and uncompressed geometry. Use external textures even for GLB. For skeletal playback see v0.9.1 above. Morph playback, Draco and material extensions remain unsupported. OBJ supports polygon fans, relative references and UVs, without MTL. Use lowercase file extensions. Each source file is limited to 32 MiB.

## v0.6 landscape

- Use File > New for an empty scene. In Lighting > Landscape, choose a 32 m cell, elevation, relief and seed. Frame cell positions the camera above the chosen cell. Add winter bank creates a tile and instanced pines. Add 32 m tile creates bare terrain. Match adjacent seeds and relief for continuous heights.
- Select a tile and set the local X/Z brush centre, radius and step. Raise or lower the ground, or paint snow, soil, needles and stone material layers with distinct surface detail and roughness. Tile borders are independently editable. Geometry edits have no undo. Save a copy first. Plant grove samples the grid at placement time, before rotating or scaling the tile. Plant after sculpting. Groves use a simplified silhouette past 65 m.
- Stream 3 x 3 recycles nine camera-centred tile slots, generating at most one incoming tile per row per frame. Use Freeze tiles before editing. This is procedural streaming, with no disk paging. Saving stores the currently loaded cells.
- Water creates an animated reflective plane. Mark adds a flat patch for surface detail. Use the Inspector to adjust their height and transform. Marks do not project onto slopes. Lighting > Weather sets cloud, sun and fog values. Performance counts culled groups in the last camera view.
- The smoke job adds test geometry on frame 2, checks terrain edits, slot reuse, asset import, texture baking and mesh replacement, and requires at least one culled group. Frame 9 captures a second view of the grove before returning to the original camera. Water animation is frozen for repeatability. The normal startup scene excludes test objects.

## Vanir v0.3

- New layouts focus the scene viewport. The camera tab falls back to the scene when no preview camera is selected. Window reopens closed panels. File shares New, Open and Save As commands with keyboard shortcuts.
- Smoke checks undo, redo, branching, cross-selection edits, scene reset and camera component removal on a temporary object. See smoke-history.txt. This exercises the underlying commands without simulating mouse input.
- Click a visible mesh or search the Hierarchy and select a row. Check the amber outline on visible pixels, matching row and editable name. Click the sky or press Escape over the viewport to clear selection.
- W moves, E rotates and R scales while the mouse is over the viewport. Drag along a red X, green Y or blue Z handle. Drag the white centre for screen-plane movement or uniform scale. Default snap steps are 0.5 units, 15 degrees or 10 percent of the starting scale. F frames the selection. Hold RMB for flight with WASD.
- For precise changes, Ctrl-click a transform number in Inspector and type a value. Check Undo and Redo, then save and reopen the scene.
- The fresh switchyard has individual mills, trees, fences, lamps and containers. Saved geometry retains its old grouping. Instanced groves select as a group. Light sources and cables are separate from movable fixtures.
- Check Ctrl+Z and Ctrl+Y after switching selection. They apply to the scene and reset on opening another document.
- Select a camera for preview. Check that a 60-degree FOV remains 60 after save and reload. The editor keeps its own navigation camera when switching scenes. Check diagonal WASD movement and mouse rotation while holding RMB.
- Repeat create, open, delete and close with the debug allocator enabled to investigate leaks. The automated Release job does not measure leaks.

## Renderer v0.4

- Lighting > Sky reflections controls a procedural HDR cubemap with six GGX-filtered roughness levels. Changing the horizon, zenith or clouds rebuilds the probe. Performance reports availability. The probe represents the sky and ground gradient, excluding local geometry. External HDRI import is outside this version.
- Inspector > Surface > Opacity uses ordered 4x4 coverage in the main, preview and directional shadow passes. It preserves HDR depth. Expect stippling on thin surfaces. This is unsuitable for clear refractive glass.
- Both settings persist in scene YAML. Older scenes default to 0.65 sky reflections and opaque surfaces. Setting bloom to zero skips the highlight sampling loop.
- The smoke scene requires a ready probe. Frame 3 disables reflections and sky fill and frame 4 sets basic materials to 50% coverage. Both captures must differ from restored frame 5. CI also compares frame 5 with reloaded frame 15. A difference proves that a control affects the frame, without establishing artistic quality or physical accuracy.

## VE-UI-05 and VE-UI-06 | Blockouts and cameras

Open Window > Primitives or Hierarchy > + > Primitives. Click for placement six metres ahead, or drag onto the viewport to cast against a mesh or the ground. Snap and Ctrl use the viewport move step. Use the existing transform handles and Inspector to adjust placement. Plane faces up, Square and Circle face forward. Optional static colliders use sphere, capsule or fitted box approximations (5 cm thick on flat shapes). Check Ctrl+Z, Ctrl+Y, Save As and reopen.

Add Camera from Hierarchy. Click its viewport icon, adjust Transform and Camera, or use Align to editor view. A locked active camera must be unlocked before switching. Align can reject a sheared parent transform. Selected and active cameras display a frustum truncated at three metres beyond the near plane for readability. Window > Camera preview follows the selected preview-enabled lens. G over Viewport shows the active camera without editor overlays. Play starts there unless a player controller takes over. Clear the active camera to return to the navigation view.

DX11 WARP captures smoke-ui05-27 through 29 and smoke-ui06-30 through 33 show the reloaded primitives, the changing lens and Game view. Run g++ -std=c++17 tests/PrimitiveGeometryTests.cpp -o primitives && ./primitives to check winding, normals, topology and snap rounding. Test pointer dragging and visual alignment manually on hardware.

## VE-UI-07 | Example Scenes

File > Example Scenes or Ctrl+P > Example Scenes opens the built-in library. Select an exercise and choose Open as copy. Save or discard any current changes, or cancel to keep editing. Every template opens untitled. Ctrl+S asks for a filename on first save. Save current scene as... lets you keep further variations. Reopening the template generates a fresh original.

* Courtyard teaches spacing and snapping. Move Low cover, duplicate it and check the sightline through the gate.
* Camera studio teaches framing and runtime behaviour. Compare the selected camera with G, change FOV, then use F5 to watch the sign rotate.
* Gravity lab teaches collision and rigid bodies. Play drops two movable bodies onto the step and floor. Stop before changing their starting heights.

Check that cancelling a dirty-document prompt preserves the scene and filename. Save an edited copy, reopen the template, then open the saved copy and verify that only the copy contains your edits. Windows editor smoke frames 34–37 exercise these templates and verify an independent edited file. Dialog interaction still requires manual testing.

### Session 11 / v0.9.9.6 — editor organisation

- VE-QOL-03 (76–79). Ctrl-select two meshes and an empty object, with a mesh active. Inspector → Batch edit applies an offset in the active parent’s space and a shared renderer value. Undo once and redo. Existing MoveGroup handles selected ancestors and ignores locked targets.
- VE-QOL-15 (80–83). Right-click a Hierarchy row to add/remove a favourite. Favourites only searches across folders. The optional Favourite field belongs to the scene object ID, survives rename and reload, and defaults off on new copies or legacy scenes. Deleting the object removes its bookmark. Undo restores both.
- Windows smoke checks the commands on a disposable scene. Retain the numbered BMP files. Physical GPU, audible playback and manual editor/game checks remain separate.
- VE-QOL-16 (84–87). Assign Survey/Markers to selected roots using Folder. Reject empty path segments. Undo, redo and reload preserve world position, parent, object IDs and mesh rendering. Folder names are editor metadata.
- VE-QOL-17 (88–91). Lock a row or branch, then try changing transforms, rendering, parenting and deletion. Check reload and Inspector unlock. Undo the unlocked deletion.
- VE-QOL-18 (92–95). Hide a selection, isolate one visible object, exit isolation and undo. Reload retains explicit hiding only. Play startup clears editor hiding on its clone. The runtime renderer component remains authoritative.
- VE-QOL-19 (96–99). Copy registered component properties to matching unlocked targets. Verify undo, redo, foreign targets, invalid ranges, and rollback on invalid Play dependencies. Validation considers the whole scene. Only scalar schema fields transfer, never object pointers.

### Session 11 / v0.9.9.7 — saved layouts

- VE-QOL-14 (100–104). Window → Saved layouts stores up to six named workspaces with docking, panel visibility and tool sections. Choose a slot, name it and save, then switch with Load. A damaged preset falls back to default docking and panels. The ordinary preferences and imgui.ini still track the active workspace.
