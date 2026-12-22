"""Installs and enables add-ons with compiled modules, the way the phone does.

Usage: see "Uji di Blender PC" in docs/BUILD.md. Extra add-on archives can follow after "--".
"""
import os
import struct
import sys
import tempfile
import zipfile
from pathlib import Path

import bpy
import addon_utils
import android_native_modules as native

INFO = 'bl_info = {"name": "%s", "blender": (3, 0, 0), "category": "Object"}\n'
WINDOWS = b"MZ" + bytes(200)
ANDROID = b"\x7fELF\x02\x01\x01" + bytes(9) + struct.pack("<HH", 3, 183) + bytes(100)
addons = Path(os.environ["BLENDER_ANDROID_ADDONS"])
REGISTER = "def register(): pass\ndef unregister(): pass\n"


def install(name, files):
    archive = Path(temp) / (name + ".zip")
    with zipfile.ZipFile(archive, "w") as file:
        for path, data in files.items():
            file.writestr(name + "/" + path, data)
    return install_zip(archive)


def install_zip(archive):
    assert bpy.ops.preferences.addon_install(filepath=str(archive)) == {'FINISHED'}


def listed():
    return {mod.__name__ for mod in addon_utils.modules()}


def enable(name):
    try:
        bpy.ops.preferences.addon_enable(module=name)
    except RuntimeError as ex:
        return str(ex)
    return ""


with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as temp:
    init = "from . import core\n" + REGISTER
    install("only_windows", {"__init__.py": INFO % "A" + "\n" + init, "core.pyd": WINDOWS})
    assert "only_windows" in listed(), "must be shown in the list"
    error = enable("only_windows")
    assert "core.pyd is made for Windows" in error and "Traceback" not in error, error
    assert "only_windows" not in bpy.context.preferences.addons

    install("with_source", {"__init__.py": INFO % "B" + "\n" + init, "core.pyd": WINDOWS, "core.py": "value = 1\n"})
    assert not enable("with_source")
    assert sys.modules["with_source.core"].value == 1
    assert not native.wrong_platform_files(addons / "with_source")

    optional = "try:\n    from . import core\nexcept ImportError:\n    core = None\n" + REGISTER
    install("optional_part", {"__init__.py": INFO % "C" + "\n" + optional, "core.cp311-win_amd64.pyd": WINDOWS})
    assert not enable("optional_part"), "an optional compiled part must not stop the add-on"

    # Made for this phone, under either name. It is copied out of the shared storage before loading.
    install("for_android", {"__init__.py": INFO % "D" + "\n" + REGISTER, "one.pyd": ANDROID, "two.so": ANDROID,
                            "three.cpython-39-aarch64-linux-android.so": ANDROID})
    finder = sys.path_importer_cache.get(str(addons / "for_android")) or native._Finder(str(addons / "for_android"))
    for name in ("one", "two"):
        spec = finder.find_spec("for_android." + name)
        assert isinstance(spec.loader, native._NativeLoader)
        assert Path(spec.origin).read_bytes() == ANDROID and not spec.origin.startswith(str(addons))
    assert isinstance(finder.find_spec("for_android.three").loader, native._WrongPlatformLoader)
    assert finder.find_spec("for_android.four") is None

    for archive in sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ():
        before = listed()
        install_zip(archive)
        for name in listed() - before:
            print("ARCHIVE", name, "| listed | enable:", enable(name) or "ok")
print("compiled add-ons: ok")
