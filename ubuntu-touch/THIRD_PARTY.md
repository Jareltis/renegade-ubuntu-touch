# Third-party components of the Ubuntu Touch build

The port itself is licensed under the GNU GPL v3 with the additional terms of Electronic Arts (see
`LICENSE.md` in the repository root). The phone build also contains the components below, all linked
statically. Their sources are in `external/` (in the project this port starts from they were Git
submodules; here they are part of the repository). The click package ships their license texts in its
`licenses` folder.

| Component | Version | License | Source |
|---|---|---|---|
| SDL | 3.4.2 (`683181b`) | zlib | https://github.com/libsdl-org/SDL |
| SDL_mixer | 3.2.0 (tag `release-3.2.0`; the revision the upstream project pinned, `322cac5`, is not published) | zlib | https://github.com/libsdl-org/SDL_mixer |
| inside SDL_mixer: dr_mp3, dr_flac | as in SDL_mixer 3.2.0 | public domain or MIT-0 | https://github.com/mackron/dr_libs |
| inside SDL_mixer: stb_vorbis | as in SDL_mixer 3.2.0 | public domain or MIT | https://github.com/nothings/stb |
| inside SDL_mixer: TiMidity (MIDI) | as in SDL_mixer 3.2.0 | its author lets you choose the GNU GPL, the GNU LGPL or the Perl Artistic License (`src/timidity/README`); used here under the GPL | https://github.com/libsdl-org/SDL_mixer |
| bgfx, bx, bimg (via bgfx.cmake `668550d`) | bgfx `9c98438`, bx `cac72f6`, bimg `9114b47`, with the port's changes in `bgfx/src` (marked `ubuntu-touch`) | BSD 2-Clause (bgfx.cmake: CC0) | https://github.com/bkaradzic/bgfx.cmake |
| stb | `28d546d` | MIT or public domain | https://github.com/nothings/stb |
| SDL_emfs | `dbc6f49` | GNU GPL v3 | https://github.com/lousyphreak/SDL_emfs |

SDL_mixer can also play formats through other libraries (mpg123, libvorbisfile, opus, libFLAC,
WavPack, libgme, libxmp, FluidSynth). The build machine prepared by `build/setup-host.sh` has none of
them, so the build contains none of them either; the game does not need them: its music and sounds are
MP3 and WAV, which the built-in decoders read.
