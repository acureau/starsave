#!/usr/bin/env python3
"""Deploy and verify the DLLs and plugins used by the Starsave Windows build."""
from __future__ import annotations

import pathlib
import shutil
import subprocess
import sys

WINDOWS_DLLS = {
    "advapi32.dll",
    "api-ms-win-core-synch-l1-2-0.dll",
    "api-ms-win-core-winrt-l1-1-0.dll",
    "api-ms-win-core-winrt-string-l1-1-0.dll",
    "authz.dll",
    "comdlg32.dll",
    "d3d11.dll",
    "d3d9.dll",
    "dcomp.dll",
    "dwrite.dll",
    "dwmapi.dll",
    "dxgi.dll",
    "gdi32.dll",
    "imm32.dll",
    "kernel32.dll",
    "mpr.dll",
    "msvcrt.dll",
    "netapi32.dll",
    "ole32.dll",
    "oleaut32.dll",
    "shcore.dll",
    "shell32.dll",
    "shlwapi.dll",
    "user32.dll",
    "userenv.dll",
    "uxtheme.dll",
    "version.dll",
    "winmm.dll",
    "ws2_32.dll",
    "wtsapi32.dll",
}


def imports(binary: pathlib.Path) -> list[str]:
    output = subprocess.check_output(["objdump", "-p", str(binary)], text=True)
    return [
        line.split("DLL Name:", 1)[1].strip().lower()
        for line in output.splitlines()
        if "DLL Name:" in line
    ]


def deploy(stage: pathlib.Path, qt: pathlib.Path, compiler: pathlib.Path) -> None:
    search_dirs = [qt / "bin", compiler]
    available = {
        path.name.lower(): path
        for directory in search_dirs
        for path in directory.glob("*.dll")
    }

    # Qt's Windows platform plugin is essential. Offscreen is used by CLI tests.
    for plugin in [
        "platforms/qwindows.dll",
        "platforms/qoffscreen.dll",
        "styles/qwindowsvistastyle.dll",
    ]:
        source = qt / "plugins" / plugin
        if not source.is_file():
            if plugin == "platforms/qwindows.dll":
                raise RuntimeError(f"Windows platform plugin is missing: {source}")
            continue
        destination = stage / plugin
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination)

    # Import tables are resolved recursively, including compiler runtime DLLs.
    pending = [stage / "Starsave.exe", *stage.rglob("*.dll")]
    seen = set()
    while pending:
        binary = pending.pop()
        if binary in seen:
            continue
        seen.add(binary)
        for name in imports(binary):
            source = available.get(name)
            if source is None:
                # Remaining imports are supplied by Windows itself.
                print(f"System import: {name}")
                continue
            destination = stage / source.name
            if not destination.exists():
                print(f"Deploying {source.name}")
                shutil.copy2(source, destination)
            pending.append(destination)

    (stage / "qt.conf").write_text("[Paths]\nPlugins=.\n", encoding="utf-8")


def verify(stage: pathlib.Path) -> None:
    """Fail if a bundled binary imports a DLL that is neither bundled nor a system DLL."""
    bundled = {path.name.lower() for path in stage.rglob("*.dll")}
    for binary in [stage / "Starsave.exe", *stage.rglob("*.dll")]:
        for name in imports(binary):
            if name not in bundled and name not in WINDOWS_DLLS:
                raise RuntimeError(f"{binary.name} imports missing DLL: {name}")
    print("All bundled PE imports are satisfied")


if len(sys.argv) == 3 and sys.argv[1] == "--verify":
    verify(pathlib.Path(sys.argv[2]))
elif len(sys.argv) == 4:
    deploy(*map(pathlib.Path, sys.argv[1:]))
else:
    raise SystemExit(f"usage: {sys.argv[0]} STAGE QT_DIR COMPILER_DIR | --verify STAGE")
