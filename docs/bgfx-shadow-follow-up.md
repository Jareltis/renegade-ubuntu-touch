# Logan regression and shadow-caster visibility separation

## Completed implementation plan

1. Reproduce the tutorial regression and trace Logan's missing mesh through the legacy submission path.
2. Restore the missing camera projection and verify the correction before changing caster collection.
3. Separate off-camera shadow casters from the main visibility lists and carry shadow-only mode through deferred rendering.
4. Build Debug with ASAN/UBSAN, inspect the tutorial visually, and compare submission counts at the same starting view.

## Logan regression

`DX8TextureCategoryClass::Render` initialized its projection matrix to identity but never retrieved the active projection from `DX8Wrapper`. That identity matrix was then passed to both direct and sorted fixed-function submissions. Logan's skinned body uses this legacy path, while his rigid attachments use another path; this explains the floating head/equipment in the reported screenshot.

The fix retrieves `D3DTS_PROJECTION` next to the existing view-transform retrieval. It changes no animation, model, camera, or gameplay logic. The same correction also restores legacy geometry such as the tutorial water surface.

## Shadow-caster separation

Previously, cascade collection appended off-camera casters to `VisibleDynamicObjectList`, `VisibleStaticObjectList`, or `VisibleWSMeshList`. Those additions subsequently participated in main-camera LOD optimization, received `LastVisibleFrame` stamps, and traversed ordinary color/effect rendering.

The new `ShadowCasterObjectList` contains only eligible casters absent from the main lists. The existing reference-list mechanism deduplicates objects collected by multiple cascades. Terrain patches are excluded because their draw ranges already disable shadow casting. The list is released with the other frame lists after rendering.

Off-camera casters retain the existing camera-based LOD preparation, with independent static/dynamic optimization using the existing budgets. They do not consume the main visibility budgets or receive main-camera visibility stamps. The simulation code that reads those stamps is unchanged.

An explicit render-context override marks this traversal as shadow-only. Legacy polygon tasks and registered rigid tasks capture that mode when queued, so it survives deferred submission. Only the first material pass is queued, matching the existing shadow-casting policy. Shadow-only rendering skips lighting capture/binding, receiver uniforms, color passes, decals, and transparency sorting. Existing render-effect base-pass suppression and effect finalization are preserved without running color-effect phases.

Particles, flares, lines, procedural shapes, dynamic meshes, and terrain render leaves respect shadow-only mode and cannot leak color submissions from an off-camera caster hierarchy. Existing skinning and conservative cascade selection for animated/billboard meshes remain unchanged. No shaders or gameplay simulation code were modified.

## Verification

- Full build: `cmake --build build -j20`; Debug with `-fsanitize=address,undefined`; successful.
- Visual run: isolated SDL/X11 display, Vulkan backend, software rendering, 1280 x 720. Enter Single Player > Tutorial; inspect the starting view, movement, and Logan from a closer/elevated view using the existing `fly_star` debugging command. Logan's torso, arms, legs, and boots render correctly. Water, world geometry, and HUD were also inspected.
- Captures: `/tmp/renegade-shadow-final-tutorial.png` and `/tmp/renegade-shadow-final-logan.png`.
- A fresh-display tutorial run also verified turning away and returning to Logan without losing the model. It produced no ASAN/UBSAN diagnostics before the application was deliberately stopped, then the display server was stopped. Log: `/tmp/renegade-shadow-final-confirm.log`.
- At the stationary tutorial starting view, total bgfx submissions decreased from approximately 1,305 after the projection fix alone to 1,175 after separation: about 10%. Engine draw requests decreased from approximately 500 to 464. These are submission counts, not a GPU-performance benchmark.
- Other scenes, Umbra visibility, and other graphics backends have not been visually verified in this follow-up.

## Separate issue discovered during verification

The original isolated X server ended while the game remained active. X11's forced-exit path ran from the render thread; static DataSafe destruction then attempted debug logging through an already-destroyed mutex. ASAN/UBSAN reported a null-handle access in `CriticalSectionClass::Lock` (`Code/wwlib/mutex.cpp:103`). The stack passes through `_XDefaultIOError`, `exit`, DataSafe destruction, and `DebugManager::Display`; it does not pass through caster collection or mesh submission.

This display-disconnection/shutdown issue is recorded but not changed here. The log is `/tmp/renegade-shadow-final.log`. A normal menu exit on a fresh display completed without sanitizer diagnostics. It should be investigated separately before deciding whether to change shutdown or debug-object lifetime.

The previously discussed cutout-shadow shader parity and animated-bound rework are also outside this approved change and remain unimplemented.
