"""Build test programs with the installed MSVC."""
import json
import os
import pathlib
import subprocess

from image import ROOT

OUT = ROOT / "build/decomp"
VSWHERE = r"C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"


def vcvars(name):
    """The path of a batch file such as `vcvars64.bat` in the first Visual Studio that is found."""
    found = subprocess.check_output([VSWHERE, "-all", "-products", "*", "-requires",
                                     "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                     "-property", "installationPath"], text=True).splitlines()
    return pathlib.Path(found[0]) / "VC/Auxiliary/Build" / name


def run(arch, line):
    """Runs one command line in build/decomp with the compiler set up for `arch`, "32" or "64".
    Ends the program with the command's output when it fails."""
    OUT.mkdir(parents=True, exist_ok=True)
    # One script per program, so tests can run side by side.
    script = OUT / f"run-{arch}-{line.partition('/Fe:')[2].partition('.')[0]}.cmd"
    script.write_text(f'@call "{vcvars(f"vcvars{arch}.bat")}" >nul\n@{line}\n')
    done = subprocess.run(["cmd", "/c", str(script)], cwd=OUT, capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(done.stdout + done.stderr)


def song_program(name):
    """Builds a test program from `decomp/tests/<name>.cpp` and the decompiled code of a song, song.cpp.
    Returns its path."""
    tests, objects = ROOT / "decomp/tests", OUT / name
    objects.mkdir(parents=True, exist_ok=True)
    run("32", f'cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /permissive /fp:strict /bigobj /MP "{tests / name}.cpp" "{tests}\\song.cpp" '
              f'"{ROOT}\\port\\library.cpp" /Fo"{objects}\\\\" /Fe:{name}.exe /link bcrypt.lib')
    return OUT / f"{name}.exe"


def game_data():
    """The environment for a program that reads the game data, with the folders of private/paths.json."""
    return dict(os.environ, **json.loads((ROOT / "private/paths.json").read_text(encoding="utf-8")))
