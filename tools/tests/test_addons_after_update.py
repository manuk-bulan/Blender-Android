#!/usr/bin/env python3
"""Runs the real start-up code of addon_utils.py with a stand-in for Blender."""
import importlib.util
import os
import sys
import tempfile
import types
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[2] / "blender-data/src/main/assets/scripts/modules/addon_utils.py"


class Addons(list):
    def new(self):
        self.append(types.SimpleNamespace(module=""))
        return self[-1]

    def get(self, name):
        return next((a for a in self if a.module == name), None)

    def __contains__(self, name):
        return self.get(name) is not None


def start(config, saved, install_id, can_save=True, bundled=("cycles", "io_scene_fbx")):
    """One start of the app. Returns the add-ons that were turned on; `saved` is userpref.blend."""
    addons = Addons(types.SimpleNamespace(module=name) for name in saved)
    timers = []

    def save_userpref():
        if not can_save:
            raise RuntimeError("cannot save")
        saved[:] = [a.module for a in addons]

    bpy = types.ModuleType("bpy")
    bpy.context = types.SimpleNamespace(preferences=types.SimpleNamespace(addons=addons))
    bpy.path = types.SimpleNamespace(module_names=lambda path: [(n, "") for n in bundled] if path == "SYS" else [])
    bpy.utils = types.SimpleNamespace(
        user_resource=lambda kind, create=False: config, _sys_path_ensure_append=lambda path: None,
        script_paths=lambda subdir, user_pref=True, use_user=True: ["SYS"] if subdir == "addons" else [])
    bpy.ops = types.SimpleNamespace(wm=types.SimpleNamespace(save_userpref=save_userpref))
    bpy.app = types.SimpleNamespace(timers=types.SimpleNamespace(register=lambda f, **_: timers.append(f)))
    sys.modules["bpy"] = bpy
    os.environ["BLENDER_ANDROID_INSTALL_ID"] = install_id
    spec = importlib.util.spec_from_file_location("addon_utils_test", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    enabled = []
    module.enable = enabled.append
    module._initialize()
    for timer in timers:
        timer()
    return enabled


def main():
    sys.dont_write_bytecode = True
    base = ["cycles", "io_scene_fbx"]
    with tempfile.TemporaryDirectory() as config:
        saved = base + ["my_addon"]
        assert start(config, saved, "1") == base, "off after the update"
        assert saved == base, "also off in Preferences"
        saved.append("my_addon")  # The user turns it on again.
        for _ in range(3):
            assert start(config, saved, "1") == base + ["my_addon"], "stays on when reopened"
        assert start(config, saved, "2", can_save=False) == base, "off after the next update"
        assert start(config, saved, "2") == base, "still off when saving had failed"
        saved.append("my_addon")
        assert start(config, saved, "2") == base + ["my_addon"]
        assert start(config, saved, "3", bundled=()) == base + ["my_addon"], "never turns off Blender's own"
    print("add-ons after update: ok")


if __name__ == "__main__":
    main()
