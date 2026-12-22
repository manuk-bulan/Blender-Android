"""Copies the source to the public repository and releases the APK there.

python tools/release.py            source, and a new release of the version in app/build.gradle
python tools/release.py --push     source and guide only
python tools/release.py --replace  source, and new files in the release that already exists
"""
import argparse, hashlib, io, json, os, re, subprocess, sys, tempfile, urllib.error, urllib.request, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PUBLIC = ROOT.parent / "Blender-Android"
APK = ROOT.parent / "outputapk/Blender Android.apk"
REPO = "manuk-bulan/Blender-Android"
API = "https://api.github.com/repos/" + REPO
SIGNER = "e855ba391c6c4ff832a6e33dbc56913359532db22cdc29e928b912c42e51052c"
PRIVATE = re.compile(rb"[\w.+-]+@gmail\.com|C:[\\/]+Users[\\/]+Admin|gh[pousr]_\w{20}|github_pat_\w{20}|PRIVATE KEY[-]{5}", re.I)
PRIVATE_NAME = re.compile(r"(^|/)keystore/|\.(jks|apk|so|zip)$|local\.properties$|CLAUDE\.md$")
NOT_PUBLIC = "CLAUDE.md"


def run(*command, **options):
    return subprocess.run(command, check=True, text=True, encoding="utf-8", **options)


def git(where, *arguments, **options):
    return run("git", "-C", str(where), *arguments, capture_output=True, **options).stdout.strip()


def check_private(commit):
    archive = subprocess.run(["git", "-C", str(PUBLIC), "archive", "--format=zip", commit],
                             check=True, capture_output=True).stdout
    with zipfile.ZipFile(io.BytesIO(archive)) as files:
        for name in files.namelist():
            if PRIVATE_NAME.search(name) or PRIVATE.search(files.read(name)):
                sys.exit("Must not be published: " + name)


def push_source():
    """One commit with the same files. The history of the private repository stays there."""
    if git(ROOT, "status", "--porcelain"):
        sys.exit("Commit the changes first")
    git(ROOT, "push", "-q", "origin", "HEAD:main")
    if git(PUBLIC, "status", "--porcelain"):
        sys.exit("Unexpected changes in %s" % PUBLIC)
    git(PUBLIC, "fetch", "-q", "origin", "main")
    parent = git(PUBLIC, "rev-parse", "FETCH_HEAD")
    if parent != git(PUBLIC, "rev-parse", "HEAD"):
        sys.exit("The public repository was edited elsewhere. Copy the changes here, then run "
                 "git merge --ff-only origin/main in %s" % PUBLIC)
    git(PUBLIC, "fetch", "-q", "--no-tags", str(ROOT), "HEAD")
    with tempfile.TemporaryDirectory() as folder:
        index = {**os.environ, "GIT_INDEX_FILE": str(Path(folder) / "index")}
        git(PUBLIC, "read-tree", "FETCH_HEAD", env=index)
        git(PUBLIC, "rm", "-q", "--cached", "--ignore-unmatch", NOT_PUBLIC, env=index)
        tree = git(PUBLIC, "write-tree", env=index)
    if tree != git(PUBLIC, "rev-parse", parent + "^{tree}"):
        commit = git(PUBLIC, "commit-tree", tree, "-p", parent, "-m", git(ROOT, "log", "-1", "--format=%B"))
        check_private(commit)
        git(PUBLIC, "push", "-q", "origin", commit + ":refs/heads/main")
        parent = commit
    git(PUBLIC, "reset", "-q", "--hard", parent)
    print("source in both repositories", parent[:7])
    return parent


def token():
    """The login git itself uses for this account. Never printed or stored."""
    answer = run("git", "credential", "fill", capture_output=True,
                 input="protocol=https\nhost=github.com\npath=%s.git\nusername=manuk-bulan\n\n" % REPO).stdout
    return dict(line.split("=", 1) for line in answer.splitlines() if "=" in line)["password"]


def api(method, url, body=None, kind="application/json", length=None):
    headers = {"Authorization": "Bearer " + token(), "Accept": "application/vnd.github+json", "Content-Type": kind}
    if length is not None:
        headers["Content-Length"] = str(length)
    data = json.dumps(body).encode() if isinstance(body, dict) else body
    request = urllib.request.Request(url, data, headers, method=method)
    with urllib.request.urlopen(request, timeout=900) as answer:
        text = answer.read()
    return json.loads(text) if text else None


def existing(tag):
    return next((r for r in api("GET", API + "/releases?per_page=100") if r["tag_name"] == tag), None)


def upload(release, name, path, kind):
    for asset in release["assets"]:
        if asset["name"] == name:
            with open(path, "rb") as file:
                if asset.get("digest") == "sha256:" + sha256(file):
                    return print("already there", name)
            api("DELETE", asset["url"])
    with open(path, "rb") as file:
        url = "https://uploads.github.com/repos/%s/releases/%d/assets?name=%s" % (REPO, release["id"], name)
        api("POST", url, file, kind, path.stat().st_size)
    print("uploaded", name)


def sha256(stream):
    digest = hashlib.sha256()
    for block in iter(lambda: stream.read(1 << 20), b""):
        digest.update(block)
    return digest.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--push", action="store_true")
    parser.add_argument("--replace", action="store_true")
    args = parser.parse_args()
    if args.push:
        return push_source()

    version = re.search(r'versionName "([^"]+)"', (ROOT / "app/build.gradle").read_text(encoding="utf-8"))[1]
    changes = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    section = re.search(r"^## %s\n(.*?)(?=^## |\Z)" % re.escape(version), changes, re.M | re.S)
    notes = re.findall(r"^- (.+)$", section[1], re.M) if section else []
    if not notes:
        sys.exit("CHANGELOG.md has no entry for " + version)
    checked = run(sys.executable, str(ROOT / "tools/check_apk.py"), str(APK), capture_output=True).stdout
    if SIGNER not in checked:
        sys.exit("The APK is not signed with the release key")
    with open(APK, "rb") as file:
        digest = sha256(file)

    tag, name = "v" + version, "Blender-Android-v%s.apk" % version
    release = existing(tag)
    if release and not release["draft"] and not args.replace:
        sys.exit(tag + " is already released; use --replace to change its files")
    commit = push_source()
    if release:
        git(PUBLIC, "push", "-q", "--force", "origin", commit + ":refs/tags/" + tag)
    fields = {"tag_name": tag, "target_commitish": commit, "name": "Blender Android " + version,
              "body": "## Yang baru\n\n%s\n\n## Unduh\n\nAmbil `%s` di bawah. Perlu Android 9 atau lebih baru, 64-bit.\n\n"
                      "SHA-256: `%s`\n\nLisensi GNU GPL. Kode sumbernya ada di repo ini, pada tag `%s`."
                      % ("\n".join("- " + n for n in notes), name, digest, tag)}
    # A draft until every file is there: phones ask for the latest release.
    release = api("PATCH", release["url"], fields) if release else api("POST", API + "/releases", {**fields, "draft": True})
    info = ROOT / "app/build/update.json"
    plain = [n.replace("`", "") for n in notes]
    info.write_text(json.dumps({"version": version, "notes": plain}, ensure_ascii=False, indent=1), encoding="utf-8")
    upload(release, name, APK, "application/vnd.android.package-archive")
    upload(release, "update.json", info, "application/json")
    release = api("PATCH", release["url"], {"draft": False, "make_latest": "true"})

    # As a phone sees it, without a login.
    base = "https://github.com/%s/releases/" % REPO
    with urllib.request.urlopen(base + "latest/download/update.json", timeout=60) as answer:
        assert json.load(answer)["version"] == version
    with urllib.request.urlopen(base + "download/%s/%s" % (tag, name), timeout=60) as answer:
        assert sha256(answer) == digest, "the download differs from the APK"
    print("released", release["html_url"])


if __name__ == "__main__":
    try:
        main()
    except urllib.error.HTTPError as error:
        sys.exit("GitHub: %s %s" % (error, error.read().decode()[:400]))
