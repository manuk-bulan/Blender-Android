# SPDX-License-Identifier: GPL-2.0-or-later
"""First-start preferences for Blender Android. Each is applied once; later changes by the user are kept."""

import bpy

RESOLUTION_SCALE = 1.3
UNDO_STEPS = 10
UNDO_MEMORY_MB = 256


def _set_scale(preferences):
    preferences.view.ui_scale = RESOLUTION_SCALE


def _limit_undo(preferences):
    # Without a limit, undo can fill the memory of a phone. A value chosen by the user stays.
    edit = preferences.edit
    if edit.undo_steps == 32:
        edit.undo_steps = UNDO_STEPS
    if edit.undo_memory_limit == 0:
        edit.undo_memory_limit = UNDO_MEMORY_MB


# The file that marks each as done must keep its name.
DEFAULTS = {
    "android_defaults_1.txt": _set_scale,
    "android_defaults_2.txt": _limit_undo,
}


def _apply():
    import os
    import traceback
    try:
        folder = bpy.utils.user_resource('CONFIG', create=True)
        if not folder:
            return
        markers = [os.path.join(folder, name) for name in DEFAULTS]
        new = [(marker, apply) for marker, apply in zip(markers, DEFAULTS.values()) if not os.path.exists(marker)]
        if not new:
            return
        for _, apply in new:
            apply(bpy.context.preferences)
        bpy.ops.wm.save_userpref()
        for marker, _ in new:
            with open(marker, "w", encoding="utf-8") as file:
                file.write("done\n")
    except Exception:
        traceback.print_exc()
    # Returning None ends the timer.


def register():
    # Once the window exists, because changing the scale redraws it.
    if not bpy.app.timers.is_registered(_apply):
        bpy.app.timers.register(_apply, first_interval=0.5, persistent=True)


def unregister():
    if bpy.app.timers.is_registered(_apply):
        bpy.app.timers.unregister(_apply)
