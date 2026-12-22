#!/usr/bin/env python3
"""Fetch what the repository leaves out: the engine libraries, Python and Blender's data.

Usage: python tools/get_binaries.py [--upstream CLONE] [--apk FILE]

Files that already exist are kept, so the versions changed for this app win.
Downloads about 1 GB unless both options point to local copies.
"""
import argparse
import hashlib
import shutil
import subprocess
import tarfile
import tempfile
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = "https://github.com/dshawshank/APP-android_arm64.git"
COMMIT = "1ebb8f4fafd55bd9e6b75e9c7dc1c9af0388c260"
APK = "https://github.com/dshawshank/APP-android_arm64/releases/download/v0.0.5/blender.on.Android.v0.0.5.apk"
ENGINE_SHA256 = "689004fb1e255820ae8d0b07390e177b21c7baa6334c3ff2fa885d04692e7741"
LIBS = ROOT / "app/src/main/jniLibs/arm64-v8a"
ASSETS = ROOT / "blender-data/src/main/assets"
# Newer in the release than in the published source.
FROM_APK = (
    "libIex-3_0_d.so", "libOpenImageIO.so", "libOpenImageIO_Util.so", "libblender.so", "libc++_shared.so",
    "libcrypto.so", "libgmp.so", "libgmpxx.so", "libopenvdb.so", "libssl.so",
)
# Android only installs libraries named lib*.so, and the engine needs three that are not. The new
# names are equally long, so that nothing inside libblender.so moves.
RENAMED = {
    "hdTiny.so": "libhdT.so",
    "sdrGlslfx.so": "libsdrGls.so",
    "usdShaders.so": "libusdShad.so",
}
ASSETS_FROM_APK = (
    "4.0/config/datafiles/locale/languages",
    "scripts/startup/bl_ui/space_topbar.py",
)


def save(target, data):
    if not target.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)


def from_apk(path):
    with zipfile.ZipFile(path) as apk:
        engine = apk.read("lib/arm64-v8a/libblender.so")
        if hashlib.sha256(engine).hexdigest() != ENGINE_SHA256:
            raise SystemExit("libblender.so is not the v0.0.5 release this app is made for")
        save(LIBS / "libblender.so", engine)
        for name in FROM_APK:
            save(LIBS / name, apk.read("lib/arm64-v8a/" + name))
        for name in ASSETS_FROM_APK:
            save(ASSETS / name, apk.read("assets/" + name))


def from_upstream(clone):
    folders = {
        "OBlender/app/src/main/jniLibs/arm64-v8a/": LIBS,
        "OBlender/OBLFiles/src/main/assets/": ASSETS,
    }
    # Read from the commit, not from the working folder, which may have been changed.
    process = subprocess.Popen(
        ["git", "-C", str(clone), "archive", "--format=tar", COMMIT, *folders], stdout=subprocess.PIPE)
    with tarfile.open(fileobj=process.stdout, mode="r|") as archive:
        for member in archive:
            for prefix, target in folders.items():
                if member.isfile() and member.name.startswith(prefix):
                    save(target / member.name[len(prefix):], archive.extractfile(member).read())
    if process.wait():
        raise SystemExit("git archive failed")


def rename_libraries():
    engine = LIBS / "libblender.so"
    data = engine.read_bytes()
    for old, new in RENAMED.items():
        before, after = (b"\0" + name.encode() + b"\0" for name in (old, new))
        assert len(before) == len(after)
        if data.count(before) == 1 and data.count(after) == 0:
            data = data.replace(before, after)
        elif data.count(before) != 0 or data.count(after) != 1:
            raise SystemExit("Unexpected references to " + old + " in libblender.so")
    if data != engine.read_bytes():
        engine.write_bytes(data)
    for old, new in RENAMED.items():
        if (LIBS / old).exists():
            (LIBS / old).replace(LIBS / new)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--upstream", type=Path, help="existing clone of " + REPO)
    parser.add_argument("--apk", type=Path, help="the v0.0.5 APK, already downloaded")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as temp:
        apk = args.apk or Path(temp) / "v005.apk"
        if not args.apk:
            print("Downloading", APK)
            with urllib.request.urlopen(APK) as source, open(apk, "wb") as file:
                shutil.copyfileobj(source, file)
        from_apk(apk)
        clone = args.upstream or Path(temp) / "upstream"
        if not args.upstream:
            print("Downloading", REPO)
            subprocess.run(["git", "init", "-q", str(clone)], check=True)
            # Only the files of this commit, without the history.
            subprocess.run(["git", "-C", str(clone), "fetch", "--depth", "1", REPO, COMMIT], check=True)
        from_upstream(clone)
    rename_libraries()
    print("Done:", len(list(LIBS.glob("*.so"))), "libraries")


if __name__ == "__main__":
    main()
