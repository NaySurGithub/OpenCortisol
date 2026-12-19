"""Build-only shader compilation. No compiler or Python is shipped in the launcher."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--tool", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--wine", default=os.environ.get("CORTISOL_WINE", ""))
    parser.add_argument("--wine-prefix", default=os.environ.get("CORTISOL_WINEPREFIX", ""))
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    args.output.parent.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, WINEDEBUG="-all", MVK_CONFIG_LOG_LEVEL="0")
    wine = args.wine
    if os.name != "nt" and not wine:
        wine = shutil.which("wine")
        if not wine:
            for directory in (Path("/Applications"), Path.home() / "Applications", Path.home() / "Downloads"):
                for app in sorted(directory.glob("Blockintosh*.app")):
                    candidate = app / "Contents/Resources/backend/runtime/wine/bin/wine"
                    if candidate.is_file():
                        wine = str(candidate)
                        break
                if wine:
                    break
        if not wine:
            parser.error("set CORTISOL_WINE to a Wine executable for build-time shader compilation")
    if args.wine_prefix:
        env["WINEPREFIX"] = str(Path(args.wine_prefix).resolve())
    elif wine and "WINEPREFIX" not in env:
        prefixes = Path.home() / "Library/Application Support/BedrockOnMacOS/default/prefixes"
        installed = list(prefixes.glob("*/system.reg"))
        if installed:
            env["WINEPREFIX"] = str(max(installed, key=lambda p: p.stat().st_mtime).parent)

    def windows_path(path):
        path = str(path.resolve())
        return "Z:" + path.replace("/", "\\") if wine else path

    output = ["#pragma once\n#include <array>\n#include <string_view>\nnamespace cortisol::launcher::chams::assets {\n"]
    sources = {"effect": root / "src/modules/visual/chams/shaders/Chams.hlsl",
               "mask": root / "src/rendering/entityMask/shaders/Mask.hlsl"}
    jobs = []
    for kind, source in sources.items():
        digest = hashlib.sha256(source.read_bytes()).hexdigest()
        for index in range(64):
            destination = args.output.parent / f"{kind}_{index}_{digest[:12]}.dxbc"
            jobs.append('\t'.join([windows_path(source), windows_path(destination), str(index), "64",
                                   windows_path(destination.with_suffix('.asm'))]))
    manifest = args.output.parent / "compile.tsv"
    manifest.write_text('\n'.join(jobs) + '\n')
    command = [windows_path(args.tool), "--batch", windows_path(manifest)]
    if wine:
        command.insert(0, wine)
    subprocess.run(command, env=env, check=True)
    for kind, source in sources.items():
        digest = hashlib.sha256(source.read_bytes()).hexdigest()
        output.append(f'inline constexpr std::string_view {kind}_hash = "{digest}";\n')
        names = []
        for index in range(64):
            destination = args.output.parent / f"{kind}_{index}_{digest[:12]}.dxbc"
            name = f"{kind}_{index}"
            names.append(name)
            binary = destination.read_bytes()
            output.append(f'inline constexpr char {name}[] =\n')
            for at in range(0, len(binary), 64):
                output.append('"' + ''.join(f"\\x{byte:02x}" for byte in binary[at:at+64]) + '"\n')
            output.append(';\n')
        output.append(f"inline constexpr std::array<std::string_view, 64> {kind}{{{{\n")
        output.extend(f"std::string_view({name}, sizeof({name}) - 1),\n" for name in names)
        output.append("}};\n")
    overlay = (root / "src/rendering/entityMask/shaders/Overlay.hlsl").read_bytes()
    output.append('inline constexpr std::string_view overlay =\n')
    for at in range(0, len(overlay), 64):
        output.append('"' + ''.join(f"\\x{byte:02x}" for byte in overlay[at:at+64]) + '"\n')
    output.append(';\n')
    notices = (root / 'tools/chams/LICENSE.dxbc').read_bytes() + b'\n\n' + (root / 'launcher/chams/LICENSE.json').read_bytes()
    output.append('inline constexpr std::string_view notices = "' + ''.join(f"\\x{byte:02x}" for byte in notices) + '";\n}\n')
    temporary = args.output.with_suffix(".new")
    temporary.write_text(''.join(output))
    temporary.replace(args.output)


if __name__ == "__main__":
    main()
