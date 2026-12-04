#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${1:-build}"
OUT_DIR="${2:-dist}"
VERSION="${3:-0.8.0}"
ARCH="${4:-$(uname -m)}"

if [[ "${ARCH}" == "arm64" ]]; then
  ARCH_TAG="arm64"
else
  ARCH_TAG="x86_64"
fi

SRC_APP="${BUILD_DIR}/bin/Mokka.app"
if [[ ! -d "${SRC_APP}" ]]; then
  echo "ERROR: ${SRC_APP} not found. Build target Mokka first." >&2
  exit 1
fi

STAGE_DIR="$(mktemp -d)"
trap 'rm -rf "${STAGE_DIR}"' EXIT

APP_DIR="${STAGE_DIR}/OpenMokka.app"
cp -R "${SRC_APP}" "${APP_DIR}"

# Ensure User Manual PDF is inside OpenMokka.app/Contents/Resources/MokkaHelp/
HELP_DIR="${APP_DIR}/Contents/Resources/MokkaHelp"
mkdir -p "${HELP_DIR}"
if [[ -f "docs/OpenMokka_User_Manual.pdf" ]]; then
  cp "docs/OpenMokka_User_Manual.pdf" "${HELP_DIR}/OpenMokka_User_Manual.pdf"
fi

# Bundle non-system VTK / Homebrew dynamic libraries so the app works without Homebrew
if command -v dylibbundler >/dev/null 2>&1; then
  dylibbundler -od -b \
    -x "${APP_DIR}/Contents/MacOS/Mokka" \
    -d "${APP_DIR}/Contents/libs/" \
    -p "@executable_path/../libs/" || true
fi

# Bundle Qt6 frameworks and plugins
MACDEPLOYQT=""
if command -v macdeployqt >/dev/null 2>&1; then
  MACDEPLOYQT="macdeployqt"
elif command -v brew >/dev/null 2>&1 && [[ -x "$(brew --prefix qt@6)/bin/macdeployqt" ]]; then
  MACDEPLOYQT="$(brew --prefix qt@6)/bin/macdeployqt"
fi

if [[ -n "${MACDEPLOYQT}" ]]; then
  "${MACDEPLOYQT}" "${APP_DIR}" -always-overwrite
else
  echo "WARNING: macdeployqt not found; Qt frameworks may not be bundled." >&2
fi

# Re-sign ad-hoc so Apple Silicon macOS launches cleanly after dylib relocations
codesign --force --deep --sign - "${APP_DIR}" || true

ln -s /Applications "${STAGE_DIR}/Applications"
mkdir -p "${OUT_DIR}"
DMG_PATH="${OUT_DIR}/OpenMokka-${VERSION}-macOS-${ARCH_TAG}.dmg"
rm -f "${DMG_PATH}"

hdiutil create -volname "OpenMokka ${VERSION}" \
  -srcfolder "${STAGE_DIR}" \
  -ov -format UDZO \
  "${DMG_PATH}"

echo "Created macOS DMG: ${DMG_PATH}"
ls -lh "${DMG_PATH}"
