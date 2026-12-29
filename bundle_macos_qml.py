#!/usr/bin/env python3
# Bundle the QML modules used by the desktop app, without relying on the DMG target.
import os, sys, re, shutil, subprocess
from pathlib import Path

app = Path(sys.argv[1]).resolve()
qt = Path(sys.argv[2]).resolve()
contents = app / "Contents"
src = qt / "qml"
dst = contents / "Resources" / "qml"
frameworks = contents / "Frameworks"
exe = contents / "MacOS" / "BrickStore"

def output(args):
    return subprocess.check_output(args, text=True, stderr=subprocess.STDOUT)

modules = {}
for q in src.rglob("qmldir"):
    for line in q.read_text(errors="replace").splitlines():
        p = line.split()
        if len(p) >= 2 and p[0] == "module":
            modules[p[1]] = q.parent

queue = ["QtQuick", "QtQuick3D", "QML"]
if "--camera" in sys.argv:
    queue += ["QtMultimedia", "QtQuick.Controls", "QtQuick.Controls.Basic",
              "QtQuick.Controls.macOS", "QtQuick.NativeStyle", "QtQuick.Layouts"]

seen = set()
while queue:
    name = queue.pop(0)
    if name in seen:
        continue
    if name not in modules:
        raise SystemExit("Missing QML module: " + name)
    seen.add(name)
    base = modules[name]
    dst.mkdir(parents=True, exist_ok=True)
    target = dst / base.relative_to(src)
    target.mkdir(parents=True, exist_ok=True)

    # Copy this module only; nested modules are copied if they are required.
    for f in base.iterdir():
        if f.is_file():
            if f.suffix in (".a", ".prl") or f.name.endswith(("_debug.dylib",)):
                continue
            out = target / f.name
            if out.exists():
                os.chmod(out, 0o644)
                out.unlink()
            shutil.copy2(str(f), str(out))
        elif f.is_dir() and not (f / "qmldir").exists():
            shutil.copytree(str(f), str(target / f.name), dirs_exist_ok=True)

    for line in (base / "qmldir").read_text().splitlines():
        p = line.split()
        if p and p[0] == "optional":
            continue
        if p and p[0] in ("depends", "import") and len(p) > 1:
            queue.append(p[1])

    # QML files can import modules that their qmldir does not declare.
    for qml in base.rglob("*.qml"):
        owner = qml.parent
        while owner != src and not (owner / "qmldir").exists():
            owner = owner.parent
        if owner != base:
            continue
        for line in qml.read_text(errors="replace").splitlines():
            parts = line.strip().split()
            if len(parts) >= 2 and parts[0] == "import" and parts[1].rstrip(";") in modules:
                queue.append(parts[1].rstrip(";"))

def dependencies(path):
    result = []
    for line in output(["otool", "-arch", "arm64" if os.uname().machine == "arm64" else "x86_64", "-L", str(path)]).splitlines()[1:]:
        if line.startswith("\t") or line.startswith(" "):
            result.append(line.strip().split(" (compatibility")[0])
    return result

def rpaths(path):
    arch = "arm64" if os.uname().machine == "arm64" else "x86_64"
    lines = output(["otool", "-arch", arch, "-l", str(path)]).splitlines()
    res = []
    for i, line in enumerate(lines):
        if line.strip() == "cmd LC_RPATH":
            for follow in lines[i+1:i+4]:
                if follow.strip().startswith("path "):
                    res.append(follow.strip()[5:].split(" (offset")[0])
    return res

todo = []
for p in dst.rglob("*.dylib"):
    todo.append(p)

processed = set()
while todo:
    binary = todo.pop()
    key = str(binary.resolve())
    if key in processed:
        continue
    processed.add(key)
    os.chmod(binary, 0o755)
    for dep in dependencies(binary):
        if dep.startswith(("/System/", "/usr/lib/")):
            continue
        rel = None
        m = re.search(r"([^/]+\.framework/.*)", dep)
        if m:
            rel = m.group(1)
        elif dep.startswith("@rpath/"):
            rel = dep[len("@rpath/"):]
        elif dep.startswith(str(qt / "lib") + "/"):
            rel = dep[len(str(qt / "lib")) + 1:]
        if not rel:
            continue
        bundled = frameworks / rel
        if not bundled.exists():
            original = qt / "lib" / rel
            if not original.exists():
                raise SystemExit("Cannot resolve dependency {} of {}".format(dep, binary))
            frameworks.mkdir(exist_ok=True)
            if ".framework/" in rel:
                fw = rel.split("/")[0]
                subprocess.check_call(["ditto", str(qt / "lib" / fw), str(frameworks / fw)])
            else:
                shutil.copy2(str(original), str(bundled))
            # Only recursively process newly copied libraries.
            todo.append(bundled)
    rp = rpaths(binary)
    wanted = "@executable_path/../Frameworks"
    changes = []
    for old in rp:
        if old != wanted and (old.startswith("@loader_path") or old.startswith(str(qt))):
            changes += ["-delete_rpath", old]
    if wanted not in rp:
        changes += ["-add_rpath", wanted]
    if changes:
        subprocess.check_call(["install_name_tool"] + changes + [str(binary)],
                              stderr=subprocess.PIPE)

# Remove development search paths so the app loads only its bundled Qt libraries.
macho_magic = {
    b"\xfe\xed\xfa\xce", b"\xce\xfa\xed\xfe",
    b"\xfe\xed\xfa\xcf", b"\xcf\xfa\xed\xfe",
    b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca",
    b"\xca\xfe\xba\xbf", b"\xbf\xba\xfe\xca",
}

def is_macho(path):
    if path.is_symlink() or not path.is_file():
        return False
    with path.open("rb") as f:
        return f.read(4) in macho_magic

all_entries = [p for p in contents.rglob("*") if not p.is_symlink()]
binaries = [p for p in all_entries if is_macho(p)]
dev_lib = str(qt / "lib")
for binary in binaries:
    for old in dict.fromkeys(rpaths(binary)):
        is_dev = (old == str(qt) or old.startswith(str(qt) + "/")
                  or old == dev_lib)
        if binary == exe and old.startswith("/") and (
                old.startswith("/Users/") or old.startswith("/home/")
                or "/opt/homebrew/" in old or old.startswith("/opt/homebrew")):
            is_dev = True
        if is_dev:
            os.chmod(binary, binary.stat().st_mode | 0o200)
            subprocess.check_call(["install_name_tool", "-delete_rpath", old, str(binary)],
                                  stderr=subprocess.PIPE)

erp = rpaths(exe)
wanted = "@executable_path/../Frameworks"
if not erp or erp[0] != wanted:
    # Recreate the packaged path first while preserving any other relative paths.
    for old in erp:
        subprocess.check_call(["install_name_tool", "-delete_rpath", old, str(exe)])
    subprocess.check_call(["install_name_tool", "-add_rpath", wanted, str(exe)])
    for old in dict.fromkeys(erp):
        if old != wanted:
            subprocess.check_call(["install_name_tool", "-add_rpath", old, str(exe)])

conf = contents / "Resources" / "qt.conf"
conf.write_text("[Paths]\nPlugins = PlugIns\nImports = Resources/qml\nQmlImports = Resources/qml\n")

# Fail if a bundled binary still directly depends on the developer's Qt installation.
for binary in binaries:
    for dep in dependencies(binary):
        if dep.startswith(str(qt) + "/"):
            # A library may declare its own install name; that name is not a dependency.
            import subprocess as _sp
            arch = "arm64" if os.uname().machine == "arm64" else "x86_64"
            ident = output(["otool", "-arch", arch, "-D", str(binary)]).splitlines()[1:]
            if dep in [line.strip() for line in ident]:
                continue
            raise SystemExit("Unpackaged dependency {} of {}".format(dep, binary))

def sign(path):
    os.chmod(path, path.stat().st_mode | 0o200)
    command = ["codesign", "--force", "--sign", "-"]
    if path == app:
        previous = subprocess.run(["codesign", "-d", "--entitlements", ":-", str(path)],
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if previous.returncode == 0 and b"<plist" in previous.stdout:
            command += ["--preserve-metadata=entitlements"]
    result = subprocess.run(command + [str(path)], text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if result.returncode:
        raise SystemExit("Signing failed for {}:\n{}".format(path, result.stderr))

# Sign nested binaries and bundles from the deepest level outward, then seal the app.
bundle_suffixes = {".framework", ".app", ".bundle", ".plugin", ".xpc", ".appex"}
nested = [p for p in binaries if p != exe]
nested += [p for p in all_entries if p.is_dir() and p.suffix in bundle_suffixes]
# At equal depth, files and directories cannot be nested. A bundle comes before
# its own contents only by depth; sign bundle contents before the bundle.
nested.sort(key=lambda p: (-len(p.parts), str(p)))
for p in nested:
    sign(p)
sign(app)
subprocess.check_call(["codesign", "--verify", "--deep", "--strict", "--verbose=2", str(app)])
print("Bundled QML modules: " + ", ".join(sorted(seen)))
