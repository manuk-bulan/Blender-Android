"""Runs the real first-start preferences. Usage: see docs/BUILD.md (Blender 3.6 for PC)."""
import importlib.util
import os
from pathlib import Path

import bpy

SCRIPT = Path(__file__).resolve().parents[2] / "blender-data/src/main/assets/scripts/startup/android_defaults.py"
spec = importlib.util.spec_from_file_location("android_defaults_test", SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
folder = Path(bpy.utils.user_resource('CONFIG', create=True))
assert os.environ.get("BLENDER_USER_CONFIG") and folder.samefile(os.environ["BLENDER_USER_CONFIG"]), "use a test folder"


def start(done, scale, steps, limit):
    for name in module.DEFAULTS:
        (folder / name).unlink(missing_ok=True)
    for name in done:
        (folder / name).write_text("")
    (folder / "userpref.blend").unlink(missing_ok=True)
    preferences = bpy.context.preferences
    preferences.view.ui_scale, preferences.edit.undo_steps, preferences.edit.undo_memory_limit = scale, steps, limit
    module._apply()
    assert all((folder / name).exists() for name in module.DEFAULTS)
    saved = (folder / "userpref.blend").exists()
    return round(preferences.view.ui_scale, 2), preferences.edit.undo_steps, preferences.edit.undo_memory_limit, saved


one, two = module.DEFAULTS
assert start([], 1.0, 32, 0) == (1.3, 10, 256, True), "new installation"
assert start([one], 1.1, 32, 0) == (1.1, 10, 256, True), "update keeps the user's scale"
assert start([one], 1.3, 50, 512) == (1.3, 50, 512, True), "update keeps the user's undo"
assert start([one, two], 1.3, 32, 0) == (1.3, 32, 0, False), "later changes are kept"
print("first-start preferences: ok")
