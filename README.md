# OpenMokka v0.8.0

**OpenMokka** is a fast, lightweight, open-source C++ / Qt6 / VTK biomechanics and motion-capture workbench built on top of the **Biomechanical ToolKit (BTK)** and classic **Mokka** (BSD-3-Clause). Designed to take **raw `.c3d` trials** all the way to clean, labeled, gap-filled, filtered, event-annotated, and publication-ready biomechanics datasets without expensive commercial licenses.

- **Author & Maintainer:** Amirhassan Khalouzadeh
- **GitHub:** [https://github.com/Amircacn](https://github.com/Amircacn)
- **LinkedIn:** [https://www.linkedin.com/in/amirhassankhalouzadeh/](https://www.linkedin.com/in/amirhassankhalouzadeh/)
- **Documentation:** [OpenMokka User Manual (PDF)](docs/OpenMokka_User_Manual.pdf) (also bundled inside the app via **Help -> User Manual**)
- **License:** BSD-3-Clause (`Copyright.txt`)

---

## Key Features

### 1. Cortex / Qualisys-Style Non-Modal Motion Editor (`Gap & Frame Range` Dock)
- Always stays docked beside the live 3D viewport so you can inspect movement while editing.
- **Manual Frame Range Selection (`Start..End`)**: sync directly from the current playhead (`= Now`) or TimeBar ROI (`ROI -> Range`).
- **Range Edits (Selected Markers & Selected Frames Only)**:
  - **Cut Range (Blank)** & **Cut Outside**
  - **Make Unnamed** (splits selected frames into an anonymous trajectory, fully undoable)
  - **Despike Range** (MAD outlier removal) & **Smooth 6 Hz Range** (zero-lag Butterworth)
  - **Copy / Paste Range**
- **Gap Navigation & Targeted Gap Filling**: Jump with **Next Gap** / **Find Spike**, or fill only the highlighted gap/range using **Linear**, **Natural Cubic Spline**, **Monotone PCHIP**, **Pattern Donor Offset**, **Kabsch Rigid-Body SVD**, or **Auto Smart Fill** with full `Ctrl+Z` / `Ctrl+Y` Undo/Redo.

### 2. Anatomical MarkerSets & 3D Click Labeling (`MarkerSet & Quick-ID` Dock)
- **7 Built-In Standard MarkerSets**:
  1. Plug-in Gait (Lower Limb, 16)
  2. Plug-in Gait (Full Body, 39)
  3. ISB Lower Limb (Wu et al. 2002, 22)
  4. ISB Upper Limb (Wu et al. 2005, 21)
  5. CAST / IOR Lower Body (26)
  6. Helen Hayes (15)
  7. OpenSim Gait2392 / Rajagopal (31)
- **`+ New Marker Set`** workflow: create custom sets, enter comma-separated marker names, assign side colors, enable **Quick ID Mode**, and click unlabeled spheres directly in the 3D viewport for one-click labeling + auto-advance.
- Segment linking, Swap across frame windows, Stitch 2 trajectories, Auto-Match, and Save/Load `.mset` / `.json` / `.mars` XML.

### 3. EMG, Force Plate Balance & Gait Cycles
- **Quick EMG Pipeline**: DC removal, 50/60 Hz RBJ Zero-Phase Notch, 20–450 Hz 4th-order zero-lag Butterworth Band-Pass, Full-Wave Rectification, Linear Envelope, and optional `%MVC` normalization.
- **EMG Fatigue & Onset**: RMS, iEMG, ARV, Radix-2 Hann-window FFT Median/Mean Frequency (**MDF** / **MNF**), and **Teager-Kaiser Energy Operator (TKEO)** burst onset detection.
- **Force Plate & Balance COP Report**: Peak vertical GRF, vertical impulse, loading rate, COP path length, mean velocity, ML/AP excursion, and **95% confidence sway ellipse area**.
- **Gait Event Detection & 1-Click Auto Cycle**: Force Plate threshold detection (`20 N` scaled by analog/point sample ratio) + Kinematic **Zeni** & **O'Connor** methods, spatiotemporal metrics, and **0–100% Cycle-Normalized CSV (101-point Mean ± SD)** export.

---

## Downloads (Windows & macOS)

Pre-built binaries for both **Windows (Portable `.zip` & Setup `.exe`)** and **macOS (Apple Silicon `.dmg`)** are built via GitHub Actions on every release tag (`v*`):

1. **Windows 10/11 (x64)**:
   - Portable: `OpenMokka-0.8.0-win64-portable.zip` (unzip and run `Mokka.exe`)
   - Installer: `OpenMokka-0.8.0-win64-setup.exe`
2. **macOS (Apple Silicon arm64)**:
   - Disk Image: `OpenMokka-0.8.0-macOS-arm64.dmg` (drag `OpenMokka.app` to Applications)
   - *Note for unsigned community builds*: on first launch Control-click `OpenMokka.app` -> **Open**, or run `xattr -cr /Applications/OpenMokka.app`.

---

## Building from Source

### Windows (MSYS2 UCRT64)
```powershell
cmake -S . -B build-vtk -G Ninja -DCMAKE_BUILD_TYPE=Release -DBTK_USE_VISSUPPORT=ON -DBTK_USE_VTK=ON -DBUILD_TOOLS=ON
cmake --build build-vtk --target Mokka MokkaBiomechTests MokkaC3DPipelineTests -j 6
.\build-vtk\bin\MokkaBiomechTests.exe
.\build-vtk\bin\MokkaC3DPipelineTests.exe
```

### macOS (Homebrew Qt6 + VTK)
```bash
brew install cmake ninja qt@6 vtk eigen nlohmann-json dylibbundler
cmake -S . -B build-mac -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt@6);$(brew --prefix vtk)" \
  -DBTK_USE_VISSUPPORT=ON -DBTK_USE_VTK=ON -DBUILD_TOOLS=ON
cmake --build build-mac --target Mokka MokkaBiomechTests MokkaC3DPipelineTests -j 4
./build-mac/bin/MokkaBiomechTests
./build-mac/bin/MokkaC3DPipelineTests
./packaging/build_macos_dmg.sh build-mac dist 0.8.0 arm64
```
