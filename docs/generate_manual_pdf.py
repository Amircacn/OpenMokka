#!/usr/bin/env python3
"""Generate OpenMokka_User_Manual.pdf using deterministic line-wrapped PyMuPDF primitives."""

from pathlib import Path
import pymupdf

REPO_ROOT = Path(__file__).resolve().parent.parent
LOGO_PATH = REPO_ROOT / "Tools" / "Mokka" / "Resources" / "Images" / "Mokka_128.png"
OUT_PDF = REPO_ROOT / "docs" / "OpenMokka_User_Manual.pdf"

W, H = 612.0, 792.0  # US Letter
ML, MR, MT, MB = 44.0, 44.0, 46.0, 48.0
CW = W - ML - MR

NAVY = (0.059, 0.161, 0.290)
BLUE = (0.059, 0.298, 0.506)
CYAN = (0.055, 0.647, 0.914)
TEXT = (0.118, 0.161, 0.231)
MUTED = (0.392, 0.455, 0.545)
LIGHT_BG = (0.945, 0.961, 0.976)
BLUE_BG = (0.933, 0.965, 1.000)
TIP_BG = (0.925, 0.992, 0.961)
GREEN = (0.063, 0.725, 0.506)
BORDER = (0.796, 0.835, 0.882)
WHITE = (1.0, 1.0, 1.0)
ALT_ROW = (0.973, 0.980, 0.988)
LINK_BLUE = (0.012, 0.412, 0.631)

_FONTS = {}


def get_font(fontname: str) -> pymupdf.Font:
    if fontname not in _FONTS:
        _FONTS[fontname] = pymupdf.Font(fontname)
    return _FONTS[fontname]


def wrap_lines(text: str, max_width: float, fontsize: float, fontname: str = "helv"):
    """Wrap text explicitly by word width so line count & coordinates are 100% exact."""
    font = get_font(fontname)
    out = []
    for para in text.split("\n"):
        if not para.strip():
            out.append("")
            continue
        lead_spaces = len(para) - len(para.lstrip(" "))
        prefix = " " * lead_spaces
        words = para.lstrip(" ").split(" ")
        cur = prefix + words[0]
        for w in words[1:]:
            cand = cur + " " + w
            if font.text_length(cand, fontsize=fontsize) <= max_width:
                cur = cand
            else:
                out.append(cur)
                cur = prefix + w
        out.append(cur)
    return out


class PdfBuilder:
    def __init__(self):
        self.doc = pymupdf.open()
        self.page = None
        self.y = MT
        self.new_page()

    def new_page(self):
        self.page = self.doc.new_page(width=W, height=H)
        self.y = MT

    def ensure(self, h: float):
        if self.y + h > H - MB:
            self.new_page()

    def draw_wrapped(self, lines, x: float, y_top: float, fontsize: float, step: float, fontname: str, color):
        baseline_y = y_top + fontsize
        for line in lines:
            if line:
                self.page.insert_text((x, baseline_y), line, fontname=fontname, fontsize=fontsize, color=color)
            baseline_y += step

    def h1(self, title: str):
        self.ensure(38)
        self.y += 6
        self.page.insert_text((ML, self.y + 13), title, fontname="hebo", fontsize=14, color=NAVY)
        self.y += 18
        self.page.draw_line((ML, self.y), (W - MR, self.y), color=CYAN, width=1.6)
        self.y += 10

    def h2(self, title: str):
        self.ensure(26)
        self.y += 5
        self.page.insert_text((ML, self.y + 10), title, fontname="hebo", fontsize=11, color=BLUE)
        self.y += 17

    def para(self, text: str, fontsize: float = 9.2, fontname: str = "helv", indent: float = 0.0, color=TEXT):
        step = fontsize * 1.38
        lines = wrap_lines(text, CW - indent, fontsize, fontname)
        h = len(lines) * step + 4
        self.ensure(h)
        self.draw_wrapped(lines, ML + indent, self.y, fontsize, step, fontname, color)
        self.y += h

    def bullet(self, lead: str, body: str):
        indent = 14.0
        fontsize = 9.1
        step = fontsize * 1.38
        full = f"{lead}: {body}" if lead else body
        lines = wrap_lines(full, CW - indent, fontsize, "helv")
        h = len(lines) * step + 3
        self.ensure(h)
        # Draw crisp vector cyan bullet dot
        self.page.draw_circle((ML + 5.5, self.y + fontsize * 0.62), 2.1, color=CYAN, fill=CYAN)
        self.draw_wrapped(lines, ML + indent, self.y, fontsize, step, "helv", TEXT)
        self.y += h

    def numbered(self, idx: int, lead: str, body: str):
        indent = 18.0
        fontsize = 9.1
        step = fontsize * 1.38
        full = f"{lead}: {body}" if lead else body
        lines = wrap_lines(full, CW - indent, fontsize, "helv")
        h = len(lines) * step + 3
        self.ensure(h)
        self.page.insert_text((ML + 2, self.y + fontsize), f"{idx}.", fontname="hebo", fontsize=fontsize, color=BLUE)
        self.draw_wrapped(lines, ML + indent, self.y, fontsize, step, "helv", TEXT)
        self.y += h

    def eq_box(self, text: str):
        fontsize = 7.9
        step = fontsize * 1.38
        lines = []
        for raw_line in text.split("\n"):
            lines.extend(wrap_lines(raw_line, CW - 20, fontsize, "cour"))
        h = len(lines) * step + 14
        self.ensure(h + 4)
        rect = pymupdf.Rect(ML, self.y, W - MR, self.y + h)
        self.page.draw_rect(rect, color=None, fill=LIGHT_BG)
        self.page.draw_rect(pymupdf.Rect(ML, self.y, ML + 3.5, self.y + h), color=None, fill=CYAN)
        self.draw_wrapped(lines, ML + 10, self.y + 6, fontsize, step, "cour", NAVY)
        self.y += h + 7

    def tip_box(self, title: str, body: str):
        fontsize = 8.9
        step = fontsize * 1.36
        lines = wrap_lines(f"{title}: {body}", CW - 20, fontsize, "helv")
        h = len(lines) * step + 14
        self.ensure(h + 4)
        rect = pymupdf.Rect(ML, self.y, W - MR, self.y + h)
        self.page.draw_rect(rect, color=None, fill=TIP_BG)
        self.page.draw_rect(pymupdf.Rect(ML, self.y, ML + 3.5, self.y + h), color=None, fill=GREEN)
        self.draw_wrapped(lines, ML + 10, self.y + 6, fontsize, step, "helv", TEXT)
        self.y += h + 7

    def table(self, headers, rows, col_fracs):
        widths = [CW * f for f in col_fracs]
        fontsize = 8.4
        step = fontsize * 1.34

        def draw_header():
            hh = 21.0
            self.ensure(hh + 24)
            x = ML
            for idx, hdr in enumerate(headers):
                r = pymupdf.Rect(x, self.y, x + widths[idx], self.y + hh)
                self.page.draw_rect(r, color=NAVY, fill=NAVY, width=0.6)
                self.page.insert_text((x + 6, self.y + 14), hdr, fontname="hebo", fontsize=8.6, color=WHITE)
                x += widths[idx]
            self.y += hh

        draw_header()
        for r_idx, row in enumerate(rows):
            wrapped_cols = []
            max_lines = 1
            for c_idx, cell in enumerate(row):
                fn = "hebo" if c_idx == 0 else "helv"
                ls = wrap_lines(cell, widths[c_idx] - 12, fontsize, fn)
                wrapped_cols.append((ls, fn))
                if len(ls) > max_lines:
                    max_lines = len(ls)
            rh = max_lines * step + 10
            if self.y + rh > H - MB:
                self.new_page()
                draw_header()
            bg = ALT_ROW if (r_idx % 2 == 1) else WHITE
            x = ML
            for c_idx, (ls, fn) in enumerate(wrapped_cols):
                r = pymupdf.Rect(x, self.y, x + widths[c_idx], self.y + rh)
                self.page.draw_rect(r, color=BORDER, fill=bg, width=0.6)
                self.draw_wrapped(ls, x + 6, self.y + 4, fontsize, step, fn, TEXT)
                x += widths[c_idx]
            self.y += rh
        self.y += 8

    def cover(self):
        box_h = 224.0
        box = pymupdf.Rect(ML, self.y, W - MR, self.y + box_h)
        self.page.draw_rect(box, color=BLUE, fill=(0.973, 0.980, 0.988), width=1.2)
        if LOGO_PATH.exists():
            self.page.insert_image(pymupdf.Rect(ML + 14, self.y + 14, ML + 76, self.y + 76), filename=str(LOGO_PATH))
        self.page.insert_text((ML + 88, self.y + 38), "OpenMokka v0.8.0 - User Manual & Reference", fontname="hebo", fontsize=19, color=NAVY)
        self.page.insert_text(
            (ML + 88, self.y + 56),
            "Lightweight Cross-Platform Motion Capture, Biomechanics, EMG, Force Plate & Gait Suite",
            fontname="hebo", fontsize=9.5, color=LINK_BLUE,
        )
        self.page.draw_line((ML + 14, self.y + 84), (W - MR - 14, self.y + 84), color=CYAN, width=1.5)

        intro_lines = wrap_lines(
            "OpenMokka converts raw unlabeled .c3d recordings into clean, anatomically labeled, gap-filled, filtered, "
            "event-annotated, and publication-ready biomechanics datasets on Windows and macOS -- free and open-source.",
            CW - 28, 9.2, "helv",
        )
        self.draw_wrapped(intro_lines, ML + 14, self.y + 92, 9.2, 12.6, "helv", TEXT)

        meta = pymupdf.Rect(ML + 14, self.y + 132, W - MR - 14, self.y + box_h - 12)
        self.page.draw_rect(meta, color=None, fill=BLUE_BG)
        self.page.draw_rect(pymupdf.Rect(ML + 14, self.y + 132, ML + 18, self.y + box_h - 12), color=None, fill=BLUE)

        my = self.y + 148
        self.page.insert_text((ML + 26, my), "Author & Maintainer:  Amirhassan Khalouzadeh", fontname="hebo", fontsize=9.2, color=NAVY)
        my += 16
        self.page.insert_text((ML + 26, my), "GitHub:    https://github.com/Amircacn", fontname="helv", fontsize=9.0, color=LINK_BLUE)
        self.page.insert_link({"kind": pymupdf.LINK_URI, "from": pymupdf.Rect(ML + 78, my - 10, ML + 310, my + 3), "uri": "https://github.com/Amircacn"})
        my += 16
        self.page.insert_text((ML + 26, my), "LinkedIn:  https://www.linkedin.com/in/amirhassankhalouzadeh/", fontname="helv", fontsize=9.0, color=LINK_BLUE)
        self.page.insert_link({"kind": pymupdf.LINK_URI, "from": pymupdf.Rect(ML + 78, my - 10, ML + 430, my + 3), "uri": "https://www.linkedin.com/in/amirhassankhalouzadeh/"})
        my += 16
        self.page.insert_text((ML + 26, my), "Stack & License:  C++17 / Qt6 / VTK / Eigen / BTK  |  Open-Source BSD-3-Clause", fontname="helv", fontsize=8.8, color=TEXT)
        self.y += box_h + 14

    def add_footers(self):
        n = len(self.doc)
        for i in range(n):
            p = self.doc[i]
            p.draw_line((ML, H - 34), (W - MR, H - 34), color=BORDER, width=0.6)
            p.insert_text(
                (ML, H - 22),
                "OpenMokka v0.8.0 (BSD-3-Clause) - Amirhassan Khalouzadeh | github.com/Amircacn",
                fontname="helv", fontsize=7.6, color=MUTED,
            )
            p.insert_text((W - MR - 52, H - 22), f"Page {i + 1} of {n}", fontname="hebo", fontsize=7.6, color=MUTED)


def main():
    OUT_PDF.parent.mkdir(parents=True, exist_ok=True)
    b = PdfBuilder()
    b.cover()

    b.h2("Quick Overview of OpenMokka Capabilities")
    b.table(
        ["Domain", "Included Tools & Algorithms"],
        [
            ["Motion Cleaning & Trajectory Editor", "Non-modal Gap & Frame Range Dock (Cortex/QTM workflow): manual Start..End frame selection, Cut Range, Cut Outside, Make Unnamed, MAD Spike Detector & Despiker, 6 Hz Range Smoothing, Copy/Paste Range, Jump Next Gap / Spike, and Targeted Single-Gap or Range Fill (Linear, Natural Cubic Spline, Monotone PCHIP, Pattern Donor Offset, Kabsch Rigid-Body SVD, Auto Smart Fill) with full Ctrl+Z Undo/Redo."],
            ["MarkerSets & Raw C3D Labeling", "Non-modal MarkerSet & Quick-ID Dock with 7 Standard Anatomical Presets (Plug-in Gait Lower & Full Body, ISB Lower Limb Wu 2002, ISB Upper Limb Wu 2005, CAST/IOR, Helen Hayes 15, OpenSim Gait2392), '+ New Marker Set' builder, 3D Viewport Quick ID Click Labeling, Segment Linking, Auto-Match, Swap Window, Stitch 2 Trajectories, Virtual Flag, Save/Load .mset / .mars XML."],
            ["EMG Processing & Fatigue", "1-Click EMG Pipeline (DC removal, 50/60 Hz Notch, 20-450 Hz Band-Pass, Full-Wave Rectification, Linear Envelope, optional %MVC scaling), Radix-2 Hann-window FFT Power Spectrum (MDF, MNF), Teager-Kaiser Energy Operator (TKEO) burst onsets, RMS, iEMG, ARV."],
            ["Force Plates & Balance", "Center of Pressure (COP) path length, mean velocity, AP/ML range & RMS, 95% Confidence Sway Ellipse Area, peak vertical GRF, vertical impulse, peak loading rate, and 3D GRF Butterfly visualization."],
            ["Gait Events & Cycles", "Optional 1-Click Auto Gait Cycle + configurable Force Plate (20 N hysteresis scaled by analog/point sample ratio) & Kinematic Marker detection (Zeni Pelvis-Relative Excursion & O'Connor Foot Velocity), Spatiotemporal summary (cadence, stride/step time & length, stance/swing %, double support, speed), 0-100% Cycle-Normalized CSV (101-point Mean +/- SD)."],
            ["Export & Automation", "Clean .c3d export, Cycle-Normalized Ensemble CSV (0-100%), Classic ASCII / STL / Image Series export, and Folder Batch Pipeline Processor."],
        ],
        [0.26, 0.74],
    )

    b.new_page()
    b.h1("1. User Interface Architecture")
    b.para("OpenMokka preserves classic Mokka's responsive C++ viewport while organizing every tool into a fixed 6-tab Office-style Ribbon Toolbar and two Cortex / Qualisys-inspired non-modal side docks next to the live 3D view.")

    b.h2("1.1 Ribbon Toolbar Tabs")
    b.table(
        ["Tab Name", "Toolbar Groups", "Actions Included"],
        [
            ["Home", "File, History, Quick Biomechanics, Views", "Open, Save, Save As, Reload, Undo (Ctrl+Z), Redo (Ctrl+Y), Marker Set & Raw C3D Labeling, Gap Inspector & Fill, Filter & Despike, Quick EMG Pipeline, Auto Gait Cycle (1-Click), 3D/Charts/Explorer layout presets."],
            ["Markers & Set", "MarkerSet & Raw C3D, Virtual & Geometry, Region of Interest", "MarkerSet & Quick-ID Dock/Tool, New Segment, Create Averaged Virtual Marker, Marker Distance, Joint Angle, Zoom ROI, Crop ROI, Reframe From 1."],
            ["Motion", "Trajectory Repair, Labeling & Export Clean C3D", "Gap Inspector & Range Dock, Filter & Despike Trajectories (Butterworth / Savitzky-Golay), MarkerSet & Raw C3D Labeling, Export C3D."],
            ["EMG & Force", "Fast EMG Workflow, Classic Analog Tools, Force Plate & Balance", "Quick EMG Pipeline (Filter + Envelope), 50/60 Hz Notch Filter, Fast EMG Analysis (Fatigue & Onset), Remove Offset, Filter, Rectify, Smooth, Scale, Force Plate & Balance COP Report, GRF Butterfly Toggle."],
            ["Gait & Cycles", "Optional 1-Click Auto, Detection & Analysis", "Auto Gait Cycle (1-Click), Gait Event Detection (Force Plate / Zeni / O'Connor), Gait Spatiotemporal Metrics, Export Cycle-Normalized CSV (0-100%)."],
            ["View & Export", "Export & Batch, Workspace Layouts, Inspect & Manual", "Export C3D, Export Cycle-Normalized CSV, Export ASCII, Batch Pipeline Processor, Layout Presets (Ctrl+1/2/3), Model Dock, File Info Dock, Metadata, Preferences, User Manual (PDF)."],
        ],
        [0.16, 0.25, 0.59],
    )

    b.h2("1.2 Workspace Docks & Interactive Views")
    b.bullet("Model Explorer Dock (Classic)", "Hierarchical tree of Markers, Virtual Markers, Segments, Analog Channels, Force Platforms, and Model Outputs. Supports drag-and-drop onto Charts, visibility toggles, and Visual Configuration (.mvc) presets.")
    b.bullet("Gap & Frame Range Dock (Non-Modal Motion Editor)", "Tabified on the left dock next to the 3D scene so you watch marker motion while editing exact frame ranges or single gaps.")
    b.bullet("MarkerSet & Quick-ID Dock (Non-Modal Labeling Editor)", "Tabified alongside the Gap Editor on the left dock. Keeps standard anatomical marker checklists right beside the 3D viewport.")
    b.bullet("3D Viewport (VTK OpenGL)", "Orbit, pan, zoom, pick markers, display trajectory trails, floor grid, force plates, COP paths, and 3D GRF butterflies. With Quick ID Mode checked, clicking a marker immediately assigns the highlighted anatomical label.")
    b.bullet("Charts & Multi-View Grid", "Synchronized 2D time-series plots of 3D coordinates, distances, joint angles, EMG signals, and GRF vectors linked to the TimeBar playhead.")
    b.bullet("TimeBar & Events Controller", "Play/pause, playback speed multiplier, Region-of-Interest (ROI) trim sliders, frame readout, and Foot Strike / Foot Off / General event markers.")
    b.bullet("File Info, Metadata & Logger Docks", "Inspects C3D point/analog sampling rates, calibration parameters, subjects, and detailed diagnostic messages.")

    b.new_page()
    b.h1("2. Step-by-Step Practical Workflows")

    b.h2("2.1 Cleaning & Labeling a Raw Unlabeled C3D")
    b.numbered(1, "Open Raw C3D", "Use Home -> Open (or drag-and-drop) to load a raw trial containing unlabeled markers (e.g., *0, *1, ...).")
    b.numbered(2, "Open MarkerSet & Quick-ID Dock", "Click Markers & Set -> Marker Set & Raw C3D Labeling (or View -> MarkerSet & Quick-ID).")
    b.numbered(3, "Choose Preset or '+ New Marker Set'", "Pick one of the 7 built-in anatomical presets, OR click '+ New Marker Set', enter a Set Name, type comma-separated marker labels (e.g., LASI, RASI, LHEE, LTOE), choose side colors (Left=Cyan/Green, Right=Orange/Red, Center=Gold), and click Add Names.")
    b.numbered(4, "Click-to-Label in 3D (Quick ID Mode)", "Check 'Quick ID Mode (Click 3D Marker)', select the first expected anatomical label, and click the corresponding marker sphere in the 3D viewport. OpenMokka assigns the name/color and auto-advances to the next label.")
    b.numbered(5, "Link Segments, Swap, & Stitch", "Select 2+ labeled markers in the C3D table and click Link Segments to build stick-figure bones. Use Swap (Start..End) to fix crossover swaps, or Stitch 2 Traj to merge broken fragments.")
    b.numbered(6, "Save MarkerSet (.mset)", "Click Save .mset to save custom sets as JSON for one-click reuse across future trials.")

    b.h2("2.2 Manual Frame Selection & Targeted Gap Filling")
    b.para("The Gap & Frame Range dock mirrors Motion Analysis Cortex and Qualisys QTM Trajectory Editor: you stay inside the live 3D view and target ONLY chosen markers and frame ranges.")
    b.numbered(1, "Select Target Marker(s)", "Click a marker in the 3D view, Model Explorer, or dock dropdown. Its gaps appear in the table (Marker | Start | End | Len | Recommended).")
    b.numbered(2, "Jump & Inspect", "Click any gap row -- or press Next Gap / Find Spike -- to jump the playhead directly to that frame.")
    b.numbered(3, "Define Exact Frame Range", "Scrub the TimeBar playhead and click '= Now' next to Start and End (or click 'ROI -> Range' or type exact frames).")
    b.numbered(4, "Edit Only Selected Range", "Cut Range blanks bad frames (residual = -1); Cut Outside blanks everything outside [Start, End]; Make Unnamed splits [Start, End] out into an anonymous trajectory (undoable); Despike Range and Smooth 6 Hz clean only [Start, End]; Copy/Paste transfers coordinate segments.")
    b.numbered(5, "Fill Only Selected Gap/Range", "Pick Linear, Cubic Spline, PCHIP, Pattern (1 donor), Rigid-Body SVD (>=3 donors), or Auto Smart Fill, then click 'Fill Selected' (targeted) or 'Auto-Fill All'. Press Ctrl+Z at any time to undo.")

    b.h2("2.3 Quick EMG, Force Plate Balance & Gait Cycles")
    b.bullet("Quick EMG Pipeline", "Under EMG & Force, select EMG channels, adjust Band-Pass (default 20-450 Hz), enable 50/60 Hz Notch, Rectify, Linear Envelope (default 6 Hz), and optional %MVC. Envelope channels (suffix _ENV) are appended directly to the trial.")
    b.bullet("Fast EMG Fatigue & TKEO Analysis", "Computes RMS, iEMG, ARV, FFT Median Frequency (MDF), Mean Frequency (MNF), and automatic Teager-Kaiser Energy Operator muscle activation bursts.")
    b.bullet("Force Plate & Balance COP Report", "Computes vertical GRF peak, impulse, loading rate, COP path length, mean velocity, ML/AP excursion, and 95% confidence sway ellipse area.")
    b.bullet("Optional 1-Click Auto Gait Cycle", "Click Gait & Cycles -> Auto Gait Cycle (1-Click) to automatically detect Foot Strike / Foot Off events (Force Plates if active GRF >= 20 N, else Kinematic Zeni/O'Connor) and report cadence, stride/step time & length, stance/swing %, and speed.")
    b.bullet("Export Clean C3D & 0-100% Ensemble CSV", "Save your fully labeled and repaired trial via Export C3D (.c3d), or export 101-point Mean +/- SD cycle waveforms via Export Cycle-Normalized CSV.")

    b.new_page()
    b.h1("3. Built-In Standard MarkerSets")
    b.table(
        ["Preset Name", "Count", "Key Anatomical Landmarks & Reference Standard"],
        [
            ["Plug-in Gait (Lower Limb)", "16", "Pelvis & lower extremity: LASI, RASI, LPSI, RPSI, LTHI, LKNE, LTIB, LANK, LHEE, LTOE, RTHI, RKNE, RTIB, RANK, RHEE, RTOE."],
            ["Plug-in Gait (Full Body)", "39", "Vicon PiG 39-marker full-body set adding thorax/spine (C7, T10, CLAV, STRN, RBAK), head (LFHD, RFHD, LBHD, RBHD), and upper limbs (SHO, UPA, ELB, FRM, WRA, WRB, FIN)."],
            ["ISB Lower Limb (Wu et al. 2002)", "22", "ISB standard lower limb: Pelvis ASIS/PSIS, thigh epicondyles (LFE, MFE), shank tibial tuberosity & malleoli (LM, MM), foot calcaneus & metatarsals (D1M, D2M, D5M)."],
            ["ISB Upper Limb (Wu et al. 2005)", "21", "ISB standard upper extremity: Thorax (IJ, PX, C7, T8), scapula/clavicle (SC, AC, AA, TS, AI), humerus (EL, EM), forearm/hand (RS, US, MCP2, MCP5)."],
            ["CAST / IOR Lower Body", "26", "Cappozzo / Leardini anatomical & rigid-cluster landmarks (GT, LE, ME, HF, TT, LM, MM, CA, FM, VM)."],
            ["Helen Hayes (15 Markers)", "15", "Classic clinical gait set with SACR, bilateral ASIS, thigh/shank wands, knee, ankle, heel, and toe markers."],
            ["OpenSim Gait2392 / Rajagopal", "31", "OpenSim-ready trunk, pelvis, rigid thigh/shank technical clusters, medial/lateral condyles, and foot markers."],
        ],
        [0.25, 0.08, 0.67],
    )
    b.tip_box("Custom Formats", "Custom MarkerSets save as portable OpenMokka JSON (.mset / .json) and can also import Motion Analysis / Cortex .mars XML marker definitions.")

    b.h1("4. Mathematical & Algorithmic Reference")
    b.para("All algorithms below run in native C++17 inside Tools/Mokka/Biomech/ using Eigen double precision and BTK.")

    b.h2("4.1 Zero-Lag Butterworth, RBJ Notch & Savitzky-Golay Filters")
    b.eq_box(
        "1) Zero-Lag Butterworth (Winter 2-pass cutoff correction + filtfilt):\n"
        "   For order n (even >= 2), sampling rate f_s, cutoff f_c, C(n) = (2^(1/4) - 1)^(-1 / (2n))\n"
        "   w_adj = tan(pi * f_c / f_s) * C(n) [low-pass]  |  tan(pi * f_c / f_s) / C(n) [high-pass]\n"
        "   Executed forward & backward across contiguous non-gap spans with reflected edges -> 0 phase lag.\n\n"
        "2) RBJ Biquad Zero-Phase Notch Filter (50/60 Hz mains removal, default Q = 30.0):\n"
        "   w0 = 2 * pi * f0 / f_s,   alpha = sin(w0) / (2 * Q)\n"
        "   b = [1, -2*cos(w0), 1] / (1+alpha),   a = [1, -2*cos(w0)/(1+alpha), (1-alpha)/(1+alpha)]\n\n"
        "3) Savitzky-Golay Polynomial Smoother (odd window w = 2h + 1, polynomial degree p):\n"
        "   A_{i,j} = i^j (i in [-h,h], j in [0,p]),  (A^T A) c = e_0,  g = A c,  y_hat[i] = sum g[k+h]*y[i+k]"
    )

    b.h2("4.2 MAD Robust Trajectory Spike Detector & Despiker")
    b.eq_box(
        "Step speeds: d_i = ||r_i - r_{i-1}||_2   (across valid adjacent pairs)\n"
        "MAD scale:   sigma_MAD = 1.4826 * median(|d - median(d)|)\n"
        "Threshold:   L = median(d) + k * max(sigma_MAD, 1e-6)\n"
        "Outlier rule: For local neighbor median m_i over [i-3, i+3] \\ {i}, if ||r_i - m_i||_2 > L * maxConsecutive,\n"
        "              frame i is marked invalid (residual = -1.0) ready for clean gap reconstruction."
    )

    b.new_page()
    b.h2("4.3 Marker Gap-Filling Methods")
    b.table(
        ["Method", "Exact Mathematical Formulation"],
        [
            ["Linear", "r(f) = (1 - t)*r(f_L) + t*r(f_R) with t = (f - f_L) / (f_R - f_L). Best for <= 5 frames."],
            ["Natural Cubic Spline", "C^2 piecewise cubic polynomial through up to 4 valid boundary knots per side; tridiagonal second-derivative solver with natural boundary conditions M_0 = M_{m-1} = 0."],
            ["Monotone PCHIP", "Fritsch-Carlson Piecewise Cubic Hermite interpolation using weighted harmonic mean slopes: preserves local monotonicity and prevents cubic overshoot near rapid impacts."],
            ["Pattern (Donor Offset)", "Single co-moving donor d(f) with linearly interpolated offset: offset(f) = (1-t)*(r(f_L)-d(f_L)) + t*(r(f_R)-d(f_R)), r_rec(f) = d(f) + offset(f)."],
            ["Rigid-Body SVD (Kabsch)", "Requires >= 3 rigid segment donors. Solves optimal rotation R in SO(3) and translation T from boundary reference frame(s) via Jacobi SVD of cross-covariance H = sum (p_i - mu_p)(q_i - mu_q)^T = U Sigma V^T, R = V diag(1, 1, det(V U^T)) U^T, then linearly blends left & right boundary reconstructions across the gap."],
        ],
        [0.24, 0.76],
    )

    b.h2("4.4 EMG Spectral (MDF / MNF) & TKEO Burst Onset")
    b.eq_box(
        "Band-Pass & Envelope:  x_bp = Butterworth_BP(x - mean(x), 20..450 Hz, 4th-order zero-lag)\n"
        "                       env  = Butterworth_LP(|x_bp|, 6 Hz, 4th-order zero-lag);  %MVC = 100 * env / MVC_peak\n"
        "Time-Domain Metrics:   RMS = sqrt((1/N)*sum x^2),   iEMG = sum |x| / f_s,   ARV = (1/N)*sum |x|\n"
        "FFT Spectrum:          Zero-padded Radix-2 FFT with Hann window w[k] = 0.5*(1 - cos(2*pi*k/(L-1))), PSD P_j = |X_j|^2\n"
        "  Median Freq (MDF):   smallest f_m with  sum_{j=0..m} P_j >= 0.5 * sum P_j\n"
        "  Mean Freq (MNF):     MNF = (sum f_j * P_j) / (sum P_j)\n"
        "Teager-Kaiser (TKEO):  Psi[x_n] = x_n^2 - x_{n-1} * x_{n+1}\n"
        "  Burst Condition:     |Psi[n]| > mean_quiet + k_th * sd_quiet   (bridging <= 20 ms, min duration >= 30 ms)"
    )

    b.h2("4.5 Force Plate COP Balance & 95% Sway Ellipse")
    b.eq_box(
        "Path Length = sum_{i=1..M-1} sqrt((x_i - x_{i-1})^2 + (y_i - y_{i-1})^2),   Mean Velocity = Path Length / Duration\n"
        "2x2 Covariance Matrix C of centered COP (x_i - x_bar, y_i - y_bar) -> eigenvalues lambda_1, lambda_2\n"
        "95% Confidence Sway Ellipse Area = pi * chi2_{0.95, 2} * sqrt(lambda_1 * lambda_2),   chi2_{0.95, 2} = 5.991465\n"
        "Vertical Impulse = integral F_vert(t) dt,     Peak Loading Rate = max(dF_vert / dt)"
    )

    b.h2("4.6 Gait Event Detection & Cycle Normalization")
    b.bullet("Force Plate Events (Dual-Rate Analog/Point)", "Vertical GRF sampled at analog rate (ratio = analogSamples / pointFrames) triggers Foot Strike (>= 20 N, >= 50 ms persistence) and Foot Off (< 20 N), mapped accurately to acquisition frame firstFrame + analogIdx / ratio and matched to Left/Right foot proximity.")
    b.bullet("Kinematic Zeni Excursion", "Projects pelvis-relative heel excursion (r_heel - r_pelvis) . u_prog for Foot Strike local maxima and toe excursion (r_toe - r_pelvis) . u_prog for Foot Off local minima (6 Hz zero-lag smoothed).")
    b.bullet("Kinematic O'Connor Foot Velocity", "Identifies Foot Strike from vertical heel velocity troughs and Foot Off from vertical foot velocity peaks.")
    b.bullet("Cycle Normalization (0-100%)", "Consecutive same-side Foot Strikes [f_0, f_1] are linearly interpolated onto 101 points (0%..100%) and averaged into Mean +/- SD ensemble waveforms.")

    b.new_page()
    b.h1("5. Cross-Platform Builds & Installation (Windows & macOS)")
    b.table(
        ["Platform", "Package Artifacts", "Installation & Usage Notes"],
        [
            ["Windows 10 / 11 (x64)", "OpenMokka-0.8.0-win64-portable.zip\nOpenMokka-0.8.0-win64-setup.exe", "Self-contained Qt6 + VTK + MinGW DLLs and PDF help under MokkaHelp/OpenMokka_User_Manual.pdf. Portable ZIP runs directly from any folder or USB drive."],
            ["macOS (Apple Silicon arm64)", "OpenMokka-0.8.0-macOS-arm64.dmg", "Self-contained OpenMokka.app bundle with Qt6, VTK dylibs, custom Mokka.icns, and PDF help under Contents/Resources/MokkaHelp/. Note: For unsigned open-source builds, Control-click OpenMokka.app -> Open (or run 'xattr -cr /Applications/OpenMokka.app') on first launch."],
        ],
        [0.24, 0.30, 0.46],
    )

    b.tip_box(
        "Source Code & Open-Source Contributions",
        "GitHub: https://github.com/Amircacn  |  LinkedIn: https://www.linkedin.com/in/amirhassankhalouzadeh/ -- Built with CMake, Ninja, Qt6, VTK 9, Eigen, and BTK under BSD-3-Clause."
    )

    b.add_footers()
    b.doc.save(str(OUT_PDF))
    print(f"Wrote {OUT_PDF} ({len(b.doc)} pages, {OUT_PDF.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
