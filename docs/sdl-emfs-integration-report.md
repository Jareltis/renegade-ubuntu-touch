# SDL_emfs integration report

Date: 2026-09-30.

The currently built Renegade client, dedicated server, and engine libraries now
use SDL_emfs for runtime game files on desktop and Emscripten. The integration
keeps `FileClass`, buffering, MIX parsing/biasing, serialization, and gameplay
interfaces. There is no second browser filesystem in the game.

The dependency is `external/SDL_emfs`, pinned to the public GitHub release
`dbc6f496e9247d7955513c20f1557335958c3b85` from
https://github.com/lousyphreak/SDL_emfs. The initial integration was based on
`51a663b559a5f4131a29c9b8a223cce694b69f24`; the integration and cache fixes
described below are retained in the public squashed release. No gameplay rules
or save formats were changed.

## Public dependency update (2026-10-01)

The public release preserves the API, preference namespace, chunk-cache format,
resident-read fast path, and whole-file cache optimizations. It also fixes
mixed-case async save/directory/rename resolution, synchronizes case-map reads
and renames, and keeps asset-change callbacks from mutating the shared startup
asset index. Only affected handles and browser cache metadata change after an
asset-version response; path-info queries retain the manifest snapshot.

Native Debug/ASAN/UBSAN and packaged browser RelWithDebInfo/no-sanitizer builds
passed with `-j20`. Native dedicated smoke, tutorial rendering, save creation,
and save listing after process restart passed. Browser tutorial rendering,
audio activation, save creation, persistence across page reload, and loading
that saved tutorial passed. The early browser loading capture showed the complete
backdrop. Authentication, JS/WASM MIME types, binary manifest, archive ranges,
and matching `If-Range` responses passed on the local nginx image.

No additional engine or local SDL_emfs fixes were needed. The collaborative
preview still rejects pointer lock and reports the existing WebGL capability
query warnings; no failed asset requests or WASM traps were observed. Native
interactive runs were bounded with `timeout`; one restarted run lost its Xvfb
display when that display's timeout expired. This update does not claim a new
frame-rate benchmark, a clean interactive shutdown, or coverage of every level.

## Shared runtime path

`Code/wwlib/gamefilesystem.cpp` owns one context. Both SDL entrypoints initialize
it after SDL and wait for readiness before configuration or game files are read.
Native assets come from the staged `bin/Renegade-assets` directory; browser
assets use the corresponding relative URL. Both use the `Electronic Arts` /
`Renegade` preference namespace.

The browser cache is explicitly bounded to 128 × 512 KiB chunks (64 MiB), with
one following chunk of read ahead. Archive closure does not discard this shared
cache. Archives are streamed rather than loaded wholesale. Asyncify remains
enabled for synchronous legacy reads, but resident reads do not suspend.

| Existing operation | Current implementation |
| --- | --- |
| Raw/stdio-style streams | `SDL_EMFS_OpenIO` through existing adapters |
| Overridable reads | USER root, with library-owned ASSET fallback |
| Stat/existence | USER first, then ASSET |
| Directory enumeration | Merge USER and ASSET, sort/deduplicate logical names |
| Create/write/append/delete/rename | USER-root SDL_emfs operations |
| Editing shipped files in preserving modes | Library materializes the asset into USER |
| File timestamps | SDL_emfs metadata and real USER modification-time updates |
| MIX member reads | Existing archive offsets/biasing over SDL_emfs streams |

The shared file-specific Win32 compatibility functions are explicitly prefixed
`Renegade_` and available on every platform, so Windows does not accidentally
use physical Win32 file APIs. Unused old time adapters, including a fake
flush-only `SetFileTime`, were removed. Actual RawFile timestamp writes use the
new library operation.

`RawFileClass` preserves stream position, partial I/O, archive biases, and
buffering. Its partial-read loop now advances the destination after a short
read and stops on I/O failure instead of retrying forever through a no-op error
handler. Forced availability checks return the actual open result.

## Runtime consumers covered

The audit used the 730 distinct `Code` translation units in the native CMake
compile database, then inspected shared headers and dependency entry seams.
The conversion includes:

- Save listing, load, save, deletion, and directory creation.
- MIX discovery and the compiled MIX creation/enumeration helper; enumeration
  handles are now closed.
- Registry-style configuration, input configuration paths, server settings,
  dedicated configuration discovery, skin/package enumeration, and dialog
  source-resource loading.
- Shader binaries, original bundled TTF fonts, texture/archive access,
  thumbnails, models, and aggregate subobjects.
- Script logs, reports, screenshots, and other existing FileClass consumers.
- SDL_mixer callback streams and Bink's existing FileClass reads. Dependencies
  continue receiving the shared streams rather than opening host asset paths.

Host-directory searches and executable/current-directory prefixes were removed
from game paths. Font loading no longer searches Linux system/home directories;
the shipped original fonts are used on both platforms. Console output, sockets,
debug devices, executable metadata, and initial HTML/JS/WASM loading are not
game-file access. The remaining compiled physical-file matches were executable
metadata and the Windows MONO debug device, plus commented-out code.

Historical editors, installers, launchers, and import tools outside the current
CMake build were not ported. Their arbitrary host-path workflows are a separate
task, not silently redirected into the game's writable root.

## Lifecycle issues found during integration

Static `cRegistryBool/Int/Float/String` bindings previously read and wrote their
configuration during global construction, before SDL_emfs could exist. They
now retain their original defaults and defer their existing load behavior until
files are ready. Startup bindings share one temporary document and one final
write, avoiding repeated startup disk writes/IndexedDB synchronization. This
does not introduce a permanent configuration cache or change setting meanings.

The Windows singleton's restart-setting query was also moved out of its early
constructor into the existing post-readiness verification step.

The global asset-status destructor used to write its report after filesystem
shutdown. The unchanged report generation now runs explicitly before context
destruction in both entrypoints. Native dedicated smoke exit and client UI exit
were checked after this fix.

## Exact local SDL_emfs changes

### 1. Resident blocking reads no longer Asyncify-unwind

Files: `src/emscripten/sdl_emfs_library.js`.

The old `__async: 'auto'` wrapper awaited even a numeric cache-hit return. The
bridge now uses manually marked `__async: true` and `Asyncify.handleSleep`.
Resident bytes wake inline; misses wake after asynchronous completion. Rewinding
still passes through the handler, so the cache lookup is not incorrectly repeated
on rewind.

### 2. Read ahead works on cache hits without per-read promises

Files: `src/emscripten/sdl_emfs_library.js`.

Cached and asynchronous reads call the same read-ahead owner. Resident or already
in-flight following chunks are skipped before creating work. Previously the
cached branch did not advance read ahead; repeatedly cached small reads could
either leave the following chunk unfetched or generate needless promise work.
Read ahead remains background work, not part of foreground completion.

### 3. HTTP 200 fallback has one persistence owner

Files: `src/emscripten/sdl_emfs_library.js`.

When a Range request receives a full body, the first accepted body owns all
chunk persistence. Already-started requests reuse that accepted body rather than
persisting their duplicate full responses. `ensureChunk` no longer persists a
requested chunk a second time; normal HTTP 206 persistence remains owned by
`fetchChunk`.

Accepted full bodies remain available until overlapping in-flight ranges finish.
The same release mechanism now applies to explicit whole-file loads overlapping
ranges, not just Range-to-full promotion. No additional permanent cache or
per-path counter was introduced.

### 4. Read counts and changed metadata cross the C++ bridge correctly

Files: `src/emscripten/web_bridge.cpp`,
`src/emscripten/sdl_emfs_library.js`.

The blocking bridge returns the actual copied byte count or an error, rather
than a boolean with the originally requested count substituted in C++. Its
signed result is bounded by `INT_MAX`. Changed response size/ETag information
updates synchronous/asynchronous open handles and the context's asset entry.
Unchanged cached reads do not allocate metadata-update strings.

This is contract correctness, not permission to replace live archive versions.
Deploy the manifest and all assets as one coherent immutable version.

### 5. Imported directory casing is preserved for new writes and renames

Files: `src/index.cpp`, `src/native.cpp`.

Resolving only an exact existing path meant writing `data/save/new.sav` beside
an imported `DATA/SAVE` could create a second directory tree on Linux. Resolution
now uses the nearest existing mapped ancestor before appending new components.
Parent creation, whole-file saves, directory creation, and rename destinations
use that same resolution. Rename updates cached descendants; removal drops its
cached entry. There is no duplicated application-level case map.

### 6. USER-root timestamp and storage-space operations

Files: `include/SDL_emfs/SDL_emfs_sync.h`, `src/native.cpp`.

Added a real USER modification-time operation, using native `utime` / Windows
UTF-16 `_wutime64` and browser filesystem persistence. Added the USER-root storage
space query through SDL storage, replacing the game's physical-root query.
SDL's generic file-storage backend can report unknown capacity as
`SDL_MAX_UINT64`; this is not a claim that real browser quota is enforced.

### 7. Asset-server/manifest ETags match nginx

Files: `tools/emscripten_asset_server.py`.

The server/manifest builder accepts nginx-style ETags based on modification-time
seconds and file size. Local preview uses `--nginx-etags`; the game's staging
script creates that same manifest. This prevents nginx treating a valid
`If-Range` as a version mismatch and returning an entire large archive.

### Cache-audit follow-up (2026-10-01)

The follow-up implements audit findings 4–6 and the small fix for finding 3.
These are local changes in `external/SDL_emfs`; the game's 512 KiB chunk size,
128-chunk memory limit, and one-chunk read-ahead policy are unchanged.

- Whole-file loads preserve partial cache hits and fetch only missing ranges.
  Fully cold files still use one HTTP request. Known disk misses are not probed
  again before fetching, and existing in-flight range requests are reused.
- Cold whole-file responses and IndexedDB hits populate the existing bounded
  memory cache. Cached chunks copy directly into WASM rather than first building
  another full-size JavaScript buffer. Whole responses are split into owned
  chunks before caching; one surviving chunk cannot keep a large archive alive.
- Each persistent chunk now needs one write transaction and only `{key, data}`.
  The key already encodes all cache identity. The unused `files` store is no
  longer created or written; old databases remain readable without a schema
  migration. Path invalidation uses a bounded key-prefix cursor instead of
  scanning every asset's records. Immutable owned chunk buffers are handed
  directly to IndexedDB's structured clone, avoiding another explicit copy.
- Removed unused JavaScript context/user-root fields and C++ chunk shift/mask
  fields. Async completion delivery uses an advancing vector index rather than
  repeatedly erasing its first element, preserving callback/queued-work order.

Renegade's general file adapter remains streamed on both platforms. MIX readers,
Bink and audio callback streams do not call the whole-file API. Only the
dedicated generated-shader loader opts into `SDL_EMFS_LoadFile`; no filename,
extension, or size whitelist was introduced. The generic whole-file
adapter was removed, and its executable-version consumer now seeks to PE
headers/resource entries and reads the fixed version fields rather than loading
the executable into memory. These changes are file/render integration, not
gameplay changes.

Manual measurements in the rebuilt RelWithDebInfo browser library used a
temporary isolated cache and a 13,895,440-byte movie **as a library diagnostic**;
the game's movie decoder continues streaming it. Returned contents matched a
SHA-256 of the HTTP body in every case, including the trailing-NUL contract:

| Cache state | Load time | HTTP bytes | IndexedDB gets / puts |
| --- | ---: | ---: | ---: |
| Cold | 75.3 ms | 13,895,440 | 27 / 27 |
| Memory-warm after cold load | 1.1 ms | 0 | 0 / 0 |
| IndexedDB only | 24.4 ms | 0 | 27 / 0 |
| Memory-warm after disk load | 1.0 ms | 0 | 0 / 0 |
| One final chunk missing | 5.7 ms | 263,952 | 1 / 1 |

The missing-chunk case returned one HTTP 206 for
`bytes=13631488-13895439`, rather than the previous complete re-download.
Every stored record contained only `data` and `key`, and all resident buffers
owned at most one chunk. An overlapping explicit load/two HTTP-200 range
fallbacks persisted each chunk once, respected a deliberately reduced two-chunk
memory limit, returned correct bytes, and released all in-flight/full-body
state. Legacy-format records remained readable; prefix invalidation removed
the requested quoted/Unicode path while preserving its neighboring path.
Both diagnostic databases were removed and the normal game state restored.

The browser startup trace recorded 20 whole-file calls, all generated shader
binaries; archives and both intro movies used the streaming path.

Native Debug/ASAN/UBSAN and browser RelWithDebInfo/no-sanitizer builds passed
with `-j20`; native dedicated headless smoke passed. Native and browser tutorial
captures showed correct shaders, textures, Logan, targeting text, and HUD. The
browser loading recording's early frames transitioned from the menu directly
to the complete backdrop, without a visible white placeholder.

This run did not establish a new 60 fps result. The collaborative preview
reported itself not visible; the rendered sample was about 9 fps, but a separate
requestAnimationFrame-only sample with the game paused was throttled to about
1 Hz. Main-loop CPU work measured a median 4.3 ms with zero asset reads/chunk
acquisitions during the sample. Thus this environment's frame rate is not a
valid comparison with the earlier foreground 60 fps measurements. The preview
also rejected pointer lock with a root-document `SecurityError`; loading and
rendering continued. No renderer/frame-pacing changes were made in this follow-up.

## Delivery and removal of the previous integration

`cmake/stage_game_assets.py` stages a complete lowercase runtime asset tree,
including original fonts, generated shader variants, and dialog source files.
Saves are excluded. The binary manifest is generated after staging. Desktop and
browser use the same prepared logical layout.

Docker keeps the bulk data layer separate from generated runtime resources and
the final complete manifest. The `engine` mount contract now requires a complete
prepared SDL_emfs tree, not a raw installation directory. nginx authentication
is unchanged; range/ETag CORS headers were added.

Removed the game's `emscripten_asset_cache.cpp`/header, its old HTTP server,
physical fallback-root discovery, manual case/directory caches, browser writable
whitelists, game-owned IDBFS/fetch/cache integration, lazy/package options, and
preload/data-package inputs. SDL_emfs supplies the IDBFS link dependency;
Asyncify is retained. No `Renegade.data` is produced or requested. The stale
local generated `.data` file was moved to
`/tmp/renegade-obsolete-web-package.0YywpE/Renegade.data`, recoverably.

## Manual migration

The user chose manual migration of user data only. Open the standalone
`user-data-transfer.html` on the old origin to export `/renegade-cache/user`
regular files. Import adds missing files to the new preference namespace,
without overwriting existing new files or modifying old data. Asset-cache
records and generated `.thu` thumbnail files are excluded. The game itself
never mounts the old root.

Export's IndexedDB query is bounded to the old USER subtree, rather than loading
all old asset-cache records and filtering them afterward. A final manual probe
confirmed that the query excludes the cache key, exports the user file, and
omits the generated thumbnail.

See [migration instructions](sdl-emfs-user-data-migration.md). The utility was
manually checked using task-created records: user-only export, cache exclusion,
imported contents, and repeated-import non-overwrite. The synthetic records
were removed afterward; existing old user data was left intact.

## Verification

- Native Debug build with ASAN/UBSAN and Emscripten RelWithDebInfo build without
  sanitizers completed with `-j20`, including client and dedicated targets.
- Native dedicated `--headless-smoke` succeeded and exited cleanly.
- Native and browser tutorial/menu rendering was visually inspected: bundled
  fonts, Logan, targeting text, HUD, scene textures, and media loading.
- Native save creation and reload succeeded. Browser save creation, merged save
  enumeration, load, IndexedDB persistence, and persistence after page reload
  succeeded. The browser smoke save was 98,533 bytes in persistent USER storage.
  Both task-created smoke saves were cleaned up afterward: browser deletion was
  exercised through the game and checked in IndexedDB; the native smoke save
  was moved to `/tmp/renegade-emfs-manual.3tQuYv/native-smoke-removed.sav` after
  the bounded native run ended. Existing saves were not removed.
- Native mixed-case manual operations passed: uppercase imported parent,
  lowercase lookup/new write, directory rename, descendant enumeration,
  modification time, and deletion. No duplicate lowercase parent was created.
- Browser audio context was running; a 2,048-sample, 48 kHz output buffer had
  nonzero RMS/peak. Native used the SDL dummy audio driver for isolated runs.
- A browser tutorial sample contained 480 actual WebGL-rendered frames in
  8.0006 seconds: 60.00 rendered fps, 1,171 draws/frame, median interval 16.7 ms,
  p95 17.7 ms, maximum 19.4 ms, and zero intervals over 25 ms. This counts
  draw-bearing frames, not merely animation-frame callbacks. It is a local
  steady-state observation, not a guarantee for every scene/device or cold load.
  A repeat on the final packaged build after save reload again rendered 480
  frames in eight seconds (59.99 fps), p95 18.2 ms, maximum 20.1 ms, and no
  intervals over 25 ms.
- A temporary Asyncify observation across cached loading/menu work counted
  348,865 inline completions and 27 suspensions/rewinds. Cache capacity stayed at
  128 chunks; in-flight work drained to zero. The observation was removed.
- A direct resident-read probe completed 1,000 reads (16,000 bytes) in 2.9 ms:
  all 1,000 completed inline, none suspended, and exactly one following chunk
  was requested and became resident. Temporary probe data/hooks were removed.
- Concurrent HTTP 200 Range fallbacks and an explicit whole-file load overlapping
  a Range request were manually exercised against the built browser library.
  Each three-chunk body produced exactly three persistence submissions, and
  accepted bodies were released afterward. No synthetic chunks were persisted.
- The `with-data` Docker image built successfully. nginx served WASM as
  `application/wasm`; `Range: bytes=0-15` with the manifest's matching `If-Range`
  returned HTTP 206, 16 bytes, the expected `Content-Range`, and matching ETag.
  The manual transfer page was present; the obsolete `.data` URL was absent.
  All 115 entries in the packaged binary manifest were checked against nginx
  HEAD responses: zero size/ETag mismatches.

Visual captures from the final build:

- Native tutorial: `/tmp/renegade-emfs-native-final-tutorial.png`.
- Browser tutorial:
  `/home/lousy/.t3/userdata/browser-artifacts/browser-screenshot-127-0-0-1-muoc5n3l-473dc279.png`.
- Restarted native save listing:
  `/tmp/renegade-emfs-native-restarted-save-list.png`.

## Verification limits and remaining separate work

Windows was source-reviewed but not built/run on this Linux host. Manual
gameplay checks covered the tutorial and save/resource reloads, not every level.
No new automated tests were added.

The collaborative browser can reject pointer lock with `WrongDocumentError`;
this was identified from the rejection reason rather than classified as file
I/O failure. Menu input and rendered/audio output worked. The existing bgfx
capability-query `INVALID_ENUM` warning is separate renderer work. Neither is
evidence of an SDL_emfs asset request failing.

An early isolated native run lost its Xvfb server and then faulted in the Vulkan
validation layer during X-server teardown. A fresh retained display allowed
normal tutorial/save/load/client exit with no reported game-code ASAN/UBSAN
error. The X-server teardown event is not presented as a clean sanitizer run.

The subsequent loading-screen fix is in the shared menu-backdrop renderer:
its model textures finish foreground loading before drawing, including after
level loading invalidates textures and suspends the background queue. Early
native screenshots and cold/cached browser recordings show the background on
the first visible loading frame, without the previous white phase. World-texture
decoding and GPU upload scheduling remain separate renderer concerns; this
filesystem integration does not claim to eliminate every cold-load texture
delay. The asynchronous engine rewrite and completion-batch optimization are
not needed by the chosen synchronous FileClass integration and were not added.

This task prepared and locally smoke-tested the package; it did not update the
Kubernetes deployment. Rollout requires the separate deployment request.
