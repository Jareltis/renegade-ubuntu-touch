# SDL_emfs integration plan

Replace physical file access in the currently built Renegade client, dedicated
server, and engine libraries with SDL_emfs on native and Emscripten platforms.
Preserve gameplay, serialization, `FileClass`, buffering, factories, MIX archive
parsing, and archive biasing. The replacement should remove the bespoke browser
filesystem and duplicate case-resolution machinery, not introduce another
filesystem abstraction.

Implemented on 2026-09-30 using `external/SDL_emfs`, based on revision
`51a663b559a5f4131a29c9b8a223cce694b69f24`, with the local library corrections
described below. This document retains the investigation and implementation
sequence. See [the integration report](sdl-emfs-integration-report.md) for the
actual changes, verification results, and remaining verification limits.

## Scope and constraints

- Include all runtime file access in targets currently built by CMake, including
  dependency loaders, configuration, saves, logs, shader files, fonts, and media.
- Keep existing source organization and gameplay-facing interfaces. Gameplay
  changes require detailed justification and explicit user approval.
- Historical editors, importers, launchers, and installers outside the current
  build are a separate project: arbitrary host paths do not fit the library's
  asset and user roots.
- Do not add automated tests, runtime safety-check layers, speculative backends,
  or a new job/coroutine framework. Use manual build and runtime verification.
- Do not perform Git operations beyond the explicitly authorized dependency
  acquisition/pinning. The user manages the remaining Git work.
- Build with `-j20`. Native verification uses Debug with ASAN and UBSAN;
  Emscripten uses RelWithDebInfo without any sanitizers.

## Runtime design

Use one shared `SDL_EMFS_Context` per process or page. Initialize it after SDL
initialization and before any configuration or game-data access in both client
and dedicated entrypoints. Configure the native staged asset directory or web
asset base URL and a stable organization/application namespace, then call
`SDL_EMFS_WaitReady`. Keep Asyncify enabled for the synchronous `FileClass`
interface. Close all streams and finish foreground operations before destroying
the context during shutdown.

Use `SDL_EMFS_OpenIO` behind the existing stream-oriented adapters. Native
read-only streams are direct SDL streams after resolution; web asset streams
are seekable SDL_emfs streams. Do not add a second engine chunk cache or duplicate
case maps. SDL_emfs owns range fetching, session caching, IndexedDB asset caching,
and user-storage mounting and persistence.

| Legacy operation | Mapping |
| --- | --- |
| Read an overridable logical file | Open `SDL_EMFS_ROOT_USER`; the library already falls back to assets |
| Read an explicitly immutable asset | Open `SDL_EMFS_ROOT_ASSET` |
| Check existence in the merged namespace | Query the user root, then assets; user stat does not apply fallback |
| Create, write, append, remove, or rename | Use the user root |
| Preserve contents of shipped configuration while editing | Use a preserving user mode; the library materializes asset fallback |
| Enumerate the legacy merged namespace | Merge user and asset entries and deduplicate logical lowercase names |
| Read a MIX member | Keep archive parsing and biasing; stream the containing archive through SDL_emfs |

Paths passed to SDL_emfs are logical and root-relative, such as
`Data/always.dat`, not native absolute paths. The library normalizes separators
and lowercase ASCII names and resolves actual case natively.

Use whole-file loading only in dedicated known-small resource consumers, not
general file opens, archives, or media. Renegade's generated-shader loader opts
into it; MIX/Bink/audio paths stay streamed. Do not classify arbitrary files by
extension, whitelist, or automatic size-based promotion. Avoid an explicit flush
immediately before a writable close when close already provides durability.

## Library corrections before integration

These findings were verified against the checked-out implementation, rather
than inferred from its README. The cached-read, read-ahead, duplicate-persistence,
and handle-metadata corrections are now implemented in the local SDL_emfs
submodule. Renegade uses 128 chunks (64 MiB), not the library's 4 MiB default.
The separate `/home/lousy/git/SDL_emfs` checkout was not edited.

### Cached blocking reads must not suspend

`src/emscripten/sdl_emfs_library.js` marks `SDL_EMFS_JS_Read` with
`__async: 'auto'`. Emscripten 6.0.10 wraps the entire function in
`Asyncify.handleAsync`, including the numeric return on a memory hit. The
generated wrapper awaits that result, so even resident bytes incur an
unwind/rewind and microtask scheduling.

Use a manually marked Asyncify bridge that completes synchronously on a memory
hit and asynchronously on a miss. `Asyncify.handleSleep` supports synchronous
wake-up without suspending and handles rewinding without repeating the lookup.
Do not simply bypass the Asyncify handler during rewinding.

### Cached reads must advance read ahead

The synchronous cached branch returns before the `read` function starts the
configured following chunks. A reproduced resident read requested no following
chunk. Start the same configured read-ahead work on cached synchronous reads,
without including it in foreground completion. Keep one owner for that logic.

### Full response fallback needs one persistence owner

When a Range request receives HTTP 200, `fetchChunk` persists all chunks and
`ensureChunk` persists the requested chunk again. Already-running Range requests
that also receive full bodies repeat all persistence, contrary to the library
plan's duplicate-body discard rule. Two concurrent requests for a three-chunk
file produced eight writes instead of three in the source-level reproduction.

Give the accepted full body one persistence owner. Later duplicate full bodies
must not repeat those writes, and the requested range must not be persisted a
second time. Normal HTTP 206 reads already use received bytes directly and do
not wait for cache writes.

### Asset metadata behavior must match the contract

The library plan promises updated open-handle size/version when responses report
changed assets. JavaScript tracks the new values, but
`src/emscripten/web_bridge.cpp` keeps the original C++ handle metadata and reports
the originally clamped request length rather than the actual copied count.
Resolve this discrepancy in the library or explicitly revise its contract.
Deploy coherent immutable asset versions regardless; do not rely on hot-changing
archive files while a page is running.

### Cache capacity and burst costs need a Renegade decision

The default cache is eight 512 KiB chunks, or 4 MiB globally. Unlike the old
Renegade cache, it survives file closure, but this default may still thrash under
archive access. Measure reuse and choose an explicit bounded capacity for
Renegade; do not retain entire archives by default.

The 2026-10-01 cache-audit follow-up removes redundant persistent metadata and
explicit copies: one `{key, data}` write per owned chunk. Whole-file loads reuse
partial coverage, populate the bounded memory cache, and copy cached chunks
directly into the SDL result. Async Pump now walks its completion vector by
index instead of repeatedly erasing the front. See the measurements and exact
local dependency changes in [the integration report](sdl-emfs-integration-report.md).
The initial blocking design does not require an asynchronous engine rewrite.

## Implementation phases

### Phase 1 Dependency and lifecycle

1. Arrange a pinned SDL_emfs source dependency and read its README, public
   headers, examples, and library implementation plan at that revision.
2. Link `SDL_emfs::SDL_emfs` through `wwlib`, reusing the existing SDL3 target.
3. Add one small shared context owner used by the physical backend and path
   operations. Initialize it from both executable entrypoints.
4. Move dedicated configuration existence checks until after readiness.
5. Choose asset roots, organization/application, cache capacity, and read-ahead
   settings explicitly. Do not add another representation of library state.

### Phase 2 Physical streams and path operations

1. Replace the physical backend in [rawfile.cpp](../Code/wwlib/rawfile.cpp):
   open, read, write, seek, size, close, remove, and supported time queries.
2. Keep `FileClass`, `BufferedFileClass`, factories, MIX parsing, and biasing.
3. Route `Open_C_File` through SDL_emfs while retaining formatting and line-read
   helpers that operate on streams rather than resolving files.
4. Replace Win32-style stat/enumeration/mutation adapters with the root mapping
   above. Implement legacy merged enumeration only where existing callers need it.
5. Make paths logical and remove current-working-directory or executable-path
   prefixes from game-file access.

### Phase 3 Remaining runtime bypasses

Audit the current compiled sources again rather than relying on historical
counts. The earlier inventory found 94 runtime files using the central file
layer, plus 24 `Open_C_File` calls, 49 Win32-style path/file calls, and six direct
SDL filesystem calls outside the adapters.

Cover these known groups:

- Save enumeration and deletion in `dlgloadspgame.cpp` and `dlgsavegame.cpp`.
- MIX enumeration and mutation in `mixfile.cpp`.
- Directory creation and log handling in `init.cpp` and script logging.
- Registry persistence in `registry.cpp`, using a logical user file.
- Existence/removal helpers in `miscutil.cpp`.
- Shader loading in `bgfxrenderer.cpp` through the central stream helper.
- Screenshot/report/server-settings writes, explicitly targeting user storage.
- `AggregateDefClass` model access through the asset factory, without a host path.
- Fonts in `render2dsentence.cpp`: use the bundled original TTF files rather than
  scanning arbitrary Linux system-font directories.
- SDL_mixer's callback streams and Bink's existing `FileClass` reads. Preserve
  those integration seams rather than letting dependencies open physical paths.

Console output, sockets, debug devices, executable metadata, and the browser's
initial HTML/JS/WASM requests are not game-file access.

### Phase 4 Final asset layout and delivery

1. Stage one complete asset tree for native and browser builds containing
   `Data`, root MIX files, `HTML`, `Internet`, bundled TTF files, generated bgfx
   shaders at a stable logical path, and runtime dialog parser inputs currently
   preloaded from `Code/Commando` and `Code/Combat`.
2. Generate `.sdl-emfs/manifest.bin` after staging is complete. The example server
   builds this manifest dynamically; a static nginx image needs a packaging step
   that reuses the library's manifest format rather than assuming an export CLI
   already exists.
3. Ensure every lowercase logical URL maps to the actual served file. The example
   server supplies this map; static nginx needs an equivalent served layout.
4. Make manifest ETags exactly match the final server's response ETags. The
   example generator's calculated ETags must not simply be paired with an
   unrelated nginx ETag scheme. A mismatch can turn a Range request with
   `If-Range` into a full archive download and invalidate persistent reuse.
5. Preserve exact HTTP 206 ranges, stable untransformed bytes, MIME types, and
   required CORS headers. Preserve the existing authentication arrangement.
6. Adapt Docker staging and the documented mounted-data contract to require a
   prepared SDL_emfs asset tree. Do not deploy as part of merely preparing the
   integration; rollout requires a separate request.
7. Use the SDL_emfs asset server for local verification. Add pthread isolation
   headers only if the selected build actually uses pthreads.

### Phase 5 Remove superseded implementation

After all consumers have switched, remove:

- `emscripten_asset_cache.cpp`, its header, and its CMake source entry.
- Manual case resolution, directory caches, fake physical-file adapters, and
  browser writable-filename whitelists from `osdep.h` and related integration.
- Application-owned IDBFS mounting/sync, custom Fetch/range caches, and synthetic
  manifest directories. SDL_emfs becomes their single owner.
- The compatibility asset fallback root in `init.cpp`.
- Browser package/lazy-fetch options, definitions, text-manifest preload,
  configure-time custom staging machinery, and all runtime `--preload-file`
  inputs. `Renegade.data` should disappear.
- The game's old range server once the replacement delivery contract works.

Retain Asyncify. Remove the game's redundant `-lidbfs.js` option because the
library supplies it. Do not remove filesystem support that SDL_emfs or another
dependency still needs. Update README build, asset, and mount instructions.

## Existing user data

The current browser mounts IDBFS at `/renegade-cache` and stores mutable files
under `/renegade-cache/user`. SDL_emfs uses the preference path selected by the
organization/application namespace, which is a different storage identity.
The user selected manual migration of user data only. The standalone
`user-data-transfer.html` utility exports old user records and imports missing
files into the new namespace without changing old data or overwriting new files.
Asset chunks and generated thumbnail caches are excluded. Native preference
namespaces are unchanged; installation-local saves/configuration can be copied
manually. See [the migration instructions](sdl-emfs-user-data-migration.md).

## Manual completion criteria

- Search compiled runtime code for remaining physical stdio/SDL/Win32/Emscripten
  FS bypasses and verify each game-file operation uses SDL_emfs.
- Build native Debug with ASAN/UBSAN and browser RelWithDebInfo without sanitizers.
- Reach the native and browser tutorial, inspect rendering, exercise input,
  media/audio, and a level/resource transition, and inspect errors and requests.
- Save and reload, restart/reload the application, and verify persisted data and
  user overrides. Check case-sensitive asset lookup and merged save enumeration.
- Verify served manifest bytes, lowercase URLs, MIME types, exact ranges, and
  matching manifest/response ETags at local and requested deployment endpoints.
- Compare cold and warm loading, repeated archive close/reopen, resident reads,
  and frame pacing. Attribute CPU, GPU, scheduling, and I/O time separately.
- Confirm old caches, preloads, whitelists, and filesystem ownership are gone.

## Separate renderer work

SDL_emfs does not fix the renderer's white fallback for uninitialized textures,
its bypass of foreground/thumbnail policy, texture-loader suspension during
loading, or main-thread texture decoding/upload. Address those in renderer
integration separately. Filesystem improvements alone are not evidence of a
stable 60 fps renderer.
