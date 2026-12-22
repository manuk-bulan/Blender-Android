#!/usr/bin/env python3
"""Ubah file .py menjadi .so untuk Blender Android (ARM64, Python 3.11). Untuk add-on apa saja.

Taruh file ini satu folder dengan file .py yang mau diubah, lalu klik 2x.
Hasilnya ada di folder "hasil_so". File asli tidak diubah.

Kalau ditaruh di dalam folder add-on (yang ada __init__.py-nya), subfolder add-on itu ikut diubah.
__init__.py sendiri tetap .py, karena Blender membaca info add-on dari sana.

Perlu di PC: Android NDK (dari Android Studio). Cython dan header Python diambil otomatis.
"""
import ast
import hashlib
import io
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import tokenize
import traceback
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUTPUT = "hasil_so"
SKIP = {"__init__.py", "setup.py", "BUILD_SO.py", "build_addon_so.py"}
CACHE = Path(os.environ.get("LOCALAPPDATA") or Path.home() / ".cache") / "BlenderAndroidSO"
PYTHON_URL = "https://www.python.org/ftp/python/3.11.4/Python-3.11.4.tgz"
PYTHON_SHA256 = "85c37a265e5c9dd9f75b35f954e31fbfc10383162417285e30ad25cc073a0d63"
LIBPYTHON = "app/src/main/jniLibs/arm64-v8a/libcpython.so"

# Python's own configuration for 64-bit Android; only what its headers use.
PYCONFIG = """\
#ifndef Py_PYCONFIG_H
#define Py_PYCONFIG_H
#define ALIGNOF_LONG 8
#define ALIGNOF_SIZE_T 8
#define ALIGNOF_MAX_ALIGN_T 16
#define HAVE_DYNAMIC_LOADING 1
#define HAVE_PTHREAD_H 1
#define HAVE_STDDEF_H 1
#define HAVE_SYS_TIME_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_UNISTD_H 1
#define HAVE_WCHAR_H 1
#define HAVE_SSIZE_T 1
#define PTHREAD_KEY_T_IS_COMPATIBLE_WITH_INT 1
#define Py_ENABLE_SHARED 1
#define SIZEOF_DOUBLE 8
#define SIZEOF_FLOAT 4
#define SIZEOF_FPOS_T 8
#define SIZEOF_INT 4
#define SIZEOF_LONG 8
#define SIZEOF_LONG_DOUBLE 16
#define SIZEOF_LONG_LONG 8
#define SIZEOF_OFF_T 8
#define SIZEOF_PID_T 4
#define SIZEOF_PTHREAD_KEY_T 4
#define SIZEOF_PTHREAD_T 8
#define SIZEOF_SHORT 2
#define SIZEOF_SIZE_T 8
#define SIZEOF_TIME_T 8
#define SIZEOF_UINTPTR_T 8
#define SIZEOF_VOID_P 8
#define SIZEOF_WCHAR_T 4
#define SIZEOF__BOOL 1
#define STDC_HEADERS 1
#define WITH_DOC_STRINGS 1
#define WITH_PYMALLOC 1
#endif
"""


class Problem(Exception):
    """Sesuatu yang bisa diperbaiki pengguna."""


def find_ndk():
    roots = [os.environ.get(name) for name in ("ANDROID_NDK_HOME", "ANDROID_NDK_ROOT")]
    for sdk in (os.environ.get("ANDROID_HOME"), os.environ.get("ANDROID_SDK_ROOT"),
                Path(os.environ.get("LOCALAPPDATA", "")) / "Android/Sdk", Path.home() / "Android/Sdk"):
        folder = Path(sdk) / "ndk" if sdk else None
        if folder and folder.is_dir():
            roots += sorted(folder.iterdir(), key=lambda p: [int(n) for n in re.findall(r"\d+", p.name)], reverse=True)
    exe = ".exe" if os.name == "nt" else ""
    for root in filter(None, roots):
        for tools in Path(root).glob("toolchains/llvm/prebuilt/*/bin"):
            if (tools / ("clang" + exe)).exists():
                return tools / ("clang" + exe), tools / ("llvm-readelf" + exe)
    raise Problem("Android NDK tidak ditemukan.\n"
                  "Buka Android Studio > SDK Manager > SDK Tools, centang 'NDK (Side by side)', lalu Apply.")


def find_cython():
    """Perintah untuk menjalankan Cython 3, dipasang ke folder sendiri kalau belum ada."""
    own = CACHE / "cython"
    for extra in ("", str(own)):
        env = dict(os.environ, PYTHONPATH=extra) if extra else dict(os.environ)
        done = subprocess.run([sys.executable, "-c", "import Cython; print(Cython.__version__)"],
                              env=env, capture_output=True, text=True)
        if done.returncode == 0 and int(done.stdout.split(".")[0]) >= 3:
            return env
        if not extra and not own.exists():
            print("Cython belum ada, memasang...")
            subprocess.run([sys.executable, "-m", "pip", "install", "--quiet", "--target", str(own), "cython==3.2.4"])
    raise Problem("Cython tidak bisa dipasang. Periksa internet, lalu coba lagi.")


def find_headers():
    folder = CACHE / "python-3.11.4"
    if not (folder / "pyconfig.h").exists():
        print("Mengunduh header Python 3.11.4 (26 MB, sekali saja)...")
        try:
            with urllib.request.urlopen(PYTHON_URL, timeout=60) as source:
                data = source.read()
        except OSError as ex:
            raise Problem("Header Python tidak bisa diunduh. Periksa internet, lalu coba lagi.\n%s" % ex)
        if hashlib.sha256(data).hexdigest() != PYTHON_SHA256:
            raise Problem("Unduhan header Python rusak. Coba lagi.")
        prefix = "Python-3.11.4/Include/"
        with tarfile.open(fileobj=io.BytesIO(data)) as archive:
            for member in archive:
                if member.isfile() and member.name.startswith(prefix):
                    target = folder / member.name[len(prefix):]
                    target.parent.mkdir(parents=True, exist_ok=True)
                    target.write_bytes(archive.extractfile(member).read())
        (folder / "pyconfig.h").write_text(PYCONFIG)  # Terakhir: tanda bahwa isinya lengkap.
    return folder


def find_libpython():
    """Python di dalam Blender Android, untuk memastikan semua fungsi yang dipakai memang ada."""
    saved = CACHE / "libcpython.so"
    for parent in HERE.parents:
        for project in (parent, parent / "Blender-Native-Android"):
            if (project / LIBPYTHON).exists():
                shutil.copyfile(project / LIBPYTHON, saved)
                return saved
    if saved.exists():
        return saved
    raise Problem("libcpython.so tidak ditemukan.\nJalankan sekali dari folder di dalam BLENDERRUSH, "
                  "setelah itu bisa dari folder mana saja.")


def run(command, **options):
    done = subprocess.run([str(part) for part in command], capture_output=True, text=True,
                          encoding="utf-8", errors="replace", **options)
    if done.returncode:
        raise Problem((done.stderr + done.stdout).strip()[-3000:])
    return done.stdout


# Fungsi yang dipanggil Blender dari properti, dengan jumlah argumennya.
CALLBACKS = {"update": 2, "items": 2, "get": 1, "set": 2, "poll": 2, "search": 3}


# Ditambahkan di akhir modul: Blender hanya menerima class yang method-nya fungsi Python asli.
CLASS_FIX = '''
def _fix_blender_classes_(names):
    import bpy

    def python_function(func):
        code = func.__code__
        count, only = code.co_argcount, code.co_kwonlyargcount
        args, keywords = code.co_varnames[:count], code.co_varnames[count:count + only]
        defaults, kwdefaults = func.__defaults__ or (), func.__kwdefaults__ or {}
        space = {"_func_": func, "_default_": defaults, "_kwdefault_": kwdefaults}
        first = count - len(defaults)
        head = [a if n < first else "%s=_default_[%d]" % (a, n - first) for n, a in enumerate(args)]
        call = list(args)
        if code.co_flags & 4:
            head.append("*_args_")
            call.append("*_args_")
        elif only:
            head.append("*")
        head += ["%s=_kwdefault_[%r]" % (k, k) if k in kwdefaults else k for k in keywords]
        call += ["%s=%s" % (k, k) for k in keywords]
        if code.co_flags & 8:
            head.append("**_kwargs_")
            call.append("**_kwargs_")
        result = eval("lambda %s: _func_(%s)" % (", ".join(head), ", ".join(call)), space)
        result.__name__, result.__qualname__ = func.__name__, func.__qualname__
        result.__doc__, result.__module__ = func.__doc__, func.__module__
        return result

    def compiled(value):
        return type(value).__name__ == "cython_function_or_method"

    for value in list(names.values()):
        if isinstance(value, type) and issubclass(value, bpy.types.bpy_struct):
            for cls in value.__mro__:
                for name, item in list(vars(cls).items()):
                    if compiled(item):
                        setattr(cls, name, python_function(item))
                    elif isinstance(item, (classmethod, staticmethod)) and compiled(item.__func__):
                        setattr(cls, name, type(item)(python_function(item.__func__)))


_fix_blender_classes_(globals())
del _fix_blender_classes_
'''


def python_function(arguments):
    """Kode yang membungkus fungsi hasil kompilasi dengan fungsi Python asli, yang diminta Blender."""
    return 'eval("lambda %s: f(%s)", {"f": f})' % (arguments, arguments)


def for_blender(text):
    """
    Sesuaikan kode supaya tetap diterima Blender setelah dikompilasi. Nomor baris tidak berubah.

    - "nama: StringProperty()" di dalam class disimpan Cython sebagai teks, jadi nilainya dibuat langsung.
    - "update=", "@persistent", dan method class Blender harus berupa fungsi Python asli.
    """
    changes = []  # (baris, kolom awal, baris, kolom akhir, pengganti)

    def wrap(node, before, after):
        changes.append((node.lineno, node.col_offset, node.lineno, node.col_offset, before))
        changes.append((node.end_lineno, node.end_col_offset, node.end_lineno, node.end_col_offset, after))

    def name_of(node):
        return node.attr if isinstance(node, ast.Attribute) else getattr(node, "id", "")

    tree = ast.parse(text)
    for node in ast.walk(tree):
        if isinstance(node, ast.Call) and name_of(node.func).endswith("Property"):
            for keyword in node.keywords:
                if keyword.arg in CALLBACKS and not isinstance(keyword.value, (ast.List, ast.Tuple, ast.Constant)):
                    names = ", ".join("abc"[:CALLBACKS[keyword.arg]])
                    wrap(keyword.value, "(lambda f: %s if callable(f) else f)(" % python_function(names), ")")
        elif isinstance(node, ast.FunctionDef):
            for decorator in node.decorator_list:
                if name_of(decorator) == "persistent":
                    wrap(decorator, "(lambda f: ", "(%s))" % python_function("*a"))
        elif isinstance(node, ast.ClassDef):
            fields = [f for f in node.body if isinstance(f, ast.AnnAssign) and isinstance(f.target, ast.Name)]
            if not any(isinstance(f.annotation, ast.Call) for f in fields):
                continue
            for number, field in enumerate(fields):
                name, last = field.target.id, field.annotation
                start = "" if number else "__annotations__ = {}; "
                changes.append((field.lineno, field.col_offset, last.lineno, last.col_offset,
                                start + '__annotations__["%s"] = (' % name))
                if field.value:
                    changes.append((last.end_lineno, last.end_col_offset, field.value.lineno, field.value.col_offset,
                                    "); %s = (" % name))
                    last = field.value
                changes.append((last.end_lineno, last.end_col_offset, field.end_lineno, field.end_col_offset, ")"))

    data = [line.encode() for line in text.split("\n")]  # Kolom dihitung dalam byte.
    for line, column, end_line, end_column, new in sorted(changes, key=lambda change: change[:4], reverse=True):
        rest = data[end_line - 1][end_column:]
        # Kalau beberapa baris digabung, sisakan sambungan baris supaya nomor baris berikutnya tetap.
        data[line - 1] = data[line - 1][:column] + new.encode() + b"\\\n" * (end_line - line) + rest
        for number in range(line, end_line):
            data[number] = None
    result = b"\n".join(line for line in data if line is not None).decode()
    uses_blender = any(
        isinstance(node, ast.Import) and any(alias.name.partition(".")[0] == "bpy" for alias in node.names) or
        isinstance(node, ast.ImportFrom) and (node.module or "").partition(".")[0] in {"bpy", "bpy_extras"}
        for node in ast.walk(tree))
    if uses_blender and any(isinstance(node, ast.ClassDef) and node.bases for node in ast.walk(tree)):
        result += "\n" + CLASS_FIX
    return result


def build(source, output, tools):
    clang, readelf, cython_env, headers, libpython = tools
    name = source.stem
    if not (name.isidentifier() and name.isascii()):
        raise Problem("Nama file hanya boleh huruf, angka, dan garis bawah, dan tidak diawali angka.")
    try:
        with tokenize.open(source) as file:
            text = for_blender(file.read())
    except (SyntaxError, UnicodeDecodeError) as ex:
        raise Problem("File .py ini ada kesalahan: %s" % ex)
    with tempfile.TemporaryDirectory() as temp:
        # Dikerjakan di salinan, supaya alamat folder di PC ini tidak ikut masuk ke hasil.
        (Path(temp) / source.name).write_text(text, encoding="utf-8")
        # annotation_typing: petunjuk tipe seperti "x: float" tidak boleh mengubah cara kerja kode.
        run([sys.executable, "-m", "cython", "-3", "--no-docstrings", "-X", "annotation_typing=False",
             "-o", name + ".c", source.name], cwd=temp, env=cython_env)
        run([clang, "--target=aarch64-linux-android28", "-shared", "-fPIC", "-O2", "-w", "-DNDEBUG",
             "-fvisibility=hidden", "-I", headers, name + ".c", libpython, "-lm",
             "-Wl,--no-undefined", "-Wl,-z,max-page-size=16384", "-Wl,-soname," + name + ".so", "-s",
             "-o", name + ".so"], cwd=temp)
        result = Path(temp) / (name + ".so")
        info = run([readelf, "-h", "-d", "--dyn-syms", result])
        needed = set(re.findall(r"\(NEEDED\).*\[(.+)\]", info))
        if "AArch64" not in info or not re.search(r"\sPyInit_%s\b" % name, info) \
                or not needed <= {"libcpython.so", "libm.so", "libdl.so", "libc.so"}:
            raise Problem("Hasil build tidak sesuai: " + ", ".join(sorted(needed)))
        output.mkdir(parents=True, exist_ok=True)
        target = output / result.name
        shutil.copyfile(result, target)
    return target


def find_sources(folder):
    """File .py di folder ini. Di dalam paket Python, subpaketnya juga."""
    sources = [p for p in sorted(folder.glob("*.py")) if p.name not in SKIP and p != Path(__file__).resolve()]
    if (folder / "__init__.py").exists():
        for path in sorted(folder.iterdir()):
            if path.name != OUTPUT and (path / "__init__.py").exists():
                sources += find_sources(path)
    return sources


def main():
    folder = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else HERE
    sources = find_sources(folder)
    if not sources:
        raise Problem("Tidak ada file .py lain di folder ini:\n%s" % folder)
    print("Folder: %s\n%d file akan diubah menjadi .so. File besar bisa makan waktu 1-2 menit.\n"
          % (folder, len(sources)))
    CACHE.mkdir(parents=True, exist_ok=True)
    tools = (*find_ndk(), find_cython(), find_headers(), find_libpython())
    output = folder / OUTPUT

    failed, addons = [], []
    with ThreadPoolExecutor(2) as pool:
        jobs = [(s, pool.submit(build, s, output / s.parent.relative_to(folder), tools)) for s in sources]
        for source, job in jobs:
            name = source.relative_to(folder).with_suffix(".so")
            try:
                print("  OK     %-32s %5d KB" % (name, job.result().stat().st_size / 1024))
                if re.search(rb"^bl_info\s*=", source.read_bytes(), re.MULTILINE):
                    addons.append(source.name)
            except Problem as ex:
                failed.append(source.name)
                (output / name).unlink(missing_ok=True)  # Hasil lama jangan dikira baru.
                print("  GAGAL  %s\n%s\n" % (source.relative_to(folder), ex))

    if addons:
        print("\nCATATAN: %s berisi bl_info. Blender hanya menampilkan add-on yang punya bl_info di file .py,\n"
              "jadi tetap sediakan satu file .py berisi bl_info yang memanggil .so-nya." % ", ".join(addons))
    print("\nBerhasil: %d   Gagal: %d\nHasil ada di: %s" % (len(sources) - len(failed), len(failed), output))
    return 1 if failed else 0


if __name__ == "__main__":
    try:
        code = main()
    except Problem as ex:
        print("\nTIDAK BISA LANJUT: %s" % ex)
        code = 1
    except Exception:
        traceback.print_exc()
        code = 1
    try:
        input("\nTekan Enter untuk menutup...")
    except EOFError:
        pass  # Dijalankan tanpa jendela.
    sys.exit(code)
