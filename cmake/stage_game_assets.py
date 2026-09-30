#!/usr/bin/env python3
"""Prepare the same complete, lowercase SDL_emfs asset tree for every build."""

import argparse
import importlib.util
import pathlib
import shutil


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=pathlib.Path, required=True)
    parser.add_argument('--source', type=pathlib.Path, required=True)
    parser.add_argument('--shaders', type=pathlib.Path, required=True)
    parser.add_argument('--output', type=pathlib.Path, required=True)
    parser.add_argument('--data-only', action='store_true', help='prepare the independently cached Docker data layer')
    args = parser.parse_args()

    spec = importlib.util.spec_from_file_location('emfs_server',
        args.source / 'external/SDL_emfs/tools/emscripten_asset_server.py')
    emfs = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(emfs)

    # This destination is the build-owned bin/Renegade-assets tree, never the
    # supplied data source or SDL_emfs preference directory.
    if args.output.exists():
        shutil.rmtree(args.output)
    args.output.mkdir(parents=True)

    def copy(source, logical):
        destination = args.output / emfs.ascii_lower(logical)
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination)

    for folder in ('Data', 'HTML', 'Internet'):
        for source in (args.data / folder).rglob('*'):
            if source.is_file():
                logical = source.relative_to(args.data).as_posix()
                if not emfs.ascii_lower(logical).startswith('data/save/'):
                    copy(source, logical)
    excluded_extensions = {'.exe', '.dll', '.asi', '.m3d', '.bmp', '.ico', '.doc', '.xml', '.vdf'}
    for source in args.data.iterdir():
        if source.is_file() and source.suffix.lower() not in excluded_extensions:
            copy(source, source.name)
    if not args.data_only:
        for source in args.shaders.rglob('*.bin'):
            copy(source, 'generated/bgfx-shaders/' + source.relative_to(args.shaders).as_posix())
        for logical in ('Code/Commando/chat.rc', 'Code/Commando/resource.h',
                        'Code/Commando/dialogresource.h', 'Code/Combat/string_ids.h'):
            copy(args.source / logical, logical)
    manifest = args.output / '.sdl-emfs/manifest.bin'
    manifest.parent.mkdir()
    manifest.write_bytes(emfs.build_manifest(emfs.build_index(args.output), emfs.nginx_etag_for))


if __name__ == '__main__':
    main()
