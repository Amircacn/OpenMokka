# MokkaPro (C++17 / Qt6 / VTK9)

**MokkaPro** is a modern, lightweight, portable C++ upgrade to **Mokka 0.6.x + BTK 0.2.1** for 3D motion capture, EMG, force plate / COP balance, and gait cycle post-processing — built directly on the original Mokka/BTK architecture so classic workflows remain fast and intact while eliminating the need for expensive proprietary mocap suites to clean, label, filter, analyze, and export raw `.c3d` files.

---

## Key Features Added Over Classic Mokka

### 1. Fixed Top Word-Style Ribbon Toolbar
- Classic Mokka layout (`Explorer`, 3D/Chart/Video split views, `TimeBar`, and all menu items) preserved.
- Fixed top `RibbonToolbarWidget` with **6 organized tabs**:
  - **Home:** Open, Save, Save As, Reload, Undo/Redo, Quick Biomechanics shortcuts, Views
  - **Markers & Set:** MarkerSet Manager, 3D Segment creation, Virtual Markers, Distance/Angle, ROI & Reframing
  - **Motion:** Multi-algorithm Gap Inspector & Fill, Trajectory Filter & MAD Despiker, Clean C3D Export
  - **EMG & Force:** 1-Click EMG Pipeline, Powerline Notch Filter (50/60 Hz), Fast EMG Fatigue & Onset Analysis, Classic Analog tools, Force Plate & COP Balance Report, GRF Butterfly
  - **Gait & Cycles:** Optional 1-Click Auto Gait Cycle, Dual Gait Event Detection (Force Plate & Marker Kinematic), Spatiotemporal Gait Metrics, 0–100% Cycle CSV Export
  - **View & Export:** C3D/CSV/Batch Folder Processing, Workspace Layouts, Docks, Metadata, Preferences

### 2. Marker Set Manager & Raw C3D Trajectory Labeling
- Save/load custom `.mset` (JSON) marker sets or import `.vsk`, `.vst`, `.mvc` definitions.
- Built-in biomechanical presets: **Plug-in Gait Lower Body (16)**, **Plug-in Gait Full Body (39)**, **CAST / IOR Lower Body (Clusters)**, and **Helen Hayes (15)**.
- Color-code markers, set virtual flags, auto-build missing 3D stick segments, assign/rename unlabeled (`*` / `Uname*`) trajectories, **Swap 2 markers in a frame range `[f1..f2]`**, **Stitch broken trajectories**, and export clean `.c3d` (all fully Undoable via `Ctrl+Z`).

### 3. Motion Filtering & Multi-Algorithm Gap Filling
- **Gap Inspector & Fill:** Scans occluded (`residual < 0`) frames per marker and fills with **Linear**, **Cubic Spline**, **PCHIP**, **Pattern (1 donor)**, **Rigid-Body Kabsch SVD (3+ donors)**, or **Auto Smart** (auto-suggests same-segment donor markers).
- **Trajectory Filtering & Despiking:** Segment-aware around occluded frames — **MAD Outlier Despiker**, **Zero-Lag Butterworth Low-Pass**, and **Savitzky-Golay Polynomial Smoother**.

### 4. Dual Gait Event Detection + Optional 1-Click Auto Gait Cycle
- **Force Plate Multi-Cycle:** Hysteresis thresholding + minimum stance contact duration + automatic Left/Right foot strike/foot off assignment via COP proximity to foot markers (plus classic BTK manual mapping).
- **Kinematic Marker-Based (No Force Plate Required):**
  - **Zeni Position Excursion** (pelvis-relative heel/toe AP extrema)
  - **O'Connor Foot Velocity Algorithm (FVA)** (vertical/3D heel-toe midpoint velocity crossings)
- **Optional 1-Click Auto Gait Cycle:** Automatically selects Force Plate or Kinematic detection, inserts events undoably, sets up `0–100%` gait cycles, and computes **Stride/Step Time, Cadence, Stance %, Swing %, Stride/Step Length, and Walking Speed**.

### 5. Fast EMG & Force / Balance Analysis
- **1-Click Quick EMG Pipeline:** DC removal → 50/60 Hz Notch → Zero-lag Band-Pass → Full-Wave Rectification → Low-Pass or Moving RMS Envelope → optional `%MVC` normalization (`<Channel>_ENV` or in-place).
- **Fast EMG Analysis:** RMS, iEMG, Peak, FFT Power Spectral Density **Median Frequency (MDF)** & **Mean Frequency (MNF)**, and **TKEO / Baseline+SD Burst Onset/Offset** counts & active %.
- **Force Plate & Balance COP Report:** Peak Vertical GRF, Impulse, Max Loading Rate, COP Path Length, Mean COP Velocity, ML & AP RMS Sway, and **95% Confidence Ellipse Sway Area**.

### 6. Enhanced Exports & Batch Folder Pipeline
- **0–100% Cycle-Normalized CSV:** 101-point ensemble **Mean ± SD** for Left/Right cycles across all markers, analogs, EMG envelopes, and GRFs.
- **Batch Folder Processor:** Automatically processes a folder of raw `.c3d` trials (gap-fill, despike/filter, EMG envelopes, gait events, spatiotemporal CSV, clean `.c3d`).

---

## Building on Windows (MSYS2 UCRT64)

```powershell
# In MSYS2 UCRT64 shell (or PowerShell with C:\msys64\ucrt64\bin in PATH)
cmake -S . -B build-vtk -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DBTK_USE_VISSUPPORT=ON `
  -DBTK_USE_VTK=ON `
  -DBUILD_TOOLS=ON

cmake --build build-vtk --target Mokka MokkaBiomechTests -j 4
.\build-vtk\bin\MokkaBiomechTests.exe
```

## Packaging (Portable ZIP & Windows Installer)

```powershell
# 1. Build standalone Portable folder & ZIP
.\packaging\build_portable.ps1 -BuildDir ".\build-vtk" -Version "0.7.0"

# 2. Build Windows Installer (.exe) via Inno Setup 6
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /DMyAppVersion=0.7.0 ".\packaging\MokkaPro.iss"
```

---

## Attribution & License
Built upon **Biomechanical ToolKit (BTK 0.2.1)** and **Mokka** by Arnaud Barré (BSD 3-Clause License).
