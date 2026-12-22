"""Imports real FBX files the way a phone sees them.

Usage: blender --background --factory-startup --python-exit-code 1 --python test_fbx_textures.py
Set BLENDER_SYSTEM_SCRIPTS to blender-data/src/main/assets/scripts to test this app's scripts.
"""
import os
import shutil
import tempfile
from pathlib import Path

import bpy
import bpy_extras.image_utils

assert "blender-data" in bpy_extras.image_utils.__file__.replace("\\", "/"), "not testing this app's scripts"


def clean():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def make_fbx(folder, texture_rel):
    """A cube whose texture lies at texture_rel, seen from the folder of the FBX."""
    clean()
    folder.mkdir(parents=True)
    texture = Path(os.path.normpath(folder / texture_rel))
    texture.parent.mkdir(parents=True, exist_ok=True)
    image = bpy.data.images.new("skin", 8, 8)
    image.filepath_raw, image.file_format = str(texture), 'PNG'
    image.save()
    bpy.ops.mesh.primitive_cube_add()
    material = bpy.data.materials.new("m")
    material.use_nodes = True
    node = material.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    material.node_tree.links.new(node.outputs[0], material.node_tree.nodes["Principled BSDF"].inputs[0])
    bpy.context.object.data.materials.append(material)
    bpy.ops.export_scene.fbx(filepath=str(folder / "model.fbx"), path_mode='RELATIVE')
    return folder / "model.fbx", texture


def load(fbx):
    clean()
    assert bpy.ops.import_scene.fbx(filepath=str(fbx)) == {'FINISHED'}
    assert [o.type for o in bpy.context.scene.objects] == ['MESH'], "model missing"
    images = [n.image for m in bpy.data.materials for n in m.node_tree.nodes if n.type == 'TEX_IMAGE']
    assert len(images) == 1
    return bpy.path.abspath(images[0].filepath), images[0].has_data or images[0].size[0] == 8


with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as temp:
    temp = Path(os.path.realpath(temp))
    fbx, texture = make_fbx(temp / "pc/a/b/c/model", "../../../art/skin.png")
    emulated = temp / "phone/storage/emulated"
    listdir = os.listdir

    def android_listdir(path="."):
        if os.path.normcase(os.path.realpath(path)) == os.path.normcase(str(emulated)):
            raise FileNotFoundError(2, "No such file or directory", path)
        return listdir(path)

    os.listdir = android_listdir
    places = ("Download/Raw Files", "Download", ".", "Download/A/B/C/D", "Blender/Documents")
    for number, place in enumerate(places):
        folder = Path(os.path.normpath(emulated / "0" / place)) / ("" if place == "." else "")
        folder.mkdir(parents=True, exist_ok=True)
        target = folder / "model.fbx"
        shutil.copy(fbx, target)
        print("PLACE", place)
        _path, found = load(target)
        assert not found, "no texture on the phone, yet the model must load"
        shutil.copy(texture, folder / "SKIN.png" if number % 2 else folder / "skin.png")
        path, found = load(target)
        assert found and Path(path).parent == folder, "texture next to the FBX: " + path
        for name in ("SKIN.png", "skin.png"):
            (folder / name).unlink(missing_ok=True)
        (folder / "textures").mkdir()
        shutil.copy(texture, folder / "textures/skin.png")
        bpy_extras.image_utils._search_cache.clear()
        path, found = load(target)
        assert found and Path(path).parent.name == "textures", "texture in a subfolder: " + path
        shutil.rmtree(folder / "textures")
        target.unlink()
    bpy_extras.image_utils._search_cache.clear()
    shutil.copytree(temp / "pc", emulated / "0/Download/copied")
    path, found = load(emulated / "0/Download/copied/a/b/c/model/model.fbx")
    assert found and Path(path).resolve().parent.name == "art", "same folders as on the PC: " + path
    clean()
print("fbx textures: ok")
