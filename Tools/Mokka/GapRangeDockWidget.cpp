#include "GapRangeDockWidget.h"
#include "Acquisition.h"
#include "Model.h"
#include "TimeEventControlerWidget.h"
#include "UndoCommands.h"
#include "LoggerMessage.h"
#include "Biomech/SignalProcessing.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTableWidget>
#include <QUndoStack>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

GapRangeDockWidget::GapRangeDockWidget(QWidget* parent)
: QDockWidget(tr("Motion Editor: Frame Range & Gap Fill"), parent),
  mp_Acquisition(0),
  mp_Model(0),
  mp_TimeControler(0),
  mp_UndoStack(0),
  m_HasClipboard(false)
{
  this->setObjectName("GapRangeDockWidget");
  this->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
  this->buildUi();
  this->setEnabled(false);
}

void GapRangeDockWidget::buildUi()
{
  QScrollArea* scroll = new QScrollArea(this);
  scroll->setWidgetResizable(true);
  QWidget* container = new QWidget(scroll);
  QVBoxLayout* root = new QVBoxLayout(container);
  root->setContentsMargins(6, 6, 6, 6);
  root->setSpacing(6);

  // 1. Target & Frame Range Selection (Cortex Style)
  QGroupBox* rangeGrp = new QGroupBox(tr("1. Selected Frame Range & Target (Cortex Mode)"), container);
  QVBoxLayout* rLay = new QVBoxLayout(rangeGrp);
  rLay->setSpacing(4);

  QHBoxLayout* scopeRow = new QHBoxLayout();
  this->mp_ScopeCombo = new QComboBox(rangeGrp);
  this->mp_ScopeCombo->addItem(tr("Selected Marker(s)"), 0);
  this->mp_ScopeCombo->addItem(tr("All Markers"), 1);
  this->mp_TargetLabel = new QLabel(tr("<i>None selected — click marker in 3D or Explorer</i>"), rangeGrp);
  this->mp_TargetLabel->setWordWrap(true);
  scopeRow->addWidget(this->mp_ScopeCombo);
  rLay->addLayout(scopeRow);
  rLay->addWidget(this->mp_TargetLabel);

  QGridLayout* frameGrid = new QGridLayout();
  this->mp_StartSpin = new QSpinBox(rangeGrp);
  this->mp_EndSpin = new QSpinBox(rangeGrp);
  this->mp_StartSpin->setRange(1, 1);
  this->mp_EndSpin->setRange(1, 1);
  QPushButton* startNowBtn = new QPushButton(tr("= Now"), rangeGrp);
  QPushButton* endNowBtn = new QPushButton(tr("= Now"), rangeGrp);
  startNowBtn->setMaximumWidth(54);
  endNowBtn->setMaximumWidth(54);
  frameGrid->addWidget(new QLabel(tr("Start:")), 0, 0);
  frameGrid->addWidget(this->mp_StartSpin, 0, 1);
  frameGrid->addWidget(startNowBtn, 0, 2);
  frameGrid->addWidget(new QLabel(tr("End:")), 1, 0);
  frameGrid->addWidget(this->mp_EndSpin, 1, 1);
  frameGrid->addWidget(endNowBtn, 1, 2);
  rLay->addLayout(frameGrid);

  QHBoxLayout* roiBtns = new QHBoxLayout();
  QPushButton* fromRoiBtn = new QPushButton(tr("From TimeBar"), rangeGrp);
  QPushButton* toRoiBtn = new QPushButton(tr("Show on TimeBar"), rangeGrp);
  roiBtns->addWidget(fromRoiBtn);
  roiBtns->addWidget(toRoiBtn);
  rLay->addLayout(roiBtns);

  QGridLayout* editGrid = new QGridLayout();
  QPushButton* cutBtn = new QPushButton(tr("Cut Range (Blank)"), rangeGrp);
  QPushButton* cutOutBtn = new QPushButton(tr("Cut Outside"), rangeGrp);
  QPushButton* despikeBtn = new QPushButton(tr("Despike Range"), rangeGrp);
  QPushButton* smoothBtn = new QPushButton(tr("Smooth Range"), rangeGrp);
  QPushButton* unnamedBtn = new QPushButton(tr("Make Unnamed"), rangeGrp);
  QPushButton* copyBtn = new QPushButton(tr("Copy"), rangeGrp);
  QPushButton* pasteBtn = new QPushButton(tr("Paste @ Now"), rangeGrp);

  this->mp_SmoothCutoffSpin = new QDoubleSpinBox(rangeGrp);
  this->mp_SmoothCutoffSpin->setRange(1.0, 40.0);
  this->mp_SmoothCutoffSpin->setValue(6.0);
  this->mp_SmoothCutoffSpin->setSuffix(" Hz");

  cutBtn->setToolTip(tr("Blank corrupted frames [Start..End] into an explicit gap (residual = -1)"));
  cutOutBtn->setToolTip(tr("Keep ONLY frames [Start..End] for target markers; blank frames outside"));
  unnamedBtn->setToolTip(tr("Split frames [Start..End] into a new *Unlabeled trajectory"));

  editGrid->addWidget(cutBtn, 0, 0);
  editGrid->addWidget(cutOutBtn, 0, 1);
  editGrid->addWidget(despikeBtn, 1, 0);
  editGrid->addWidget(smoothBtn, 1, 1);
  editGrid->addWidget(new QLabel(tr("Cutoff:")), 2, 0);
  editGrid->addWidget(this->mp_SmoothCutoffSpin, 2, 1);
  editGrid->addWidget(copyBtn, 3, 0);
  editGrid->addWidget(pasteBtn, 3, 1);
  editGrid->addWidget(unnamedBtn, 4, 0, 1, 2);
  rLay->addLayout(editGrid);
  root->addWidget(rangeGrp);

  // 2. Live Gap Inspector & Navigation (QTM / Cortex Side Panel)
  QGroupBox* gapGrp = new QGroupBox(tr("2. Interactive Gap Inspector (Click Gap -> Jump 3D View)"), container);
  QVBoxLayout* gLay = new QVBoxLayout(gapGrp);
  gLay->setSpacing(4);

  QHBoxLayout* navRow = new QHBoxLayout();
  this->mp_FilterByMarkerCheck = new QCheckBox(tr("Selected Marker Only"), gapGrp);
  QPushButton* nextGapBtn = new QPushButton(tr("Next Gap >"), gapGrp);
  QPushButton* nextSpikeBtn = new QPushButton(tr("Find Spike >"), gapGrp);
  navRow->addWidget(this->mp_FilterByMarkerCheck);
  navRow->addWidget(nextGapBtn);
  navRow->addWidget(nextSpikeBtn);
  gLay->addLayout(navRow);

  this->mp_GapSummaryLabel = new QLabel(gapGrp);
  gLay->addWidget(this->mp_GapSummaryLabel);

  this->mp_GapTable = new QTableWidget(0, 4, gapGrp);
  this->mp_GapTable->setHorizontalHeaderLabels(QStringList() << tr("Marker") << tr("Start") << tr("End") << tr("Len"));
  this->mp_GapTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  this->mp_GapTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
  this->mp_GapTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  this->mp_GapTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
  this->mp_GapTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  this->mp_GapTable->setMinimumHeight(140);
  gLay->addWidget(this->mp_GapTable, 1);
  root->addWidget(gapGrp, 1);

  // 3. Targeted Fill Controls (Does NOT touch other gaps unless requested!)
  QGroupBox* fillGrp = new QGroupBox(tr("3. Fill Selected Gap / Frame Range"), container);
  QVBoxLayout* fLay = new QVBoxLayout(fillGrp);
  fLay->setSpacing(4);

  this->mp_MethodCombo = new QComboBox(fillGrp);
  this->mp_MethodCombo->addItem(tr("Auto Smart (Spline / PCHIP / Pattern / Rigid)"),
                                static_cast<int>(mokka::biomech::GapFillMethod::AutoSmart));
  this->mp_MethodCombo->addItem(tr("Cubic Spline (C2 Smooth)"),
                                static_cast<int>(mokka::biomech::GapFillMethod::CubicSpline));
  this->mp_MethodCombo->addItem(tr("PCHIP (Shape-Preserving)"),
                                static_cast<int>(mokka::biomech::GapFillMethod::PCHIP));
  this->mp_MethodCombo->addItem(tr("Linear Interpolation"),
                                static_cast<int>(mokka::biomech::GapFillMethod::Linear));
  this->mp_MethodCombo->addItem(tr("Pattern Fill (1 Donor Marker)"),
                                static_cast<int>(mokka::biomech::GapFillMethod::PatternDonor));
  this->mp_MethodCombo->addItem(tr("Rigid-Body SVD (3+ Same-Segment Donors)"),
                                static_cast<int>(mokka::biomech::GapFillMethod::RigidBodySVD));
  fLay->addWidget(this->mp_MethodCombo);

  fLay->addWidget(new QLabel(tr("Donor Markers (checked for Pattern / Rigid-Body):"), fillGrp));
  this->mp_DonorList = new QListWidget(fillGrp);
  this->mp_DonorList->setMaximumHeight(95);
  fLay->addWidget(this->mp_DonorList);

  QPushButton* fillTargetBtn = new QPushButton(tr("Fill Selected Gap / Frame Range"), fillGrp);
  fillTargetBtn->setStyleSheet("font-weight: bold; padding: 5px; background: #1e6bb8; color: white; border-radius: 3px;");
  fLay->addWidget(fillTargetBtn);

  QHBoxLayout* batchRow = new QHBoxLayout();
  this->mp_MaxLenSpin = new QSpinBox(fillGrp);
  this->mp_MaxLenSpin->setRange(1, 5000);
  this->mp_MaxLenSpin->setValue(30);
  this->mp_MaxLenSpin->setPrefix(tr("<= "));
  this->mp_MaxLenSpin->setSuffix(tr(" fr"));
  QPushButton* fillAllBtn = new QPushButton(tr("Batch Auto-Fill All..."), fillGrp);
  batchRow->addWidget(this->mp_MaxLenSpin);
  batchRow->addWidget(fillAllBtn, 1);
  fLay->addLayout(batchRow);

  QHBoxLayout* undoRow = new QHBoxLayout();
  this->mp_UndoBtn = new QPushButton(tr("Undo Last Edit"), fillGrp);
  this->mp_RedoBtn = new QPushButton(tr("Redo"), fillGrp);
  undoRow->addWidget(this->mp_UndoBtn);
  undoRow->addWidget(this->mp_RedoBtn);
  fLay->addLayout(undoRow);
  root->addWidget(fillGrp);

  scroll->setWidget(container);
  this->setWidget(scroll);

  connect(startNowBtn, SIGNAL(clicked()), this, SLOT(setRangeFromCurrentFrameStart()));
  connect(endNowBtn, SIGNAL(clicked()), this, SLOT(setRangeFromCurrentFrameEnd()));
  connect(fromRoiBtn, SIGNAL(clicked()), this, SLOT(syncRangeFromTimeBarRoi()));
  connect(toRoiBtn, SIGNAL(clicked()), this, SLOT(pushRangeToTimeBarRoi()));

  connect(cutBtn, SIGNAL(clicked()), this, SLOT(onCutSelectedRange()));
  connect(cutOutBtn, SIGNAL(clicked()), this, SLOT(onCutOutsideRange()));
  connect(despikeBtn, SIGNAL(clicked()), this, SLOT(onDespikeRange()));
  connect(smoothBtn, SIGNAL(clicked()), this, SLOT(onSmoothRange()));
  connect(unnamedBtn, SIGNAL(clicked()), this, SLOT(onMakeUnnamedRange()));
  connect(copyBtn, SIGNAL(clicked()), this, SLOT(onCopyRange()));
  connect(pasteBtn, SIGNAL(clicked()), this, SLOT(onPasteRange()));

  connect(this->mp_FilterByMarkerCheck, SIGNAL(toggled(bool)), this, SLOT(refreshAll()));
  connect(this->mp_ScopeCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(refreshAll()));
  connect(nextGapBtn, SIGNAL(clicked()), this, SLOT(seekNextGap()));
  connect(nextSpikeBtn, SIGNAL(clicked()), this, SLOT(seekNextSpike()));
  connect(this->mp_GapTable, SIGNAL(itemSelectionChanged()), this, SLOT(onGapRowActivated()));
  connect(this->mp_MethodCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(onMethodChanged(int)));
  connect(fillTargetBtn, SIGNAL(clicked()), this, SLOT(onFillSelectedGapOrRange()));
  connect(fillAllBtn, SIGNAL(clicked()), this, SLOT(onAutoFillAll()));
}

void GapRangeDockWidget::setAcquisition(Acquisition* acq)
{
  if (this->mp_Acquisition == acq) return;
  if (this->mp_Acquisition) disconnect(this->mp_Acquisition, 0, this, 0);
  this->mp_Acquisition = acq;
  if (acq)
  {
    connect(acq, SIGNAL(pointsValuesChanged(QVector<int>)), this, SLOT(refreshAll()));
    connect(acq, SIGNAL(pointsRemoved(QList<int>, QList<Point*>)), this, SLOT(refreshAll()));
    connect(acq, SIGNAL(pointsInserted(QList<int>, QList<Point*>)), this, SLOT(refreshAll()));
    connect(acq, SIGNAL(pointLabelChanged(int, QString)), this, SLOT(refreshAll()));
  }
}

void GapRangeDockWidget::setModel(Model* model)
{
  this->mp_Model = model;
}

void GapRangeDockWidget::setTimeEventControler(TimeEventControlerWidget* tec)
{
  this->mp_TimeControler = tec;
}

void GapRangeDockWidget::setUndoStack(QUndoStack* stack)
{
  this->mp_UndoStack = stack;
  if (stack)
  {
    connect(this->mp_UndoBtn, SIGNAL(clicked()), stack, SLOT(undo()));
    connect(this->mp_RedoBtn, SIGNAL(clicked()), stack, SLOT(redo()));
  }
}

void GapRangeDockWidget::refreshAll()
{
  bool ready = (this->mp_Acquisition && this->mp_Acquisition->hasPoints());
  this->setEnabled(ready);
  if (!ready)
  {
    this->mp_GapTable->setRowCount(0);
    this->mp_DonorList->clear();
    this->mp_GapSummaryLabel->setText(tr("No acquisition loaded."));
    return;
  }

  int ff = this->mp_Acquisition->firstFrame();
  int lf = this->mp_Acquisition->lastFrame();
  this->mp_StartSpin->setRange(ff, lf);
  this->mp_EndSpin->setRange(ff, lf);
  if (this->mp_EndSpin->value() < ff || this->mp_StartSpin->value() < ff)
  {
    this->mp_StartSpin->setValue(ff);
    this->mp_EndSpin->setValue(lf);
  }

  this->refreshMarkerComboAndTargetLabel();
  this->populateDonors();
  this->refreshGapTable();
}

void GapRangeDockWidget::setSelectedMarkers(const QList<int>& ids)
{
  this->m_SelectedMarkerIds = ids;
  this->refreshMarkerComboAndTargetLabel();
  if (this->mp_FilterByMarkerCheck->isChecked())
    this->refreshGapTable();
  if (ids.size() == 1)
    this->suggestDonorsForMarker(ids.first());
}

void GapRangeDockWidget::selectSingleMarker(int id)
{
  this->setSelectedMarkers(QList<int>() << id);
}

void GapRangeDockWidget::refreshMarkerComboAndTargetLabel()
{
  if (!this->mp_Acquisition) return;
  if (this->mp_ScopeCombo->currentIndex() == 1)
  {
    this->mp_TargetLabel->setText(tr("<b>Target:</b> All Markers in Acquisition"));
    return;
  }
  const auto& pts = this->mp_Acquisition->points();
  QStringList names;
  for (int id : this->m_SelectedMarkerIds)
  {
    if (pts.contains(id))
      names << pts[id]->label;
  }
  if (names.isEmpty())
    this->mp_TargetLabel->setText(tr("<i>No marker selected — click marker in 3D view or Explorer</i>"));
  else if (names.size() <= 4)
    this->mp_TargetLabel->setText(tr("<b>Target:</b> ") + names.join(", "));
  else
    this->mp_TargetLabel->setText(tr("<b>Target:</b> %1 markers selected").arg(names.size()));
}

QList<int> GapRangeDockWidget::targetMarkerIds() const
{
  QList<int> ids;
  if (!this->mp_Acquisition) return ids;
  const auto& pts = this->mp_Acquisition->points();
  if (this->mp_ScopeCombo->currentIndex() == 1)
  {
    for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
    {
      if (it.value()->type == Point::Marker)
        ids.append(it.key());
    }
    return ids;
  }
  for (int id : this->m_SelectedMarkerIds)
  {
    if (pts.contains(id) && pts[id]->type == Point::Marker)
      ids.append(id);
  }
  return ids;
}

void GapRangeDockWidget::rangeIndicesZeroBased(int& idx1, int& idx2) const
{
  int ff = this->mp_Acquisition->firstFrame();
  int n = this->mp_Acquisition->pointFrameNumber();
  int a = std::min(this->mp_StartSpin->value(), this->mp_EndSpin->value()) - ff;
  int b = std::max(this->mp_StartSpin->value(), this->mp_EndSpin->value()) - ff;
  idx1 = std::max(0, std::min(n - 1, a));
  idx2 = std::max(0, std::min(n - 1, b));
}

void GapRangeDockWidget::setRangeFromCurrentFrameStart()
{
  if (!this->mp_TimeControler) return;
  int cf = this->mp_TimeControler->currentFrame();
  this->mp_StartSpin->setValue(cf);
  if (this->mp_EndSpin->value() < cf)
    this->mp_EndSpin->setValue(cf);
}

void GapRangeDockWidget::setRangeFromCurrentFrameEnd()
{
  if (!this->mp_TimeControler) return;
  int cf = this->mp_TimeControler->currentFrame();
  this->mp_EndSpin->setValue(cf);
  if (this->mp_StartSpin->value() > cf)
    this->mp_StartSpin->setValue(cf);
}

void GapRangeDockWidget::syncRangeFromTimeBarRoi()
{
  if (!this->mp_Acquisition) return;
  int lb = 1, rb = 1;
  this->mp_Acquisition->regionOfInterest(lb, rb);
  this->mp_StartSpin->setValue(lb);
  this->mp_EndSpin->setValue(rb);
}

void GapRangeDockWidget::pushRangeToTimeBarRoi()
{
  if (!this->mp_TimeControler) return;
  int a = std::min(this->mp_StartSpin->value(), this->mp_EndSpin->value());
  int b = std::max(this->mp_StartSpin->value(), this->mp_EndSpin->value());
  this->mp_TimeControler->setRegionOfInterest(a, b);
}

void GapRangeDockWidget::populateDonors()
{
  QList<int> previouslyChecked;
  for (int i = 0; i < this->mp_DonorList->count(); ++i)
  {
    if (this->mp_DonorList->item(i)->checkState() == Qt::Checked)
      previouslyChecked.append(this->mp_DonorList->item(i)->data(Qt::UserRole).toInt());
  }
  this->mp_DonorList->clear();
  if (!this->mp_Acquisition) return;
  const auto& pts = this->mp_Acquisition->points();
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    if (it.value()->type != Point::Marker) continue;
    QListWidgetItem* item = new QListWidgetItem(it.value()->label, this->mp_DonorList);
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    item->setCheckState(previouslyChecked.contains(it.key()) ? Qt::Checked : Qt::Unchecked);
    item->setData(Qt::UserRole, it.key());
  }
}

void GapRangeDockWidget::suggestDonorsForMarker(int pointId)
{
  if (!this->mp_Model) return;
  QList<int> mates;
  const auto& segs = this->mp_Model->segments();
  for (auto it = segs.constBegin(); it != segs.constEnd(); ++it)
  {
    if (it.value()->markerIds.contains(pointId))
    {
      for (int mid : it.value()->markerIds)
        if (mid != pointId && !mates.contains(mid))
          mates.append(mid);
    }
  }
  if (!mates.isEmpty())
  {
    for (int i = 0; i < this->mp_DonorList->count(); ++i)
    {
      QListWidgetItem* item = this->mp_DonorList->item(i);
      int id = item->data(Qt::UserRole).toInt();
      item->setCheckState(mates.contains(id) ? Qt::Checked : Qt::Unchecked);
    }
  }
}

void GapRangeDockWidget::refreshGapTable()
{
  this->m_Gaps.clear();
  this->mp_GapTable->blockSignals(true);
  this->mp_GapTable->setRowCount(0);
  if (!this->mp_Acquisition)
  {
    this->mp_GapTable->blockSignals(false);
    return;
  }

  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  int ff = this->mp_Acquisition->firstFrame();
  bool filterSel = this->mp_FilterByMarkerCheck->isChecked() && !this->m_SelectedMarkerIds.isEmpty();

  int totalGaps = 0;
  int totalFrames = 0;
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    Point* p = it.value();
    if (p->type != Point::Marker) continue;
    if (filterSel && !this->m_SelectedMarkerIds.contains(it.key())) continue;

    auto bp = btkPts->GetItem(p->btkidx);
    const auto& pv = bp->GetValues();
    const auto& res = bp->GetResiduals();
    mokka::biomech::TrajectoryMatrix mat(pv.rows(), 3);
    mokka::biomech::ResidualVector rv(res.rows());
    for (int r = 0; r < pv.rows(); ++r)
    {
      mat(r, 0) = pv(r, 0); mat(r, 1) = pv(r, 1); mat(r, 2) = pv(r, 2);
      rv(r) = (r < res.rows()) ? res(r) : 0.0;
    }

    auto gaps = mokka::biomech::scanMarkerGaps(mat, rv);
    for (const auto& g : gaps)
    {
      ++totalGaps;
      totalFrames += g.length();
      GapRowInfo info;
      info.pointId = it.key();
      info.label = p->label;
      info.gap = g;
      this->m_Gaps.append(info);

      int row = this->mp_GapTable->rowCount();
      this->mp_GapTable->insertRow(row);
      this->mp_GapTable->setItem(row, 0, new QTableWidgetItem(p->label));
      this->mp_GapTable->setItem(row, 1, new QTableWidgetItem(QString::number(g.startIndex + ff)));
      this->mp_GapTable->setItem(row, 2, new QTableWidgetItem(QString::number(g.endIndex + ff)));
      this->mp_GapTable->setItem(row, 3, new QTableWidgetItem(QString::number(g.length())));
    }
  }
  this->mp_GapSummaryLabel->setText(tr("<b>%1 gap(s)</b> (%2 missing frames)").arg(totalGaps).arg(totalFrames));
  this->mp_GapTable->blockSignals(false);
}

void GapRangeDockWidget::onGapRowActivated()
{
  auto ranges = this->mp_GapTable->selectedRanges();
  if (ranges.isEmpty() || !this->mp_Acquisition) return;
  int row = ranges[0].topRow();
  if (row < 0 || row >= this->m_Gaps.size()) return;

  const GapRowInfo& info = this->m_Gaps[row];
  int ff = this->mp_Acquisition->firstFrame();
  int gStart = info.gap.startIndex + ff;
  int gEnd = info.gap.endIndex + ff;
  int gMid = (gStart + gEnd) / 2;

  this->mp_StartSpin->setValue(gStart);
  this->mp_EndSpin->setValue(gEnd);
  this->suggestDonorsForMarker(info.pointId);

  emit seekFrameRequested(gMid);
  emit focusMarkerRequested(QList<int>() << info.pointId);
}

void GapRangeDockWidget::seekNextGap()
{
  if (this->m_Gaps.isEmpty() || !this->mp_Acquisition) return;
  int cur = this->mp_TimeControler ? this->mp_TimeControler->currentFrame() : this->mp_Acquisition->firstFrame();
  int ff = this->mp_Acquisition->firstFrame();
  for (int i = 0; i < this->m_Gaps.size(); ++i)
  {
    int mid = (this->m_Gaps[i].gap.startIndex + this->m_Gaps[i].gap.endIndex) / 2 + ff;
    if (mid > cur + 1)
    {
      this->mp_GapTable->selectRow(i);
      return;
    }
  }
  this->mp_GapTable->selectRow(0);
}

void GapRangeDockWidget::seekNextSpike()
{
  if (!this->mp_Acquisition) return;
  QList<int> ids = this->targetMarkerIds();
  if (ids.isEmpty())
  {
    const auto& pts = this->mp_Acquisition->points();
    for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
      if (it.value()->type == Point::Marker) ids.append(it.key());
  }
  if (ids.isEmpty()) return;

  int ff = this->mp_Acquisition->firstFrame();
  int curIdx = (this->mp_TimeControler ? this->mp_TimeControler->currentFrame() : ff) - ff;
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  const auto& pts = this->mp_Acquisition->points();

  int bestIdx = -1;
  int bestMarker = -1;
  double maxJump = 0.0;

  for (int id : ids)
  {
    if (!pts.contains(id)) continue;
    auto bp = btkPts->GetItem(pts[id]->btkidx);
    const auto& pv = bp->GetValues();
    const auto& pr = bp->GetResiduals();
    std::vector<double> steps;
    steps.reserve(pv.rows());
    for (int r = 1; r < pv.rows(); ++r)
    {
      if (pr(r) >= 0.0 && pr(r - 1) >= 0.0)
      {
        double dx = pv(r, 0) - pv(r - 1, 0);
        double dy = pv(r, 1) - pv(r - 1, 1);
        double dz = pv(r, 2) - pv(r - 1, 2);
        steps.push_back(std::sqrt(dx * dx + dy * dy + dz * dz));
      }
    }
    if (steps.size() < 5) continue;
    std::sort(steps.begin(), steps.end());
    double med = steps[steps.size() / 2];
    double thresh = std::max(15.0, med * 5.0);

    for (int r = curIdx + 2; r < pv.rows(); ++r)
    {
      if (pr(r) >= 0.0 && pr(r - 1) >= 0.0)
      {
        double dx = pv(r, 0) - pv(r - 1, 0);
        double dy = pv(r, 1) - pv(r - 1, 1);
        double dz = pv(r, 2) - pv(r - 1, 2);
        double d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d > thresh)
        {
          bestIdx = r;
          bestMarker = id;
          maxJump = d;
          break;
        }
      }
    }
    if (bestIdx >= 0) break;
  }

  if (bestIdx >= 0)
  {
    int frame = bestIdx + ff;
    this->mp_StartSpin->setValue(std::max(ff, frame - 2));
    this->mp_EndSpin->setValue(std::min(this->mp_Acquisition->lastFrame(), frame + 2));
    emit seekFrameRequested(frame);
    emit focusMarkerRequested(QList<int>() << bestMarker);
    LOG_INFO(tr("Found trajectory spike (~%1 mm step) at frame %2.").arg(maxJump, 0, 'f', 1).arg(frame));
  }
  else
  {
    QMessageBox::information(this, tr("Search Spike"), tr("No large displacement spikes found after the current frame."));
  }
}

void GapRangeDockWidget::onMethodChanged(int)
{
  auto m = this->selectedMethod();
  bool usesDonors = (m == mokka::biomech::GapFillMethod::PatternDonor ||
                     m == mokka::biomech::GapFillMethod::RigidBodySVD ||
                     m == mokka::biomech::GapFillMethod::AutoSmart);
  this->mp_DonorList->setEnabled(usesDonors);
}

mokka::biomech::GapFillMethod GapRangeDockWidget::selectedMethod() const
{
  return static_cast<mokka::biomech::GapFillMethod>(this->mp_MethodCombo->currentData().toInt());
}

std::vector<GapRangeDockWidget::OwnedDonor> GapRangeDockWidget::gatherSelectedDonors(int excludePointId) const
{
  std::vector<OwnedDonor> donors;
  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  for (int i = 0; i < this->mp_DonorList->count(); ++i)
  {
    QListWidgetItem* item = this->mp_DonorList->item(i);
    if (item->checkState() != Qt::Checked) continue;
    int id = item->data(Qt::UserRole).toInt();
    if (id == excludePointId || !pts.contains(id)) continue;
    auto bp = btkPts->GetItem(pts[id]->btkidx);
    const auto& pv = bp->GetValues();
    const auto& pr = bp->GetResiduals();
    OwnedDonor od;
    od.coords.resize(pv.rows(), 3);
    od.res.resize(pr.rows());
    for (int r = 0; r < pv.rows(); ++r)
    {
      od.coords(r, 0) = pv(r, 0); od.coords(r, 1) = pv(r, 1); od.coords(r, 2) = pv(r, 2);
      od.res(r) = (r < pr.rows()) ? pr(r) : 0.0;
    }
    donors.push_back(std::move(od));
  }
  return donors;
}

void GapRangeDockWidget::onFillSelectedGapOrRange()
{
  if (!this->mp_Acquisition) return;
  auto method = this->selectedMethod();
  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();

  QMap<int, QList<mokka::biomech::MarkerGap>> todo;
  auto selRanges = this->mp_GapTable->selectedRanges();
  if (!selRanges.isEmpty())
  {
    for (const auto& r : selRanges)
    {
      for (int row = r.topRow(); row <= r.bottomRow(); ++row)
      {
        if (row >= 0 && row < this->m_Gaps.size())
          todo[this->m_Gaps[row].pointId].append(this->m_Gaps[row].gap);
      }
    }
  }
  else
  {
    // Fill ONLY manual [Start..End] range on target marker(s)
    QList<int> ids = this->targetMarkerIds();
    if (ids.isEmpty())
    {
      QMessageBox::information(this, tr("Gap Fill"),
                               tr("Click a gap row in the table, or select a marker and set [Start..End] frame range first."));
      return;
    }
    int idx1 = 0, idx2 = 0;
    this->rangeIndicesZeroBased(idx1, idx2);
    mokka::biomech::MarkerGap mg{idx1, idx2};
    for (int id : ids) todo[id].append(mg);
  }

  QList<int> modIds;
  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());
  int filledCount = 0;

  for (auto it = todo.constBegin(); it != todo.constEnd(); ++it)
  {
    int id = it.key();
    if (!pts.contains(id)) continue;
    auto bp = btkPts->GetItem(pts[id]->btkidx);
    const auto& pv = bp->GetValues();
    const auto& pr = bp->GetResiduals();

    mokka::biomech::TrajectoryMatrix mat(pv.rows(), 3);
    mokka::biomech::ResidualVector rv(pr.rows());
    for (int r = 0; r < pv.rows(); ++r)
    {
      mat(r, 0) = pv(r, 0); mat(r, 1) = pv(r, 1); mat(r, 2) = pv(r, 2);
      rv(r) = pr(r);
    }

    auto ownedDonors = this->gatherSelectedDonors(id);
    std::vector<mokka::biomech::DonorTrajectory> donorViews;
    for (const auto& od : ownedDonors)
      donorViews.push_back({&od.coords, &od.res});

    bool changed = false;
    for (const auto& gap : it.value())
    {
      // Ensure requested range behaves as a gap so interpolator writes across [startIndex..endIndex]
      for (int f = gap.startIndex; f <= gap.endIndex; ++f) rv(f) = -1.0;

      bool ok = false;
      if (method == mokka::biomech::GapFillMethod::Linear)
        ok = mokka::biomech::fillSingleGapLinear(mat, rv, gap);
      else if (method == mokka::biomech::GapFillMethod::CubicSpline)
        ok = mokka::biomech::fillSingleGapCubicSpline(mat, rv, gap);
      else if (method == mokka::biomech::GapFillMethod::PCHIP)
        ok = mokka::biomech::fillSingleGapPCHIP(mat, rv, gap);
      else if (method == mokka::biomech::GapFillMethod::PatternDonor)
      {
        if (!donorViews.empty()) ok = mokka::biomech::fillSingleGapPattern(mat, rv, gap, donorViews[0]);
      }
      else if (method == mokka::biomech::GapFillMethod::RigidBodySVD)
      {
        if (donorViews.size() >= 3) ok = mokka::biomech::fillSingleGapRigidBodySVD(mat, rv, gap, donorViews);
      }
      else
      {
        if (gap.length() <= 5) ok = mokka::biomech::fillSingleGapCubicSpline(mat, rv, gap);
        else if (donorViews.size() >= 3 && mokka::biomech::fillSingleGapRigidBodySVD(mat, rv, gap, donorViews)) ok = true;
        else if (!donorViews.empty() && mokka::biomech::fillSingleGapPattern(mat, rv, gap, donorViews[0])) ok = true;
        else ok = mokka::biomech::fillSingleGapPCHIP(mat, rv, gap);
      }
      if (ok) { changed = true; ++filledCount; }
    }

    if (changed)
    {
      btk::Point::Values nv(pv.rows(), 3);
      btk::Point::Residuals nr(pr.rows());
      for (int r = 0; r < pv.rows(); ++r)
      {
        nv(r, 0) = mat(r, 0); nv(r, 1) = mat(r, 1); nv(r, 2) = mat(r, 2);
        nr(r) = rv(r);
      }
      modIds.append(id);
      modVals->append(nv);
      modRess->append(nr);
    }
  }

  if (!modIds.isEmpty())
  {
    emit pushAcquisitionUndoCommand(new SetPointsValues(this->mp_Acquisition, modIds, modVals, modRess));
    LOG_INFO(tr("Filled %1 gap/range segment(s) visually.").arg(filledCount));
  }
}

void GapRangeDockWidget::onAutoFillAll()
{
  if (!this->mp_Acquisition || this->m_Gaps.isEmpty()) return;
  int maxLen = this->mp_MaxLenSpin->value();
  if (QMessageBox::question(this, tr("Confirm Batch Auto-Fill"),
                            tr("Fill all marker gaps with length <= %1 frames? (Undoable with Ctrl+Z)")
                            .arg(maxLen)) != QMessageBox::Yes)
    return;

  auto method = this->selectedMethod();
  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  QList<int> modIds;
  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());
  int totalFrames = 0;

  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    Point* p = it.value();
    if (p->type != Point::Marker) continue;
    auto bp = btkPts->GetItem(p->btkidx);
    const auto& pv = bp->GetValues();
    const auto& pr = bp->GetResiduals();
    mokka::biomech::TrajectoryMatrix mat(pv.rows(), 3);
    mokka::biomech::ResidualVector rv(pr.rows());
    for (int r = 0; r < pv.rows(); ++r)
    {
      mat(r, 0) = pv(r, 0); mat(r, 1) = pv(r, 1); mat(r, 2) = pv(r, 2);
      rv(r) = pr(r);
    }
    auto ownedDonors = this->gatherSelectedDonors(it.key());
    std::vector<mokka::biomech::DonorTrajectory> donorViews;
    for (const auto& od : ownedDonors)
      donorViews.push_back({&od.coords, &od.res});

    int filled = mokka::biomech::fillAllMarkerGaps(mat, rv, method, donorViews, maxLen);
    if (filled > 0)
    {
      totalFrames += filled;
      btk::Point::Values nv(pv.rows(), 3);
      btk::Point::Residuals nr(pr.rows());
      for (int r = 0; r < pv.rows(); ++r)
      {
        nv(r, 0) = mat(r, 0); nv(r, 1) = mat(r, 1); nv(r, 2) = mat(r, 2);
        nr(r) = rv(r);
      }
      modIds.append(it.key());
      modVals->append(nv);
      modRess->append(nr);
    }
  }
  if (!modIds.isEmpty())
  {
    emit pushAcquisitionUndoCommand(new SetPointsValues(this->mp_Acquisition, modIds, modVals, modRess));
    LOG_INFO(tr("Batch auto-filled %1 frame(s) across %2 marker(s).").arg(totalFrames).arg(modIds.size()));
  }
}

void GapRangeDockWidget::onCutSelectedRange()
{
  QList<int> ids = this->targetMarkerIds();
  if (ids.isEmpty())
  {
    QMessageBox::information(this, tr("Cut Frame Range"), tr("Select target marker(s) first."));
    return;
  }
  int idx1 = 0, idx2 = 0;
  this->rangeIndicesZeroBased(idx1, idx2);

  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  QList<int> modIds;
  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());

  for (int id : ids)
  {
    if (!pts.contains(id)) continue;
    auto bp = btkPts->GetItem(pts[id]->btkidx);
    btk::Point::Values nv = bp->GetValues();
    btk::Point::Residuals nr = bp->GetResiduals();
    for (int f = idx1; f <= idx2; ++f)
    {
      nv(f, 0) = nv(f, 1) = nv(f, 2) = 0.0;
      nr(f) = -1.0;
    }
    modIds.append(id);
    modVals->append(nv);
    modRess->append(nr);
  }
  emit pushAcquisitionUndoCommand(new SetPointsValues(this->mp_Acquisition, modIds, modVals, modRess));
  LOG_INFO(tr("Cut frames %1..%2 on %3 marker(s).").arg(this->mp_StartSpin->value()).arg(this->mp_EndSpin->value()).arg(modIds.size()));
}

void GapRangeDockWidget::onCutOutsideRange()
{
  QList<int> ids = this->targetMarkerIds();
  if (ids.isEmpty()) return;
  int idx1 = 0, idx2 = 0;
  this->rangeIndicesZeroBased(idx1, idx2);

  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  QList<int> modIds;
  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());

  for (int id : ids)
  {
    if (!pts.contains(id)) continue;
    auto bp = btkPts->GetItem(pts[id]->btkidx);
    btk::Point::Values nv = bp->GetValues();
    btk::Point::Residuals nr = bp->GetResiduals();
    for (int f = 0; f < nv.rows(); ++f)
    {
      if (f < idx1 || f > idx2)
      {
        nv(f, 0) = nv(f, 1) = nv(f, 2) = 0.0;
        nr(f) = -1.0;
      }
    }
    modIds.append(id);
    modVals->append(nv);
    modRess->append(nr);
  }
  emit pushAcquisitionUndoCommand(new SetPointsValues(this->mp_Acquisition, modIds, modVals, modRess));
}

void GapRangeDockWidget::onMakeUnnamedRange()
{
  QList<int> ids = this->targetMarkerIds();
  if (ids.size() != 1)
  {
    QMessageBox::information(this, tr("Make Unnamed"), tr("Select exactly ONE marker to split its [Start..End] range into an unnamed trajectory."));
    return;
  }
  int id = ids.first();
  int idx1 = 0, idx2 = 0;
  this->rangeIndicesZeroBased(idx1, idx2);
  int nFrames = this->mp_Acquisition->pointFrameNumber();
  const auto& pts = this->mp_Acquisition->points();
  auto bp = this->mp_Acquisition->btkAcquisition()->GetPoints()->GetItem(pts[id]->btkidx);

  btk::Point::Values srcV = bp->GetValues();
  btk::Point::Residuals srcR = bp->GetResiduals();

  btk::Point::Pointer unnamed = btk::Point::New("*Unlabeled_" + std::to_string(this->mp_Acquisition->pointCount() + 1), nFrames, btk::Point::Marker);
  for (int f = 0; f < nFrames; ++f)
  {
    if (f >= idx1 && f <= idx2 && srcR(f) >= 0.0)
    {
      unnamed->SetDataSlice(f, srcV(f, 0), srcV(f, 1), srcV(f, 2), srcR(f));
      srcV(f, 0) = srcV(f, 1) = srcV(f, 2) = 0.0;
      srcR(f) = -1.0;
    }
    else
    {
      unnamed->SetDataSlice(f, 0.0, 0.0, 0.0, -1.0);
    }
  }

  btk::PointCollection::Pointer newCol = btk::PointCollection::New();
  newCol->InsertItem(unnamed);
  int newId = this->mp_Acquisition->generateNewPointId();

  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());
  modVals->append(srcV);
  modRess->append(srcR);

  QUndoCommand* parentCmd = new QUndoCommand(tr("Make Unnamed"));
  new SetPointsValues(this->mp_Acquisition, QList<int>() << id, modVals, modRess, parentCmd);
  new CreatePoints(this->mp_Acquisition, QList<int>() << newId, newCol, parentCmd);
  emit pushAcquisitionUndoCommand(parentCmd);
}

void GapRangeDockWidget::onDespikeRange()
{
  QList<int> ids = this->targetMarkerIds();
  if (ids.isEmpty()) return;
  int idx1 = 0, idx2 = 0;
  this->rangeIndicesZeroBased(idx1, idx2);
  int len = idx2 - idx1 + 1;
  if (len < 4) return;

  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  QList<int> modIds;
  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());

  for (int id : ids)
  {
    if (!pts.contains(id)) continue;
    auto bp = btkPts->GetItem(pts[id]->btkidx);
    btk::Point::Values nv = bp->GetValues();
    btk::Point::Residuals nr = bp->GetResiduals();

    mokka::biomech::TrajectoryMatrix subC(len, 3);
    mokka::biomech::ResidualVector subR(len);
    for (int i = 0; i < len; ++i)
    {
      subC(i, 0) = nv(idx1 + i, 0); subC(i, 1) = nv(idx1 + i, 1); subC(i, 2) = nv(idx1 + i, 2);
      subR(i) = nr(idx1 + i);
    }
    int spikes = mokka::biomech::despikeTrajectory(subC, subR, 5.0, 3);
    if (spikes > 0)
    {
      for (int i = 0; i < len; ++i)
      {
        nv(idx1 + i, 0) = subC(i, 0); nv(idx1 + i, 1) = subC(i, 1); nv(idx1 + i, 2) = subC(i, 2);
        nr(idx1 + i) = subR(i);
      }
      modIds.append(id);
      modVals->append(nv);
      modRess->append(nr);
    }
  }
  if (!modIds.isEmpty())
    emit pushAcquisitionUndoCommand(new SetPointsValues(this->mp_Acquisition, modIds, modVals, modRess));
}

void GapRangeDockWidget::onSmoothRange()
{
  QList<int> ids = this->targetMarkerIds();
  if (ids.isEmpty()) return;
  int idx1 = 0, idx2 = 0;
  this->rangeIndicesZeroBased(idx1, idx2);
  int len = idx2 - idx1 + 1;
  if (len < 12)
  {
    QMessageBox::information(this, tr("Smooth Range"), tr("Select a range of at least 12 frames for zero-lag Butterworth smoothing."));
    return;
  }

  double fs = this->mp_Acquisition->pointFrequency() > 0 ? this->mp_Acquisition->pointFrequency() : 100.0;
  double cutoff = this->mp_SmoothCutoffSpin->value();
  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  QList<int> modIds;
  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());

  for (int id : ids)
  {
    if (!pts.contains(id)) continue;
    auto bp = btkPts->GetItem(pts[id]->btkidx);
    btk::Point::Values nv = bp->GetValues();
    btk::Point::Residuals nr = bp->GetResiduals();

    mokka::biomech::TrajectoryMatrix subC(len, 3);
    mokka::biomech::ResidualVector subR(len);
    for (int i = 0; i < len; ++i)
    {
      subC(i, 0) = nv(idx1 + i, 0); subC(i, 1) = nv(idx1 + i, 1); subC(i, 2) = nv(idx1 + i, 2);
      subR(i) = nr(idx1 + i);
    }
    subC = mokka::biomech::butterworthTrajectory(subC, subR, fs, cutoff, 2, true);
    for (int i = 0; i < len; ++i)
    {
      nv(idx1 + i, 0) = subC(i, 0); nv(idx1 + i, 1) = subC(i, 1); nv(idx1 + i, 2) = subC(i, 2);
    }
    modIds.append(id);
    modVals->append(nv);
    modRess->append(nr);
  }
  if (!modIds.isEmpty())
    emit pushAcquisitionUndoCommand(new SetPointsValues(this->mp_Acquisition, modIds, modVals, modRess));
}

void GapRangeDockWidget::onCopyRange()
{
  QList<int> ids = this->targetMarkerIds();
  if (ids.size() != 1)
  {
    QMessageBox::information(this, tr("Copy Range"), tr("Select exactly ONE marker to copy its [Start..End] trajectory snippet."));
    return;
  }
  int idx1 = 0, idx2 = 0;
  this->rangeIndicesZeroBased(idx1, idx2);
  int len = idx2 - idx1 + 1;
  const auto& pts = this->mp_Acquisition->points();
  auto bp = this->mp_Acquisition->btkAcquisition()->GetPoints()->GetItem(pts[ids.first()]->btkidx);
  this->m_ClipboardValues = bp->GetValues().block(idx1, 0, len, 3);
  this->m_ClipboardResiduals = bp->GetResiduals().block(idx1, 0, len, 1);
  this->m_HasClipboard = true;
  LOG_INFO(tr("Copied %1 frame(s) from %2.").arg(len).arg(pts[ids.first()]->label));
}

void GapRangeDockWidget::onPasteRange()
{
  if (!this->m_HasClipboard) return;
  QList<int> ids = this->targetMarkerIds();
  if (ids.size() != 1)
  {
    QMessageBox::information(this, tr("Paste Range"), tr("Select exactly ONE target marker to paste into starting at current frame."));
    return;
  }
  int ff = this->mp_Acquisition->firstFrame();
  int startIdx = std::max(0, (this->mp_TimeControler ? this->mp_TimeControler->currentFrame() : ff) - ff);
  const auto& pts = this->mp_Acquisition->points();
  auto bp = this->mp_Acquisition->btkAcquisition()->GetPoints()->GetItem(pts[ids.first()]->btkidx);
  btk::Point::Values nv = bp->GetValues();
  btk::Point::Residuals nr = bp->GetResiduals();
  int nCopy = std::min<int>(this->m_ClipboardValues.rows(), nv.rows() - startIdx);
  for (int i = 0; i < nCopy; ++i)
  {
    nv(startIdx + i, 0) = this->m_ClipboardValues(i, 0);
    nv(startIdx + i, 1) = this->m_ClipboardValues(i, 1);
    nv(startIdx + i, 2) = this->m_ClipboardValues(i, 2);
    nr(startIdx + i) = this->m_ClipboardResiduals(i);
  }
  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());
  modVals->append(nv);
  modRess->append(nr);
  emit pushAcquisitionUndoCommand(new SetPointsValues(this->mp_Acquisition, ids, modVals, modRess));
}
