# Command and Conquer: Renegade

This is the source code for Command and Conquer: Renegade, and our goal is to port it to a modern tech stack, while preserving the original gameplay and experience as much as possible.

Use SDL3 for anything that it provides, to make sure the game runs on as many platforms as possible.

Since we are aiming at porting the project to modern OSes, we will not implement new functionality, besides what is strictly required to run on those OSes. For example, we will not implement new graphics features, but we will implement newer graphics APIs supporting the original features.

Since we also target Linux, we need to have our file system support case-sensitive paths, and we need to make sure that all file paths in the codebase are consistent with the actual file system.

## Running the executables

Executables willl run continuously until the user closes them, so you need to use the `timeout` tool to run them for a limited time, and then kill them.

## Building the project

Use `cmake --build -j20` to build the project.
Native builds should always be Debug mode with ASAN and UBSAN enabled, to catch any memory errors and undefined behavior during development.
For Emscripten, always use `RelWithDebInfo` (release optimization with debug symbols), with no sanitizers; `Debug` is too slow in the browser. ASAN and UBSAN are native-only.

## General guidelines

- use asan and ubsan in native builds to catch memory errors and undefined behavior during development
- do not stub any functionality, if you port a part of the codebase, make sure the port is **COMPLETE** and fully functional, even if it's not perfect or optimized. we want to have a working port as soon as possible, and then we can improve it later.
- keep the original code structure and organization as much as possible, do not move files around or change the directory structure, just port the code in place.
- do not modify game code, only the updates to modern integration (like sound, render, input). we want to preserve functionality as much as possible, and not introduce new bugs or changes to the original game logic.
- the original pre-port code can be accessed with the git tag `original`, so if you need to check how something worked before, you can check out that tag and see the original code.
- **DO NOT TOUCH GIT** - the user will do that

The original released code can be found at the git tag `original`, so if you need to check how something worked before, you can check out that tag and see the original code.


**GAMEPLAY CODE CHANGES REQUIRE DETAILED REASONS WHY, THE GAME WAS ORIGINALLY WORKING SO THE ISSUES ARE MOST LIKELY NOT THERE, SO THEY MUST BE EXPLAINED IN DETAIL, AND THE USER MUST APPROVE THEM BEFORE IMPLEMENTING THEM.**
