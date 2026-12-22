#!/usr/bin/env python3
"""Check a finished APK. Usage: python tools/check_apk.py APK [--sdk ANDROID_SDK]"""
import argparse
import os
import re
import struct
import subprocess
import sys
import zipfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIBS = ROOT / "app/src/main/jniLibs/arm64-v8a"
MAX_MB = 250
# Called by name from native code; a rename would crash the app at start.
CALLED_BY_NAME = (
    "showWindow", "GetAsyncKeyState", "SetValue", "getClipboard", "putClipboard", "SetCursorPosition",
    "isInBottomLeft", "GetDPI", "showGuideDialogIfNeeded", "onTouchCursor", "onTouchMode", "getStorageList",
)

# Part of Android itself.
SYSTEM = {"libEGL.so", "libGLESv1_CM.so", "libGLESv2.so", "libGLESv3.so", "libOpenSLES.so", "libandroid.so", "libc.so",
          "libdl.so", "libjnigraphics.so", "liblog.so", "libm.so", "libz.so"}


def needed_by(data):
    """Names of the libraries that a 64-bit ELF file loads."""
    start, count = struct.unpack_from("<Q", data, 32)[0], struct.unpack_from("<H", data, 56)[0]
    segments = [struct.unpack_from("<IIQQQQQQ", data, start + 56 * i) for i in range(count)]
    position = next(s[2] for s in segments if s[0] == 2)
    entries = []
    while (entry := struct.unpack_from("<qQ", data, position))[0]:
        entries.append(entry)
        position += 16
    address = dict(entries)[5]
    strings = next(s[2] + address - s[3] for s in segments if s[0] == 1 and s[3] <= address < s[3] + s[5])
    names = [strings + value for tag, value in entries if tag == 1]
    return [data[n:data.index(b"\0", n)].decode() for n in names]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("apk", type=Path)
    parser.add_argument("--sdk", type=Path, default=os.environ.get("ANDROID_HOME") or
                        Path(os.environ.get("LOCALAPPDATA", "")) / "Android/Sdk")
    args = parser.parse_args()
    failed = []

    def check(name, ok, detail=""):
        print("ok    " if ok else "FAILED", name, detail)
        if not ok:
            failed.append(name)

    gradle = (ROOT / "app/build.gradle").read_text(encoding="utf-8")
    expected = {key: re.search(key + r'\s+"?([^"\s]+)', gradle)[1]
                for key in ("applicationId", "versionCode", "versionName")}
    size = args.apk.stat().st_size / 1e6
    check("size", size < MAX_MB, "%.0f MB" % size)

    with zipfile.ZipFile(args.apk) as apk:
        check("archive intact", apk.testzip() is None)
        packed = {Path(i.filename).name: i for i in apk.infolist() if i.filename.startswith("lib/")}
        check("libraries compressed", all(i.compress_type for i in packed.values()))
        source = {p.name: zlib.crc32(p.read_bytes()) for p in LIBS.glob("*.so")}
        wrong = [n for n, crc in source.items() if n not in packed or packed[n].CRC != crc]
        check("libraries unchanged", bool(source) and not wrong, "%d %s" % (len(source), wrong))
        # Android skips other names when it unpacks the libraries, and Blender then cannot start.
        installed = {n for n in packed if re.fullmatch(r"lib.*\.so", n)}
        check("library names", installed == set(packed), str(sorted(set(packed) - installed) or ""))
        missing = {n for lib in installed for n in needed_by(apk.read(packed[lib]))} - installed - SYSTEM
        check("needed libraries present", not missing, str(sorted(missing) or ""))
        check("touch layer", "libblendertouch.so" in packed)
        dex = b"".join(apk.read(n) for n in apk.namelist() if re.fullmatch(r"classes\d*\.dex", n))
        missing = [n for n in CALLED_BY_NAME if b"\0" + bytes([len(n)]) + n.encode() + b"\0" not in dex
                   and bytes([len(n)]) + n.encode() + b"\0" not in dex]
        check("methods called by the engine", not missing, str(missing or ""))
        names = set(apk.namelist())
        needed = ["assets/scripts/startup/android_defaults.py", "assets/scripts/modules/addon_utils.py",
                  "assets/scripts/startup/bl_operators/userpref.py", "assets/scripts/modules/bpy/path.py",
                  "assets/scripts/modules/android_native_modules.py",
                  "assets/scripts/modules/bpy_extras/image_utils.py", "assets/python/lib/python3.11/os.py"]
        check("Blender data", all(n in names for n in needed))
        for name in needed[:-1]:
            local = ROOT / "blender-data/src/main" / name
            check("current " + Path(name).name, apk.read(name) == local.read_bytes())

    tools = sorted((args.sdk / "build-tools").glob("*"))[-1]
    exe = ".exe" if os.name == "nt" else ""
    badging = subprocess.run([tools / ("aapt2" + exe), "dump", "badging", args.apk],
                             capture_output=True, text=True, encoding="utf-8").stdout
    info = dict(re.findall(r"(\w+)='([^']*)'", badging.splitlines()[0])) if badging else {}
    check("identity", (info.get("name"), info.get("versionCode"), info.get("versionName")) ==
          tuple(expected.values()), str(tuple(expected.values())))
    java = Path(os.environ["JAVA_HOME"]) / "bin" / ("java" + exe) if "JAVA_HOME" in os.environ else "java"
    signed = subprocess.run([java, "-jar", tools / "lib/apksigner.jar", "verify", "--print-certs", args.apk],
                            capture_output=True, text=True)
    signer = re.search(r"certificate DN: (.*)", signed.stdout)
    digest = re.search(r"SHA-256 digest: (\w+)", signed.stdout)
    check("signature", signed.returncode == 0,
          "%s %s" % (signer[1], digest[1]) if signer and digest else signed.stderr[:200])
    aligned = subprocess.run([tools / ("zipalign" + exe), "-c", "-p", "4", args.apk], capture_output=True)
    check("alignment", aligned.returncode == 0)
    sys.exit("Failed: " + ", ".join(failed) if failed else 0)


if __name__ == "__main__":
    main()
