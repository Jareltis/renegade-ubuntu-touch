# Command & Conquer: Renegade on Ubuntu Touch (unofficial port)

A personal project: the first-person shooter *Command & Conquer: Renegade* (2002) on phones running
Ubuntu Touch, with touch controls, the phone's on-screen keyboard and LAN play.

- **Installing, playing, building:** [ubuntu-touch/README.md](ubuntu-touch/README.md)
  (на русском: [ubuntu-touch/README.ru.md](ubuntu-touch/README.ru.md)).
- **The package for the phone** is on the Releases page of this repository.
- **No game data is included.** You need your own copy of the game, for example the Steam version.

> Not affiliated with or endorsed by Electronic Arts. "Command & Conquer" is a trademark of
> Electronic Arts Inc. This is a modified version of the program released by EA.

## Where it comes from

The port is built from the source code that Electronic Arts released under the GPL in 2025, through
the project [lousyphreak/CnC_Renegade](https://github.com/lousyphreak/CnC_Renegade) (SDL3, the bgfx
renderer and SDL_mixer; Linux and browser builds). It starts from commit `9ceee78` of that project;
this repository keeps its Git history. The contents of its submodules (SDL, SDL_mixer, bgfx, stb,
SDL_emfs) are part of this repository, in `external/`.

Documents that come from the upstream project and describe it, not this port:
[its README](docs/upstream/README.md) and the other files in [docs](docs).

## Contributing

Pull requests and issues are switched off: the port is developed by one person. If you want to take
it somewhere else, fork it, as the license allows. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

GNU General Public License v3 with the additional terms of Electronic Arts: see
[LICENSE.md](LICENSE.md). The game's data files are not covered by this license and are not part of
this repository. Credits and third-party components: see [ubuntu-touch/README.md](ubuntu-touch/README.md).
