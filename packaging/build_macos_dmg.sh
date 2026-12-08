#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${1:-build-mac}"
OUT_DIR="${2:-dist}"
VERSION="${3:-0.8.0}"
ARCH="${4:-$(uname -m)}"

if [[ "${ARCH}" == "arm64" ]]; then
  ARCH_TAG="arm64"
else
  ARCH_TAG="x86_64"
fi

SRC_APP="${BUILD_DIR}/bin/OpenMokka.app"
if [[ ! -d "${SRC_APP}" ]]; then
  echo "ERROR: ${SRC_APP} not found. Build target Mokka first." >&2
  exit 1
fi

STAGE_DIR="$(mktemp -d)"
trap 'rm -rf "${STAGE_DIR}"' EXIT

APP_DIR="${STAGE_DIR}/OpenMokka.app"
ditto "${SRC_APP}" "${APP_DIR}"

if [[ ! -x "${APP_DIR}/Contents/MacOS/OpenMokka" ]]; then
  echo "ERROR: Bundle binary ${APP_DIR}/Contents/MacOS/OpenMokka missing!" >&2
  exit 1
fi

# Ensure User Manual PDF is inside OpenMokka.app/Contents/Resources/MokkaHelp/
HELP_DIR="${APP_DIR}/Contents/Resources/MokkaHelp"
mkdir -p "${HELP_DIR}"
if [[ -f "docs/OpenMokka_User_Manual.pdf" ]]; then
  cp "docs/OpenMokka_User_Manual.pdf" "${HELP_DIR}/OpenMokka_User_Manual.pdf"
fi

QT_PREFIX="$(brew --prefix qt@6 2>/dev/null || echo /opt/homebrew/opt/qt)"
VTK_PREFIX="$(brew --prefix vtk 2>/dev/null || echo /opt/homebrew/opt/vtk)"
HB_PREFIX="$(brew --prefix 2>/dev/null || echo /opt/homebrew)"

# 1. Deploy Qt6 frameworks & plugins FIRST (when Contents/MacOS/OpenMokka matches Info.plist)
MACDEPLOYQT=""
if command -v macdeployqt >/dev/null 2>&1; then
  MACDEPLOYQT="macdeployqt"
elif [[ -x "${QT_PREFIX}/bin/macdeployqt" ]]; then
  MACDEPLOYQT="${QT_PREFIX}/bin/macdeployqt"
fi

if [[ -z "${MACDEPLOYQT}" ]]; then
  echo "ERROR: macdeployqt not found!" >&2
  exit 1
fi

echo "==> Running macdeployqt..."
"${MACDEPLOYQT}" "${APP_DIR}" \
  -always-overwrite \
  -no-strip \
  -libpath="${QT_PREFIX}/lib" \
  -libpath="${VTK_PREFIX}/lib" \
  -libpath="${HB_PREFIX}/lib" || true

# Prune optional Qt plugins not used by OpenMokka (prevents dangling @rpath/QtPdf & QtVirtualKeyboard refs)
rm -f "${APP_DIR}/Contents/PlugIns/imageformats/libqpdf.dylib"
rm -f "${APP_DIR}/Contents/PlugIns/platforminputcontexts/libqtvirtualkeyboardplugin.dylib"

# 2. Close every remaining /opt/homebrew, /usr/local, @rpath, and @executable_path/../Frameworks dependency across the entire bundle
# NOTE: Do NOT run dylibbundler with -d Contents/Frameworks/ because dylibbundler erases the existing Frameworks directory created by macdeployqt!
echo "==> Closing & verifying transitive dylib & framework graph..."
APP_DIR="${APP_DIR}" QT_LIB="${QT_PREFIX}/lib" VTK_LIB="${VTK_PREFIX}/lib" HB_PREFIX="${HB_PREFIX}" python3 - <<'PY'
import glob
import os
import shutil
import subprocess

app_dir = os.environ["APP_DIR"]
contents = os.path.join(app_dir, "Contents")
fw_dir = os.path.join(contents, "Frameworks")
os.makedirs(fw_dir, exist_ok=True)

search_lib_dirs = [
    os.environ["QT_LIB"],
    os.environ["VTK_LIB"],
    os.path.join(os.environ["HB_PREFIX"], "lib"),
] + glob.glob(os.path.join(os.environ["HB_PREFIX"], "opt", "*", "lib"))

def is_macho(path):
    if not os.path.isfile(path) or os.path.islink(path):
        return False
    out = subprocess.check_output(["file", "-b", path], text=True)
    return "Mach-O" in out

def otool_deps(path):
    """Return ONLY LC_LOAD_DYLIB dependency names (never LC_ID_DYLIB self-id)."""
    out = subprocess.check_output(["otool", "-L", path], text=True)
    id_out = subprocess.check_output(["otool", "-D", path], text=True).splitlines()
    self_id = id_out[1].strip() if len(id_out) >= 2 else ""
    deps = []
    for line in out.splitlines()[1:]:
        line = line.strip()
        if not line:
            continue
        dep = line.split(" (compatibility version", 1)[0].strip()
        if self_id and dep == self_id:
            continue
        deps.append(dep)
    return deps

def find_dylib(name):
    for d in search_lib_dirs:
        cand = os.path.join(d, name)
        if os.path.exists(cand):
            return os.path.realpath(cand)
    return None

def list_bundle_machos():
    res = []
    for root, _, files in os.walk(contents):
        for f in files:
            p = os.path.join(root, f)
            if is_macho(p):
                res.append(p)
    return res

changed = True
iters = 0
while changed and iters < 15:
    iters += 1
    changed = False
    for bin_path in list_bundle_machos():
        for dep in otool_deps(bin_path):
            if dep.startswith("/System/") or dep.startswith("/usr/lib/"):
                continue
            if dep.startswith("@executable_path/../Frameworks/"):
                rel = dep[len("@executable_path/../Frameworks/"):]
                expected = os.path.join(fw_dir, rel)
                if not os.path.exists(expected):
                    if ".framework/" in rel:
                        fw_name = rel.split(".framework/")[0] + ".framework"
                        dest_fw = os.path.join(fw_dir, fw_name)
                        src_fw = None
                        for d in search_lib_dirs:
                            cand = os.path.join(d, fw_name)
                            if os.path.exists(cand):
                                src_fw = cand
                                break
                        if not src_fw:
                            raise RuntimeError(f"Missing framework {fw_name} referenced by {bin_path}")
                        subprocess.check_call(["ditto", src_fw, dest_fw])
                        print(f"Restored framework {fw_name} -> Contents/Frameworks/")
                        changed = True
                    else:
                        base = os.path.basename(rel)
                        target_lib = os.path.join(fw_dir, base)
                        src = find_dylib(base)
                        if not src or not os.path.exists(src):
                            raise RuntimeError(f"Missing dylib {base} ({dep}) referenced by {bin_path}")
                        shutil.copy2(src, target_lib)
                        os.chmod(target_lib, 0o755)
                        subprocess.check_call(["install_name_tool", "-id", f"@executable_path/../Frameworks/{base}", target_lib])
                        print(f"Bundled missing {base} -> Contents/Frameworks/")
                        changed = True
                continue
            # Check @rpath/QtX.framework/Versions/A/QtX
            if dep.startswith("@rpath/") and ".framework/" in dep:
                fw_name = dep[len("@rpath/"):].split(".framework/")[0] + ".framework"
                dest_fw = os.path.join(fw_dir, fw_name)
                if not os.path.exists(dest_fw):
                    src_fw = None
                    for d in search_lib_dirs:
                        cand = os.path.join(d, fw_name)
                        if os.path.exists(cand):
                            src_fw = cand
                            break
                    if src_fw:
                        subprocess.check_call(["ditto", src_fw, dest_fw])
                        print(f"Copied missing framework {fw_name}")
                        changed = True
                continue
            # Handle @loader_path/* dependencies whose sibling doesn't exist inside bundle
            if dep.startswith("@loader_path/"):
                rel = dep[len("@loader_path/"):]
                local_target = os.path.join(os.path.dirname(bin_path), rel)
                if os.path.exists(local_target):
                    continue
                base = os.path.basename(dep)
                target_lib = os.path.join(fw_dir, base)
                if not os.path.exists(target_lib):
                    src = find_dylib(base)
                    if not src or not os.path.exists(src):
                        raise RuntimeError(f"Unresolved @loader_path dependency {dep} needed by {bin_path}")
                    shutil.copy2(src, target_lib)
                    os.chmod(target_lib, 0o755)
                    subprocess.check_call(["install_name_tool", "-id", f"@executable_path/../Frameworks/{base}", target_lib])
                    print(f"Bundled {base} -> Contents/Frameworks/")
                    changed = True
                subprocess.check_call(["chmod", "u+w", bin_path])
                subprocess.check_call(["install_name_tool", "-change", dep, f"@executable_path/../Frameworks/{base}", bin_path])
                changed = True
                continue
            # Handle /opt/homebrew/*, /usr/local/*, or @rpath/lib*.dylib
            if dep.startswith("/opt/homebrew/") or dep.startswith("/usr/local/") or dep.startswith("@rpath/"):
                base = os.path.basename(dep)
                target_lib = os.path.join(fw_dir, base)
                if not os.path.exists(target_lib):
                    src = os.path.realpath(dep) if os.path.exists(dep) else find_dylib(base)
                    if not src or not os.path.exists(src):
                        raise RuntimeError(f"Unresolved dependency {dep} needed by {bin_path}")
                    shutil.copy2(src, target_lib)
                    os.chmod(target_lib, 0o755)
                    subprocess.check_call(["install_name_tool", "-id", f"@executable_path/../Frameworks/{base}", target_lib])
                    print(f"Bundled {base} -> Contents/Frameworks/")
                    changed = True
                subprocess.check_call(["chmod", "u+w", bin_path])
                subprocess.check_call(["install_name_tool", "-change", dep, f"@executable_path/../Frameworks/{base}", bin_path])
                changed = True

# Verify NO Homebrew, /usr/local, or missing @executable_path/@rpath paths remain anywhere in OpenMokka.app
leaks = []
for bin_path in list_bundle_machos():
    for dep in otool_deps(bin_path):
        if dep.startswith("/opt/homebrew/") or dep.startswith("/usr/local/"):
            leaks.append((bin_path, dep))
        elif dep.startswith("@executable_path/../Frameworks/"):
            rel = dep[len("@executable_path/../Frameworks/"):]
            if not os.path.exists(os.path.join(fw_dir, rel)):
                leaks.append((bin_path, f"MISSING {dep}"))
        elif dep.startswith("@rpath/"):
            rel = dep[len("@rpath/"):]
            if not os.path.exists(os.path.join(fw_dir, rel)):
                leaks.append((bin_path, f"MISSING {dep}"))
if leaks:
    for b, d in leaks:
        print(f"ERROR LEAK/MISSING: {b} -> {d}")
    raise SystemExit(1)
print("Verified 0 external or missing dependencies across all bundle binaries.")
PY

# 4. Ensure rpath points to Frameworks
install_name_tool -add_rpath "@executable_path/../Frameworks" "${APP_DIR}/Contents/MacOS/OpenMokka" 2>/dev/null || true

# 5. Strip all old signatures/CodeSignature dirs, then sign inside-out cleanly
echo "==> Signing OpenMokka.app inside-out..."
xattr -cr "${APP_DIR}"
chmod -R u+w "${APP_DIR}"
find "${APP_DIR}" -name "_CodeSignature" -exec rm -rf {} +

APP_DIR="${APP_DIR}" python3 - <<'PY'
import os, subprocess

app_dir = os.environ["APP_DIR"]
contents = os.path.join(app_dir, "Contents")

machos = []
dylibs = []
for root, _, files in os.walk(contents):
    for f in files:
        p = os.path.join(root, f)
        if os.path.islink(p) or not os.path.isfile(p):
            continue
        out = subprocess.check_output(["file", "-b", p], text=True)
        if "Mach-O" in out:
            machos.append(p)
            if p.endswith(".dylib"):
                dylibs.append(p)

print(f"Removing existing signatures from {len(machos)} Mach-O files...")
for p in machos:
    subprocess.run(["codesign", "--remove-signature", p], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

print(f"Ad-hoc signing {len(dylibs)} dylibs...")
for p in dylibs:
    subprocess.check_call(["codesign", "--force", "--sign", "-", p])
PY

if [[ -d "${APP_DIR}/Contents/Frameworks" ]]; then
  for fw in "${APP_DIR}/Contents/Frameworks/"*.framework; do
    [[ -e "${fw}" ]] || continue
    codesign --force --sign - "${fw}"
  done
fi

codesign --force --sign - "${APP_DIR}"

echo "==> Verifying strict bundle signature..."
plutil -lint "${APP_DIR}/Contents/Info.plist"
codesign -d -r- "${APP_DIR}" 2>&1 || true
codesign --verify --deep --strict --verbose=2 "${APP_DIR}"

echo "==> Runtime verification (--version)..."
VER_OUT="$("${APP_DIR}/Contents/MacOS/OpenMokka" --version 2>&1 || true)"
echo "${VER_OUT}"
if [[ "${VER_OUT}" != *"Motion Kinematic"* ]] || [[ "${VER_OUT}" == *"implemented in both"* ]]; then
  echo "ERROR: OpenMokka --version failed check or detected duplicate ObjC classes!" >&2
  exit 1
fi

# 6. Create compressed DMG and verify inside the mounted DMG too
ln -s /Applications "${STAGE_DIR}/Applications"
mkdir -p "${OUT_DIR}"
DMG_PATH="${OUT_DIR}/OpenMokka-${VERSION}-macOS-${ARCH_TAG}.dmg"
rm -f "${DMG_PATH}"

hdiutil create -volname "OpenMokka ${VERSION}" \
  -srcfolder "${STAGE_DIR}" \
  -ov -format UDZO \
  "${DMG_PATH}"

MNT_DIR="$(mktemp -d)"
hdiutil attach "${DMG_PATH}" -mountpoint "${MNT_DIR}" -nobrowse -readonly
trap 'hdiutil detach "${MNT_DIR}" -quiet || true; rm -rf "${STAGE_DIR}" "${MNT_DIR}"' EXIT
codesign --verify --deep --strict --verbose=2 "${MNT_DIR}/OpenMokka.app"
DMG_VER="$("${MNT_DIR}/OpenMokka.app/Contents/MacOS/OpenMokka" --version 2>&1 || true)"
echo "${DMG_VER}"
if [[ "${DMG_VER}" != *"Motion Kinematic"* ]] || [[ "${DMG_VER}" == *"implemented in both"* ]]; then
  echo "ERROR: Mounted DMG OpenMokka.app failed runtime check!" >&2
  exit 1
fi
hdiutil detach "${MNT_DIR}" -quiet

echo "Created & verified macOS DMG: ${DMG_PATH}"
ls -lh "${DMG_PATH}"
