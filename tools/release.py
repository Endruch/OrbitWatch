#!/usr/bin/env python3
"""The files of a release, one part at a time, by docs/releases.md. Nothing is published: the commands for that are printed.

  release.py status       every part: its last release, what changed since, the next tag
  release.py firmware     the watch's firmware, v0.13
  release.py app          the phone's app, app-v0.2
  release.py themes       all the themes with their catalog, themes-1
  release.py faces        all the faces, faces-1
  release.py watchapps    all the watch's apps, watchapps-1

Built from a clean copy of the last commit, never from the folder's own files. The result is in build/release/<tag>/."""
import argparse, hashlib, io, json, os, re, shutil, subprocess, sys, tarfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "build", "release")
PACKAGES = {"themes": "themes", "faces": "faces", "watchapps": "apps"}
PARTS = {
    "firmware": ("v", ["firmware/OrbitWatch", "firmware/build.sh", "firmware/fqbn.txt"], "OrbitWatch"),
    "app": ("app-v", ["android", "faces", "apps", "themes", "tools/orbit.py", "firmware/OrbitWatch/src"], "OrbitWatch for Android"),
    "themes": ("themes-", ["themes"], "Themes"),
    "faces": ("faces-", ["faces"], "Faces"),
    "watchapps": ("watchapps-", ["apps"], "Watch apps"),
}
HEAD = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short", "HEAD"], check=True, capture_output=True, text=True).stdout.strip()
SDK = os.path.expanduser("~/Library/Android/sdk")


def git(*a):
    return subprocess.run(["git", "-C", ROOT, *a], check=True, capture_output=True, text=True).stdout.strip()


def number(tag, prefix):
    return tuple(int(x) for x in tag[len(prefix):].split("."))


def tags(part):
    prefix = PARTS[part][0]
    found = [t for t in git("tag").split() if re.fullmatch(re.escape(prefix) + r"\d+(\.\d+)*", t)]
    return sorted(found, key=lambda t: number(t, prefix))


def show(ref, path):
    r = subprocess.run(["git", "-C", ROOT, "show", f"{ref}:{path}"], capture_output=True, text=True)
    return r.stdout if r.returncode == 0 else ""


def pick(pattern, text):
    m = re.search(pattern, text)
    return m.group(1) if m else ""


def version(part, ref):
    if part == "firmware":
        return pick(r'#define FIRMWARE "([\d.]+)"', show(ref, "firmware/OrbitWatch/OrbitWatch.ino"))
    return pick(r'versionName = "([\d.]+)"', show(ref, "android/app/build.gradle.kts"))


def code(ref):
    return int(pick(r"versionCode = (\d+)", show(ref, "android/app/build.gradle.kts")) or 0)


def next_tag(part):
    prefix, old = PARTS[part][0], tags(part)
    if part in PACKAGES:
        return prefix + str(number(old[-1], prefix)[0] + 1 if old else 1)
    return prefix + version(part, HEAD)


def manifests(folder, ref):
    names = subprocess.run(["git", "-C", ROOT, "ls-tree", "--name-only", ref, folder + "/"], capture_output=True, text=True).stdout.split()
    return {n: json.loads(m) for n in names if (m := show(ref, n + "/manifest.json"))}


def sources(path, man):
    return [path] + (["faces/" + man["face"]] if man.get("face") else [])


def changed(since, paths):
    return git("diff", "--name-only", since, HEAD, "--", *paths).split("\n") if since else []


def problems(part):
    old, tag, found = tags(part), next_tag(part), []
    last = old[-1] if old else None
    if part in PACKAGES:
        now = manifests(PACKAGES[part], HEAD)
        was = manifests(PACKAGES[part], last) if last else {}
        for path, man in now.items():
            before = was.get(path)
            if before and any(changed(last, sources(path, man))) and man["version"] <= before["version"]:
                found.append(f"{path}: changed since {last}, its version is still {man['version']}")
    else:
        prefix = PARTS[part][0]
        if last and number(tag, prefix) <= number(last, prefix):
            found.append(f"the version is {tag[len(prefix):]}, {last} is released: raise it first")
        if part == "app" and last and code(HEAD) <= code(last):
            found.append(f"versionCode is {code(HEAD)}, as in {last} or lower: raise it first")
    return found


def status():
    for part, (_, paths, _) in PARTS.items():
        old = tags(part)
        last = old[-1] if old else None
        n = len([x for x in changed(last, paths) if x])
        print(f"{part:10} last {last or '-':12} next {next_tag(part):12} {str(n) + ' files changed' if last else 'never released'}")
        for p in problems(part):
            print(f"           {p}")


def clean_copy(folder):
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    blob = subprocess.run(["git", "-C", ROOT, "archive", HEAD], check=True, capture_output=True).stdout
    with tarfile.open(fileobj=io.BytesIO(blob)) as t:
        t.extractall(folder, filter="data")


def sha256(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def firmware(src, out, tag):
    subprocess.run(["sh", os.path.join(src, "firmware", "build.sh")], check=True)
    for n in ("OrbitWatch.ino.bootloader.bin", "OrbitWatch.ino.partitions.bin", "boot_app0.bin", "OrbitWatch.ino.bin"):
        shutil.copy(os.path.join(src, "firmware", "build", n), out)
    return ("Firmware for Waveshare ESP32-S3-Touch-AMOLED-2.06.\n\nFlash with esptool:\n\n    esptool.py --chip esp32s3 write_flash "
            "0x0 OrbitWatch.ino.bootloader.bin 0x8000 OrbitWatch.ino.partitions.bin 0xe000 boot_app0.bin 0x10000 OrbitWatch.ino.bin\n")


def app(src, out, tag):
    env = dict(os.environ)
    env.setdefault("ANDROID_HOME", SDK)
    subprocess.run(["sh", "gradlew", "assembleRelease"], cwd=os.path.join(src, "android"), env=env, check=True)
    built = os.path.join(src, "android", "app", "build", "outputs", "apk", "release")
    apk = [n for n in os.listdir(built) if n.endswith(".apk")]
    if len(apk) != 1:
        raise SystemExit(f"one apk expected in {built}: {apk}")
    name = f"OrbitWatch-{tag[len('app-v'):]}.apk"
    to = os.path.join(out, name)
    tools = os.path.join(env["ANDROID_HOME"], "build-tools")
    newest = max(os.listdir(tools), key=lambda v: [int(x) for x in re.findall(r"\d+", v)])
    signer = os.path.join(tools, newest, "apksigner")
    if "unsigned" in apk[0]:
        subprocess.run([os.path.join(tools, newest, "zipalign"), "-f", "-P", "16", "4", os.path.join(built, apk[0]), to], check=True)
        subprocess.run([signer, "sign", "--ks", os.path.expanduser("~/.android/debug.keystore"), "--ks-pass", "pass:android",
                        "--ks-key-alias", "androiddebugkey", "--v4-signing-enabled", "false", to], check=True)
    else:
        shutil.copy(os.path.join(built, apk[0]), to)
    subprocess.run([signer, "verify", to], check=True)
    return f"OrbitWatch for Android 13 and newer (arm64, x86_64).\n\nInstall {name}. It is signed with a development key.\n"


def packages(part, src, out, tag):
    sys.path.insert(0, os.path.join(src, "tools"))
    import orbit
    items, folder = [], os.path.join(src, PACKAGES[part])
    for n in sorted(os.listdir(folder)):
        path = os.path.join(folder, n)
        if not os.path.isfile(os.path.join(path, "manifest.json")):
            continue
        with open(os.path.join(path, "manifest.json")) as f:
            man = json.load(f)
        _, blob, _ = orbit.pack(path)
        file = f"{man['id']}-{man['version']}.owp"
        with open(os.path.join(out, file), "wb") as f:
            f.write(blob)
        item = {k: man[k] for k in ("id", "name", "version", "engine")}
        item.update(file=file, size=len(blob), sha256=hashlib.sha256(blob).hexdigest())
        if os.path.isfile(os.path.join(path, "banner.jpg")):
            item["banner"] = f"{man['id']}-{man['version']}.jpg"
            shutil.copy(os.path.join(path, "banner.jpg"), os.path.join(out, item["banner"]))
        items.append(item)
    if len({i["id"] for i in items}) != len(items):
        raise SystemExit("two packages have the same id")
    with open(os.path.join(out, "catalog.json"), "w") as f:
        json.dump({"catalog": 1, "type": {"watchapps": "app"}.get(part, part[:-1]), "release": tag, "packages": items}, f, indent=1)
        f.write("\n")
    return "Installed from the phone's app. Engine is the least the watch's firmware must have.\n\n" + \
        "".join(f"- {i['name']} {i['version']}, engine {i['engine']}\n" for i in items)


def make(part, force):
    if part in PACKAGES and not manifests(PACKAGES[part], HEAD):
        raise SystemExit(f"nothing to release: no packages in {PACKAGES[part]}/")
    tag, found = next_tag(part), problems(part)
    for p in found:
        print(p, file=sys.stderr)
    if found and not force:
        raise SystemExit(1)
    out, src = os.path.join(OUT, tag), os.path.join(OUT, "src-" + part)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    clean_copy(src)
    try:
        if part in PACKAGES:
            notes = packages(part, src, out, tag)
        else:
            notes = {"firmware": firmware, "app": app}[part](src, out, tag)
    finally:
        shutil.rmtree(src, ignore_errors=True)
    files = sorted(os.listdir(out))
    with open(os.path.join(out, "SHA256SUMS"), "w") as f:
        f.writelines(f"{sha256(os.path.join(out, n))}  {n}\n" for n in files)
    where = os.path.relpath(out, ROOT)
    with open(out + ".md", "w") as f:
        f.write(notes)
    title = PARTS[part][2] + " " + tag[len(PARTS[part][0]):]
    latest = "true" if part == "firmware" else "false"
    print(f"\n{where}: {len(files)} files and SHA256SUMS, from {HEAD}")
    print("\nNot published. The notes to complete first: " + where + ".md. Then:\n")
    if found:
        print("  not with the problems above")
        return
    print(f"  git tag {tag} {HEAD}\n  git push origin main {tag}")
    print(f"  gh release create {tag} --verify-tag --latest={latest} --title '{title}' --notes-file {where}.md {where}/*")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("part", choices=["status", *PARTS])
    p.add_argument("--try", dest="force", action="store_true", help="build even when the version is not raised, to check the build")
    a = p.parse_args()
    status() if a.part == "status" else make(a.part, a.force)


main()
