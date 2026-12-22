# SPDX-License-Identifier: GPL-2.0-or-later
"""
Compiled Python modules (.so, .pyd) in add-ons on the shared storage.

Android does not run code from the shared storage, so modules made for this device are copied to
the app's private folder first. Modules made for another system are never loaded: a Python version
of the same module is used if there is one, otherwise the import fails with a clear message.
"""

import os
import struct
import sys
from importlib.machinery import (
    BYTECODE_SUFFIXES,
    SOURCE_SUFFIXES,
    ExtensionFileLoader,
    FileFinder,
    ModuleSpec,
    SourceFileLoader,
    SourcelessFileLoader,
)

_SUFFIXES = (".so", ".pyd")
_PYTHON = "%d%d" % sys.version_info[:2]
_ELF_AARCH64 = 183


class WrongPlatformError(ImportError):
    """A compiled module that cannot run here. The message is meant for the user."""


def incompatible(filepath):
    """What the compiled module was made for, or an empty string when it is made for this device."""
    import re
    try:
        with open(filepath, "rb") as file:
            header = file.read(20)
    except OSError as ex:
        return str(ex)
    if header[:2] == b"MZ":
        return "Windows"
    if header[:4] in {b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe"}:
        return "macOS"
    if len(header) < 20 or header[:4] != b"\x7fELF":
        return "an unknown system"
    if header[4] != 2 or struct.unpack_from("<H", header, 18)[0] != _ELF_AARCH64:
        return "another processor"
    name = os.path.basename(filepath)
    if "linux" in name and "android" not in name:
        return "desktop Linux"
    version = re.search(r"\.(?:cpython-|cp)(\d+)", name)
    if version and version[1] != _PYTHON:
        return "another Python version"
    return ""


def _message(name, system):
    return (
        "%s is made for %s and cannot run on this phone. "
        "The add-on needs the .py source of this module, or a build for Android arm64 with Python %d.%d"
        % (name, system, *sys.version_info[:2])
    )


def wrong_platform_files(folder):
    """Compiled modules below a folder that cannot run here and have no Python version next to them."""
    result = []
    for dirpath, _dirnames, filenames in os.walk(folder):
        names = set(filenames)
        usable = {
            name.partition(".")[0] for name in filenames
            if name.endswith((".py", ".pyc")) or
            (name.endswith(_SUFFIXES) and not incompatible(os.path.join(dirpath, name)))
        }
        result += [
            os.path.join(dirpath, name) for name in sorted(names)
            if name.endswith(_SUFFIXES) and name.partition(".")[0] not in usable
        ]
    return result


class _NativeLoader(ExtensionFileLoader):
    def __init__(self, fullname, source, private_dir):
        import hashlib
        with open(source, "rb") as file:
            data = file.read()
        folder = os.path.join(private_dir, hashlib.sha256(data).hexdigest()[:16])
        target = os.path.join(folder, os.path.basename(source))
        if not os.path.exists(target):
            os.makedirs(folder, exist_ok=True)
            with open(target + ".part", "wb") as file:
                file.write(data)
            os.replace(target + ".part", target)
        super().__init__(fullname, target)
        self._source = source

    def exec_module(self, module):
        super().exec_module(module)
        module.__file__ = self._source  # Add-ons look for their own files next to it.


class _WrongPlatformLoader:
    def __init__(self, name, system):
        self._text = _message(name, system)

    def create_module(self, spec):
        raise WrongPlatformError(self._text, name=spec.name)

    def exec_module(self, module):
        raise WrongPlatformError(self._text, name=module.__name__)


class _Finder(FileFinder):
    private_dir = ""

    def __init__(self, path):
        super().__init__(
            path, (SourceFileLoader, SOURCE_SUFFIXES), (SourcelessFileLoader, BYTECODE_SUFFIXES))
        self._native_time = -1
        self._native_files = {}

    def invalidate_caches(self):
        super().invalidate_caches()
        self._native_time = -1

    def _compiled(self, tail):
        try:
            time = os.stat(self.path).st_mtime
            if time != self._native_time:
                files = {}
                for name in sorted(os.listdir(self.path)):
                    if name.endswith(_SUFFIXES):
                        files.setdefault(name.partition(".")[0], []).append(name)
                self._native_time, self._native_files = time, files
        except OSError:
            return ()
        return self._native_files.get(tail, ())

    def find_spec(self, fullname, target=None):
        spec = super().find_spec(fullname, target)
        if spec is not None and spec.loader is not None and spec.submodule_search_locations is not None:
            return spec  # A package.
        names = self._compiled(fullname.rpartition(".")[2])
        problems = []
        for name in names:
            filepath = os.path.join(self.path, name)
            system = incompatible(filepath)
            if not system:
                loader = _NativeLoader(fullname, filepath, self.private_dir)
                native = ModuleSpec(fullname, loader, origin=loader.path)
                native.has_location = True
                return native
            problems.append((name, system))
        if problems and (spec is None or spec.loader is None):
            return ModuleSpec(fullname, _WrongPlatformLoader(*problems[0]))
        return spec


def install(addons_dir, private_dir):
    """Handle imports from the shared storage. Call before the add-ons are loaded."""
    import shutil

    if any(getattr(hook, "android_native_modules", False) for hook in sys.path_hooks):
        return
    shutil.rmtree(private_dir, ignore_errors=True)  # Copies from the last session.
    _Finder.private_dir = private_dir
    roots = tuple(os.path.join(os.path.normpath(root), "") for root in (addons_dir, "/storage"))

    def hook(path):
        if not os.path.join(os.path.normpath(path), "").startswith(roots) or not os.path.isdir(path):
            raise ImportError("not on the shared storage", path=path)
        return _Finder(path)

    hook.android_native_modules = True
    sys.path_hooks.insert(0, hook)
    sys.path_importer_cache.clear()
