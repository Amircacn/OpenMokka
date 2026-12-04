#include "RibbonToolbarWidget.h"
#include "ToolsManager.h"

#include <QAction>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>

RibbonToolbarWidget::RibbonToolbarWidget(ToolsManager* toolsManager,
                                         QAction* actionOpen,
                                         QAction* actionSave,
                                         QAction* actionSaveAs,
                                         QAction* actionReload,
                                         QAction* actionUndo,
                                         QAction* actionRedo,
                                         QAction* actionExportC3D,
                                         QAction* actionExportASCII,
                                         QAction* actionCreateMarker,
                                         QAction* actionDistMarker,
                                         QAction* actionAngleMarker,
                                         QAction* actionLayout3DOnly,
                                         QAction* actionLayout3DVerbose,
                                         QAction* actionLayout3DCharts,
                                         QAction* actionModelDock,
                                         QAction* actionInfoDock,
                                         QAction* actionMetadata,
                                         QAction* actionPrefs,
                                         QAction* actionZoomRoi,
                                         QAction* actionCropRoi,
                                         QAction* actionReframe,
                                         QAction* actionButterfly,
                                         QAction* actionNewSegment,
                                         QAction* actionHelp,
                                         QWidget* parent)
: QToolBar(tr("Ribbon Toolbar"), parent)
{
  this->setObjectName("MokkaProRibbonToolbar");
  this->setMovable(false);
  this->setFloatable(false);
  this->setAllowedAreas(Qt::TopToolBarArea);

  this->mp_Tabs = new QTabWidget(this);
  this->mp_Tabs->setDocumentMode(true);
  this->mp_Tabs->setMaximumHeight(104);
  this->mp_Tabs->setStyleSheet(
      "QTabWidget::pane { border-top: 1px solid #b8c0c8; background: #f4f6f8; }"
      "QTabBar::tab { padding: 4px 14px; margin-right: 2px; border: 1px solid transparent; "
      "  border-bottom: none; border-top-left-radius: 3px; border-top-right-radius: 3px; font-weight: 500; }"
      "QTabBar::tab:selected { background: #f4f6f8; border-color: #b8c0c8; color: #0f4c81; font-weight: bold; }"
      "QTabBar::tab:!selected { background: #e6eaee; color: #333; }"
      "QToolButton { border: 1px solid transparent; border-radius: 3px; padding: 3px 6px; background: transparent; }"
      "QToolButton:hover:!disabled { background: #dce6f2; border-color: #8eb4dc; }"
      "QToolButton:pressed:!disabled { background: #c5d9ef; }"
      "QToolButton:disabled { color: #8c959e; }");

  auto buildTab = [&](const QString& title, const QList<QPair<QString, QList<QAction*>>>& groups) {
    QWidget* page = new QWidget(this->mp_Tabs);
    QHBoxLayout* hlay = new QHBoxLayout(page);
    hlay->setContentsMargins(6, 3, 6, 2);
    hlay->setSpacing(6);
    for (int i = 0; i < groups.size(); ++i)
    {
      hlay->addWidget(this->createGroup(groups[i].first, groups[i].second, page));
      if (i + 1 < groups.size())
      {
        QFrame* sep = new QFrame(page);
        sep->setFrameShape(QFrame::VLine);
        sep->setFrameShadow(QFrame::Sunken);
        hlay->addWidget(sep);
      }
    }
    hlay->addStretch(1);
    this->mp_Tabs->addTab(page, title);
  };

  QIcon icOpen(":/Resources/Images/open.png");
  QIcon icSave(":/Resources/Images/save.png");
  QIcon icEdit(":/Resources/Images/edit.png");
  QIcon icMarkers(":/Resources/Images/markers.png");
  QIcon icVirt(":/Resources/Images/virtual-markers.png");
  QIcon icTraj(":/Resources/Images/trajectory_active.png");
  QIcon icProc(":/Resources/Images/process.png");
  QIcon icCurve(":/Resources/Images/chart_curve.png");
  QIcon icLine(":/Resources/Images/chart_line.png");
  QIcon icFP(":/Resources/Images/forceplate-16.png");
  QIcon icEvR(":/Resources/Images/event_right.png");
  QIcon icEvGen(":/Resources/Images/event_general.png");
  QIcon icEvOpt(":/Resources/Images/event_options.png");
  QIcon icLayout(":/Resources/Images/layout.png");
  QIcon icInfo(":/Resources/Images/info.png");
  QIcon icPrefs(":/Resources/Images/general_preferences.png");
  QIcon icAcqOpt(":/Resources/Images/acquisition_options.png");

  if (actionOpen && actionOpen->icon().isNull()) actionOpen->setIcon(icOpen);
  if (actionSave && actionSave->icon().isNull()) actionSave->setIcon(icSave);
  if (actionSaveAs && actionSaveAs->icon().isNull()) actionSaveAs->setIcon(icSave);
  if (actionReload && actionReload->icon().isNull()) actionReload->setIcon(icAcqOpt);
  if (actionUndo && actionUndo->icon().isNull()) actionUndo->setIcon(QIcon(":/Resources/Images/1uparrow.png"));
  if (actionRedo && actionRedo->icon().isNull()) actionRedo->setIcon(QIcon(":/Resources/Images/1downarrow.png"));
  if (actionExportC3D && actionExportC3D->icon().isNull()) actionExportC3D->setIcon(icSave);
  if (actionExportASCII && actionExportASCII->icon().isNull()) actionExportASCII->setIcon(icLine);
  if (actionCreateMarker && actionCreateMarker->icon().isNull()) actionCreateMarker->setIcon(icVirt);
  if (actionDistMarker && actionDistMarker->icon().isNull()) actionDistMarker->setIcon(icMarkers);
  if (actionAngleMarker && actionAngleMarker->icon().isNull()) actionAngleMarker->setIcon(icCurve);
  if (actionLayout3DOnly && actionLayout3DOnly->icon().isNull()) actionLayout3DOnly->setIcon(icLayout);
  if (actionLayout3DVerbose && actionLayout3DVerbose->icon().isNull()) actionLayout3DVerbose->setIcon(icLayout);
  if (actionLayout3DCharts && actionLayout3DCharts->icon().isNull()) actionLayout3DCharts->setIcon(QIcon(":/Resources/Images/horizontalsplit-16.png"));
  if (actionModelDock && actionModelDock->icon().isNull()) actionModelDock->setIcon(icMarkers);
  if (actionInfoDock && actionInfoDock->icon().isNull()) actionInfoDock->setIcon(icInfo);
  if (actionMetadata && actionMetadata->icon().isNull()) actionMetadata->setIcon(icInfo);
  if (actionPrefs && actionPrefs->icon().isNull()) actionPrefs->setIcon(icPrefs);
  if (actionZoomRoi && actionZoomRoi->icon().isNull()) actionZoomRoi->setIcon(icAcqOpt);
  if (actionCropRoi && actionCropRoi->icon().isNull()) actionCropRoi->setIcon(icEdit);
  if (actionReframe && actionReframe->icon().isNull()) actionReframe->setIcon(icAcqOpt);
  if (actionButterfly && actionButterfly->icon().isNull()) actionButterfly->setIcon(icFP);
  if (actionNewSegment && actionNewSegment->icon().isNull()) actionNewSegment->setIcon(QIcon(":/Resources/Images/link2.png"));
  if (actionHelp && actionHelp->icon().isNull()) actionHelp->setIcon(icInfo);

  // Registered Tool Actions
  QAction* actMarkerSet   = this->safeToolAction(toolsManager, tr("Marker Set && Raw C3D Labeling..."), icMarkers, tr("Define MarkerSet, rename/swap/stitch trajectories, clean raw C3D"));
  QAction* actGapFill     = this->safeToolAction(toolsManager, tr("Gap Inspector && Fill..."), icTraj, tr("Inspect & fill occluded marker gaps (Spline/PCHIP/Pattern/Rigid-Body SVD)"));
  QAction* actFilterPts   = this->safeToolAction(toolsManager, tr("Filter && Despike Trajectories..."), icProc, tr("Despike & zero-lag Butterworth / Savitzky-Golay filter on 3D markers"));

  QAction* actEmgPipe     = this->safeToolAction(toolsManager, tr("Quick EMG Pipeline (Filter + Envelope)..."), icCurve, tr("1-click DC + Notch + Band-Pass + Rectify + Envelope + %MVC"));
  QAction* actNotch       = this->safeToolAction(toolsManager, tr("Notch Filter (50/60 Hz Powerline)..."), icProc, tr("Zero-phase 50/60 Hz mains hum filter"));
  QAction* actEmgStats    = this->safeToolAction(toolsManager, tr("Fast EMG Analysis (Fatigue && Onset)..."), icLine, tr("RMS, iEMG, FFT MDF/MNF fatigue spectrum & TKEO burst onsets"));
  QAction* actForceRep    = this->safeToolAction(toolsManager, tr("Force Plate && Balance COP Report..."), icFP, tr("COP path, velocity, 95% sway ellipse area, peak GRF, impulse, loading rate"));

  QAction* actAutoGait    = this->safeToolAction(toolsManager, tr("Auto Gait Cycle (1-Click)"), icEvR, tr("Optional 1-click automatic Foot Strike / Foot Off detection + Cycle metrics"));
  QAction* actGaitDetect  = this->safeToolAction(toolsManager, tr("Gait Event Detection..."), icEvOpt, tr("Force Plate & Marker Kinematic (Zeni / O'Connor) gait event detection"));
  QAction* actSpatio      = this->safeToolAction(toolsManager, tr("Gait Spatiotemporal Metrics..."), icEvGen, tr("Cadence, stride/step time & length, stance/swing %, speed"));

  QAction* actCycleCsv    = this->safeToolAction(toolsManager, tr("Export Cycle-Normalized CSV (0-100%)..."), icCurve, tr("Export 101-point ensemble Mean +/- SD across gait cycles"));
  QAction* actBatch       = this->safeToolAction(toolsManager, tr("Batch Pipeline Processor (Folder)..."), icProc, tr("Batch process folder of C3D files"));

  // Classic analog tools too
  QAction* actRemOffset   = this->safeToolAction(toolsManager, tr("Remove Offset"), icEdit);
  QAction* actFilterAna   = this->safeToolAction(toolsManager, tr("Filter"), icProc);
  QAction* actRectAna     = this->safeToolAction(toolsManager, tr("Rectify"), icLine);
  QAction* actSmoothAna   = this->safeToolAction(toolsManager, tr("Smooth"), icCurve);
  QAction* actScaleAna    = this->safeToolAction(toolsManager, tr("Scale"), icEdit);

  // Tab 1: Home (quick everyday actions + highlights)
  buildTab(tr("Home"), {
      {tr("File"), {actionOpen, actionSave, actionSaveAs, actionReload}},
      {tr("History"), {actionUndo, actionRedo}},
      {tr("Quick Biomechanics"), {actMarkerSet, actGapFill, actFilterPts, actEmgPipe, actAutoGait}},
      {tr("Views"), {actionLayout3DVerbose, actionLayout3DCharts, actionModelDock}}
  });

  // Tab 2: Labeling & MarkerSet
  buildTab(tr("Markers & Set"), {
      {tr("MarkerSet & Raw C3D"), {actMarkerSet, actionNewSegment}},
      {tr("Virtual & Geometry"), {actionCreateMarker, actionDistMarker, actionAngleMarker}},
      {tr("Region of Interest"), {actionZoomRoi, actionCropRoi, actionReframe}}
  });

  // Tab 3: Motion Processing
  buildTab(tr("Motion"), {
      {tr("Trajectory Repair"), {actGapFill, actFilterPts}},
      {tr("Labeling & Export Clean C3D"), {actMarkerSet, actionExportC3D}}
  });

  // Tab 4: EMG & Force
  buildTab(tr("EMG & Force"), {
      {tr("Fast EMG Workflow"), {actEmgPipe, actNotch, actEmgStats}},
      {tr("Classic Analog Tools"), {actRemOffset, actFilterAna, actRectAna, actSmoothAna, actScaleAna}},
      {tr("Force Plate & Balance"), {actForceRep, actionButterfly}}
  });

  // Tab 5: Gait & Cycles
  buildTab(tr("Gait & Cycles"), {
      {tr("Optional 1-Click Auto"), {actAutoGait}},
      {tr("Detection & Analysis"), {actGaitDetect, actSpatio, actCycleCsv}}
  });

  // Tab 6: View & Export
  buildTab(tr("View & Export"), {
      {tr("Export & Batch"), {actionExportC3D, actCycleCsv, actionExportASCII, actBatch}},
      {tr("Workspace Layouts"), {actionLayout3DOnly, actionLayout3DVerbose, actionLayout3DCharts}},
      {tr("Inspect & Manual"), {actionModelDock, actionInfoDock, actionMetadata, actionPrefs, actionHelp}}
  });

  this->addWidget(this->mp_Tabs);
}

QAction* RibbonToolbarWidget::safeToolAction(ToolsManager* mgr, const QString& exactText, const QIcon& icon, const QString& statusTip)
{
  if (!mgr) return 0;
  QAction* act = mgr->toolAction(exactText);
  if (act)
  {
    if (!icon.isNull() && act->icon().isNull()) act->setIcon(icon);
    if (!statusTip.isEmpty()) act->setToolTip(statusTip);
  }
  return act;
}

QToolButton* RibbonToolbarWidget::makeRibbonButton(QAction* action, const QIcon& fallbackIcon, const QString& labelOverride, QWidget* parent)
{
  QToolButton* btn = new QToolButton(parent);
  btn->setDefaultAction(action);
  btn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
  btn->setIconSize(QSize(20, 20));
  if (action && action->icon().isNull() && !fallbackIcon.isNull())
    btn->setIcon(fallbackIcon);
  if (!labelOverride.isEmpty())
    btn->setText(labelOverride);
  // Shorten long ellipses/mnemonics nicely for compact ribbon labels
  QString txt = btn->text();
  txt.remove("&&");
  txt.replace("&", "");
  if (txt.endsWith("...")) txt.chop(3);
  if (txt.length() > 22)
  {
    int sp = txt.lastIndexOf(' ', 20);
    if (sp > 6) txt.replace(sp, 1, '\n');
  }
  btn->setText(txt);
  return btn;
}

QWidget* RibbonToolbarWidget::createGroup(const QString& title, const QList<QAction*>& actions, QWidget* tab)
{
  QWidget* box = new QWidget(tab);
  QVBoxLayout* vlay = new QVBoxLayout(box);
  vlay->setContentsMargins(2, 1, 2, 1);
  vlay->setSpacing(1);

  QHBoxLayout* btnRow = new QHBoxLayout();
  btnRow->setContentsMargins(0, 0, 0, 0);
  btnRow->setSpacing(2);
  for (QAction* act : actions)
  {
    if (!act) continue;
    btnRow->addWidget(this->makeRibbonButton(act, QIcon(), QString(), box));
  }
  vlay->addLayout(btnRow);

  QLabel* cap = new QLabel(title, box);
  cap->setAlignment(Qt::AlignCenter);
  cap->setStyleSheet("font-size: 9px; color: #5c6670;");
  vlay->addWidget(cap);
  return box;
}
