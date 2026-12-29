#!/usr/bin/env python3
# Copy QML modules and their runtime DLLs beside BrickStore.exe.
import sys, shutil, struct
from pathlib import Path

if len(sys.argv) < 3:
    raise SystemExit("Usage: bundle_windows_qml.py OUTPUT_DIR QT_DIR [--camera]")
out = Path(sys.argv[1]).resolve()
qt = Path(sys.argv[2]).resolve()
src = qt / "qml"
dst = out / "qml"

modules = {}
for q in src.rglob("qmldir"):
    for line in q.read_text(errors="replace").splitlines():
        p = line.split()
        if len(p) >= 2 and p[0] == "module":
            modules[p[1]] = q.parent

queue = ["QtQuick", "QtQuick3D", "QML"]
if "--camera" in sys.argv:
    queue += ["QtMultimedia", "QtQuick.Controls", "QtQuick.Controls.Basic",
              "QtQuick.Layouts"]
    queue += [m for m in ("QtQuick.NativeStyle", "QtQuick.Controls.Windows",
                          "QtQuick.Controls.Universal") if m in modules]

seen = set()
while queue:
    name = queue.pop(0)
    if name in seen:
        continue
    if name not in modules:
        raise SystemExit("Missing QML module: " + name)
    seen.add(name)
    base = modules[name]
    target = dst / base.relative_to(src)
    target.mkdir(parents=True, exist_ok=True)
    for f in base.iterdir():
        if f.is_file():
            if f.suffix in (".lib", ".pdb", ".prl", ".a"):
                continue
            # Qt stores debug plugins beside release plugins, with a trailing "d".
            if f.suffix.lower() == ".dll" and f.stem.endswith("d") and (f.parent / (f.stem[:-1] + ".dll")).exists():
                continue
            outf = target / f.name
            if outf.exists():
                outf.chmod(0o666)
            shutil.copyfile(str(f), str(outf))
        elif f.is_dir() and not (f / "qmldir").exists():
            shutil.copytree(str(f), str(target / f.name), dirs_exist_ok=True)
    for line in (base / "qmldir").read_text().splitlines():
        p = line.split()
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
            if len(parts) >= 2 and parts[0] == "import" and parts[1].rstrip(';') in modules:
                queue.append(parts[1].rstrip(";"))

def imports(path):
    data = Path(path).read_bytes()
    if data[:2] != b"MZ":
        return []
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    if data[pe:pe+4] != b"PE\0\0":
        return []
    sections = struct.unpack_from("<H", data, pe + 6)[0]
    opt_size = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    dirs = opt + (112 if magic == 0x20b else 96)
    image_base = struct.unpack_from("<Q" if magic == 0x20b else "<I", data, opt + (24 if magic == 0x20b else 28))[0]
    table = opt + opt_size

    def offset(rva):
        for i in range(sections):
            s = table + i * 40
            vsize, va, rawsize, raw = struct.unpack_from("<IIII", data, s + 8)
            if va <= rva < va + max(vsize, rawsize):
                return raw + rva - va
        raise ValueError("Invalid PE address")

    def cstr(off):
        return data[off:data.index(b"\0", off)].decode("ascii", "replace")

    result = []
    rva, size = struct.unpack_from("<II", data, dirs + 8)
    if rva:
        off = offset(rva)
        while True:
            entry = struct.unpack_from("<IIIII", data, off)
            if not any(entry):
                break
            result.append(cstr(offset(entry[3])))
            off += 20
    rva, size = struct.unpack_from("<II", data, dirs + 13 * 8)
    if rva:
        off = offset(rva)
        while True:
            entry = struct.unpack_from("<IIIIIIII", data, off)
            if not any(entry):
                break
            name_rva = entry[1] if entry[0] & 1 else entry[1] - image_base
            result.append(cstr(offset(name_rva)))
            off += 32
    return result

available = {p.name.lower(): p for p in (qt / "bin").glob("*.dll")}
todo = list(dst.rglob("*.dll"))
if (out / "BrickStore.exe").exists():
    todo.append(out / "BrickStore.exe")
done = set()
copied = []
while todo:
    binary = todo.pop()
    for dep in imports(binary):
        key = dep.lower()
        if key in done:
            continue
        done.add(key)
        target = out / dep
        if target.exists():
            todo.append(target)
        elif key in available:
            shutil.copyfile(str(available[key]), str(target))
            copied.append(dep)
            todo.append(target)

print("Bundled QML modules: " + ", ".join(sorted(seen)))
print("Copied DLLs: " + ", ".join(sorted(copied)))
