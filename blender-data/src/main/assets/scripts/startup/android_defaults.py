# SPDX-License-Identifier: GPL-2.0-or-later
"""First-start preferences for Blender Android. Applied once; later changes by the user are kept."""

import bpy

RESOLUTION_SCALE = 1.3
MARKER = "android_defaults_1.txt"


def _apply():
    import os
    import traceback
    try:
        folder = bpy.utils.user_resource('CONFIG', create=True)
        marker = os.path.join(folder, MARKER) if folder else ""
        if marker and not os.path.exists(marker):
            bpy.context.preferences.view.ui_scale = RESOLUTION_SCALE
            bpy.ops.wm.save_userpref()
            with open(marker, "w", encoding="utf-8") as file:
                file.write("resolution scale set\n")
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
