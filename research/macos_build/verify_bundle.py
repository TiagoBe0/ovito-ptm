"""Check the Mach-O files and symlinks before sealing the internal arm64 bundle."""

import plistlib
import re
import subprocess
import sys
from pathlib import Path

SYSTEM_PATHS = ("/usr/lib/", "/System/Library/")
DYLIB_LOADS = {
    "LC_LOAD_DYLIB", "LC_LOAD_WEAK_DYLIB", "LC_REEXPORT_DYLIB",
    "LC_LOAD_UPWARD_DYLIB", "LC_LAZY_LOAD_DYLIB",
}


def run(*args):
    return subprocess.check_output(args, text=True)


def version(value):
    return tuple(int(part) for part in value.split(".")) + (0,) * (2 - value.count("."))


def load_commands(path):
    output = run("otool", "-arch", "arm64", "-l", str(path))
    for block in re.split(r"(?m)^Load command \d+\n", output)[1:]:
        fields = {}
        for line in block.splitlines():
            parts = line.strip().split(maxsplit=1)
            if len(parts) == 2:
                name, value = parts
                fields[name] = value.rsplit(" (offset ", 1)[0]
        yield fields


def resolve(path, binary, executable):
    if path.startswith("@loader_path/"):
        return binary.parent / path.removeprefix("@loader_path/")
    if path.startswith("@executable_path/"):
        return executable.parent / path.removeprefix("@executable_path/")
    raise ValueError(f"{binary}: unsupported runtime path {path}")


def main(app, target_version):
    app = app.resolve(strict=True)
    with (app / "Contents/Info.plist").open("rb") as plist:
        info = plistlib.load(plist)
    if info["LSMinimumSystemVersion"] != target_version:
        raise ValueError(f"Unexpected minimum macOS version: {info['LSMinimumSystemVersion']}")
    executable = app / "Contents/MacOS" / info["CFBundleExecutable"]
    plugin = app / "Contents/PlugIns/platforms/libqcocoa.dylib"
    for required in (executable, plugin):
        if not required.is_file():
            raise ValueError(f"Missing {required}")

    binaries = {}
    for path in sorted(app.rglob("*")):
        if path.is_symlink():
            if not path.resolve(strict=True).is_relative_to(app):
                raise ValueError(f"{path}: symlink points outside the bundle")
        elif path.is_file() and "Mach-O" in run("file", "-b", str(path)):
            if "arm64" not in run("lipo", "-archs", str(path)).split():
                raise ValueError(f"{path}: missing arm64 slice")
            binaries[path] = list(load_commands(path))

    if executable not in binaries or plugin not in binaries:
        raise ValueError("The executable and Cocoa plugin must both be Mach-O binaries")

    binary_minimums = []
    for binary, commands in binaries.items():
        for command in commands:
            if command["cmd"] in {"LC_BUILD_VERSION", "LC_VERSION_MIN_MACOSX"}:
                minimum = command.get("minos", command.get("version"))
                binary_minimums.append((binary, minimum))

            if command["cmd"] == "LC_RPATH":
                path = command["path"]
                if not path.startswith(SYSTEM_PATHS) and not resolve(path, binary, executable).resolve().is_relative_to(app):
                    raise ValueError(f"{binary}: RPATH points outside bundle: {path}")

            if command["cmd"] in DYLIB_LOADS:
                name = command["name"]
                if name.startswith(SYSTEM_PATHS):
                    continue
                if name.startswith("@rpath/"):
                    # The dyld runpath stack also contains paths from loading binaries.
                    # BundleUtilities rewrites bundled imports to concrete bundle-relative
                    # paths, so a leftover @rpath import is worth investigating.
                    raise ValueError(f"{binary}: unresolved runpath import {name}")
                dependency = resolve(name, binary, executable).resolve()
                if not dependency.is_relative_to(app) or dependency not in binaries:
                    raise ValueError(f"{binary}: missing bundled library {name}")

    effective_minimum = target_version
    required_binary = None
    for binary, minimum in binary_minimums:
        if version(minimum) > version(effective_minimum):
            effective_minimum = minimum
            required_binary = binary

    if effective_minimum != info["LSMinimumSystemVersion"]:
        info["LSMinimumSystemVersion"] = effective_minimum
        with (app / "Contents/Info.plist").open("wb") as plist:
            plistlib.dump(info, plist, sort_keys=False)
        print(f"Updated bundle minimum to macOS {effective_minimum} (required by {required_binary.name})")

    print(f"Checked {len(binaries)} Mach-O files in {app.name} for arm64 and macOS {effective_minimum}")


if __name__ == "__main__":
    main(Path(sys.argv[1]), sys.argv[2])
