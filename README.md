# OpenCortisol

Native client for Minecraft Bedrock 1.26.71.1 on Windows x64 (also runs on macOS through Blockintosh's Wine).
C++23, SafetyHook, Dear ImGui over D3D12.

## Build

Windows (MinGW or a cross build from macOS/Linux):

```
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-x64.cmake
cmake --build build -j8
```

Python 3 generates the Chams and ShaderESP assets at build time. Cross-builds also need Wine to run
the Windows shader compiler. Set `CORTISOL_WINE` if Wine is installed outside your PATH and Blockintosh.

Outputs in `build/launcher/`:

- `Cortisol.dll`: the client
- `CortisolLauncher.exe`: GUI launcher, injects the `Cortisol.dll` next to it
- `CortisolInjector.exe`: command line, `CortisolInjector status|inject|uninject <Cortisol.dll>`

Start Minecraft, then inject. Inject installs the patched Chams materials into the game's material folder first
(the stock files stay untouched). Right Shift opens the menu.

macOS: `cmake -S . -B build && cmake --build build` builds `Cortisol.app`, which cross-builds the Windows client and
injector and runs them under Blockintosh.

## Layout

```
Binaries/26.71/windows/offsets/   addresses, field layouts and fingerprints for 1.26.71.1
src/engine/       SDK: game state (ECS components, actors, world, network, UI) and hooks with shared listeners
src/modules/      the modules, one folder each: Module.hpp/.cpp (settings) + Hook.cpp (logic)
src/rendering/    overlay, click GUI, HUD, world projection, entity mask (ShaderESP)
src/client/       commands, friends, macros, profiles
src/platform/     Windows input, logs, config files, DLL entry
launcher/         launcher, injector, Chams material installer
tools/chams/      shader compiler and the script that embeds the shaders
```

The DLL checks every hook site's fingerprint at load. Modules whose sites don't match the running game are turned
off, and it refuses to load when shared hooks differ.

## License

OpenCortisol's original code is available under the [PolyForm Noncommercial License 1.0.0](LICENSE).
The license permits use, modification, and redistribution for the purposes it lists. Other commercial
use requires separate permission from the rights holders.

Third-party code and fonts retain their own licenses. See the notices in [libraries](libraries),
[the font directory](src/rendering/ui/assets/fonts), [the shader tools](tools/chams/LICENSE.dxbc),
and [the launcher](launcher/chams/LICENSE.json). Replay Studio uses libjpeg-turbo and is based in part
on the work of the Independent JPEG Group.
