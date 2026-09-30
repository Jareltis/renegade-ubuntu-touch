# Manual user-data migration

There is no automatic migration and no legacy filesystem mounted by the new
game. Existing browser data is left intact. Asset chunks and generated caches
can be regenerated; do not export/import them.

## Browser

1. Close the game in every tab. Keep the same hostname, scheme, port, and browser
   profile that stored your old saves.
2. Open `/user-data-transfer.html` on that origin. The page is distributed with
   the new browser bundle and can also be served there before rollout.
3. Choose **Export old user data** and keep `renegade-user-data.json` as a backup.
   Only regular files below `/renegade-cache/user/` are exported; old asset-cache
   entries elsewhere in `/renegade-cache` and generated `.thu` thumbnail files
   are excluded. The old database is not
   changed.
4. Select that JSON file and choose **Import user data**. Missing files are added
   to `/libsdl/Electronic Arts/Renegade`. Existing new files are not overwritten.
   Exported registry files with the old preference-path prefix are mapped to
   `registry_store.ini`.
5. Reload the new game and check Load Game and your configuration. Keep the
   export until you have verified the transfer. No old cache cleanup is required.

The standalone transfer page operates on IDBFS user records only after an
explicit button press; it is not part of the game's filesystem implementation.
It never opens the separate `SDL_emfs:Electronic Arts/Renegade` asset-cache
database. An origin change requires exporting on the old origin and importing
on the new one.

## Native

The organization/application preference namespace is unchanged, so an existing
`registry_store.ini` there remains readable. Close the game and manually copy
old saves and edited configurations from the old installation's `Data/save`
and `Data/config` into the same relative paths under the SDL preference root.
Copy any desired user-created settings, logs, screenshots, or mod overrides
there as logical root-relative files. Preserve the originals and do not copy
large immutable archives or generated `.thu` caches merely to migrate saves.

The usual Linux preference root is
`~/.local/share/Electronic Arts/Renegade/`; SDL honors platform/XDG preferences.
Import into this writable root, not the build-owned `bin/Renegade-assets` tree.
