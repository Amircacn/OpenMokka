#include "GapFillTool.h"
#include "../Acquisition.h"
#include "../Model.h"
#include "../UndoCommands.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

void GapFillTool::RegisterTool(ToolsManager* manager)
{
  manager->addMarkerTool(tr("Gap Inspector && Fill..."), ToolFactory<GapFillTool>);
}

GapFillTool::GapFillTool(QWidget* parent)
: AbstractTool("GapFill", parent)
{}

AbstractTool::RunState GapFillTool::run(ToolCommands* cmds, ToolsData* const data)
{
  Acquisition* acq = data->acquisition();
  if (!acq || !acq->hasPoints())
  {
    QMessageBox::information(this->parentWidget(), tr("Gap Inspector & Fill"),
                             tr("Load an acquisition with 3D markers first."));
    return Cancel;
  }
  GapFillDialog dlg(acq, data->model(), cmds, this->parentWidget());
  dlg.exec();
  if (dlg.hasAppliedChanges())
  {
    TOOL_LOG_INFO("Marker gap filling applied.");
    return Success;
  }
  return Cancel;
}

// ---------------------------------------------------------------------------

GapFillDialog::GapFillDialog(Acquisition* acq, Model* model, ToolCommands* cmds, QWidget* parent)
: QDialog(parent), mp_Acquisition(acq), mp_Model(model), mp_Cmds(cmds), m_Changed(false)
{
  this->setWindowTitle(tr("Gap Inspector & Multi-Algorithm Gap Filler"));
  this->resize(920, 560);

  QVBoxLayout* root = new QVBoxLayout(this);

  QHBoxLayout* topBar = new QHBoxLayout();
  this->mp_StatsLabel = new QLabel(this);
  QPushButton* rescanBtn = new QPushButton(tr("Rescan Gaps"), this);
  topBar->addWidget(this->mp_StatsLabel, 1);
  topBar->addWidget(rescanBtn);
  root->addLayout(topBar);

  QSplitter* splitter = new QSplitter(Qt::Horizontal, this);

  this->mp_GapTable = new QTableWidget(0, 5, splitter);
  this->mp_GapTable->setHorizontalHeaderLabels(
      QStringList() << tr("Marker") << tr("Start Frame") << tr("End Frame") << tr("Length") << tr("Suggested Method"));
  this->mp_GapTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  this->mp_GapTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
  this->mp_GapTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  this->mp_GapTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
  this->mp_GapTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  splitter->addWidget(this->mp_GapTable);

  QWidget* rightPane = new QWidget(splitter);
  QVBoxLayout* rightLay = new QVBoxLayout(rightPane);
  QGroupBox* optGroup = new QGroupBox(tr("Gap-Filling Algorithm"), rightPane);
  QVBoxLayout* optLay = new QVBoxLayout(optGroup);

  optLay->addWidget(new QLabel(tr("Algorithm:"), optGroup));
  this->mp_MethodCombo = new QComboBox(optGroup);
  this->mp_MethodCombo->addItem(tr("Auto Smart (Spline / PCHIP / Pattern / Rigid-Body)"),
                                static_cast<int>(mokka::biomech::GapFillMethod::AutoSmart));
  this->mp_MethodCombo->addItem(tr("Rigid-Body Kabsch SVD (3+ donors)"),
                                static_cast<int>(mokka::biomech::GapFillMethod::RigidBodySVD));
  this->mp_MethodCombo->addItem(tr("Pattern Fill (1 donor marker)"),
                                static_cast<int>(mokka::biomech::GapFillMethod::PatternDonor));
  this->mp_MethodCombo->addItem(tr("PCHIP (Shape-Preserving Hermite)"),
                                static_cast<int>(mokka::biomech::GapFillMethod::PCHIP));
  this->mp_MethodCombo->addItem(tr("Cubic Spline (C2 Smooth)"),
                                static_cast<int>(mokka::biomech::GapFillMethod::CubicSpline));
  this->mp_MethodCombo->addItem(tr("Linear Interpolation"),
                                static_cast<int>(mokka::biomech::GapFillMethod::Linear));
  optLay->addWidget(this->mp_MethodCombo);

  QHBoxLayout* lenRow = new QHBoxLayout();
  lenRow->addWidget(new QLabel(tr("Auto-Fill Max Length (frames):"), optGroup));
  this->mp_MaxLenSpin = new QSpinBox(optGroup);
  this->mp_MaxLenSpin->setRange(1, 5000);
  this->mp_MaxLenSpin->setValue(50);
  lenRow->addWidget(this->mp_MaxLenSpin);
  optLay->addLayout(lenRow);
  rightLay->addWidget(optGroup);

  QGroupBox* donorGroup = new QGroupBox(tr("Donor Markers (for Pattern / Rigid-Body / Auto)"), rightPane);
  QVBoxLayout* donorLay = new QVBoxLayout(donorGroup);
  this->mp_DonorHintLabel = new QLabel(tr("Check 1 donor for Pattern, or >=3 same-segment donors for Rigid-Body SVD."), donorGroup);
  this->mp_DonorHintLabel->setWordWrap(true);
  donorLay->addWidget(this->mp_DonorHintLabel);
  this->mp_DonorList = new QListWidget(donorGroup);
  donorLay->addWidget(this->mp_DonorList, 1);
  rightLay->addWidget(donorGroup, 1);

  QHBoxLayout* btnRow = new QHBoxLayout();
  QPushButton* fillSelBtn = new QPushButton(tr("Fill Selected Gap(s)"), rightPane);
  QPushButton* fillAllBtn = new QPushButton(tr("Auto-Fill All <= Max Len"), rightPane);
  btnRow->addWidget(fillSelBtn);
  btnRow->addWidget(fillAllBtn);
  rightLay->addLayout(btnRow);

  splitter->setStretchFactor(0, 3);
  splitter->setStretchFactor(1, 2);
  root->addWidget(splitter, 1);

  QDialogButtonBox* bbox = new QDialogButtonBox(QDialogButtonBox::Close, this);
  root->addWidget(bbox);

  connect(rescanBtn, SIGNAL(clicked()), this, SLOT(refreshGaps()));
  connect(this->mp_MethodCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(onMethodChanged(int)));
  connect(this->mp_GapTable, SIGNAL(itemSelectionChanged()), this, SLOT(onGapSelectionChanged()));
  connect(fillSelBtn, SIGNAL(clicked()), this, SLOT(onFillSelected()));
  connect(fillAllBtn, SIGNAL(clicked()), this, SLOT(onAutoFillAll()));
  connect(bbox, SIGNAL(rejected()), this, SLOT(reject()));

  this->refreshGaps();
}

mokka::biomech::GapFillMethod GapFillDialog::selectedMethod() const
{
  return static_cast<mokka::biomech::GapFillMethod>(this->mp_MethodCombo->currentData().toInt());
}

void GapFillDialog::refreshGaps()
{
  this->m_Gaps.clear();
  this->mp_GapTable->setRowCount(0);
  this->mp_DonorList->clear();

  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  int ff = this->mp_Acquisition->firstFrame();

  int totalMarkers = 0;
  int totalGapFrames = 0;
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    Point* p = it.value();
    if (p->type != Point::Marker) continue;
    ++totalMarkers;

    QListWidgetItem* dItem = new QListWidgetItem(p->label, this->mp_DonorList);
    dItem->setFlags(dItem->flags() | Qt::ItemIsUserCheckable);
    dItem->setCheckState(Qt::Unchecked);
    dItem->setData(Qt::UserRole, it.key());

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

    auto markerGaps = mokka::biomech::scanMarkerGaps(mat, rv);
    for (const auto& g : markerGaps)
    {
      totalGapFrames += g.length();
      GapRowInfo info;
      info.pointId = it.key();
      info.label = p->label;
      info.gap = g;
      this->m_Gaps.append(info);

      int row = this->mp_GapTable->rowCount();
      this->mp_GapTable->insertRow(row);
      QTableWidgetItem* c0 = new QTableWidgetItem(p->label);
      c0->setData(Qt::UserRole, row);
      this->mp_GapTable->setItem(row, 0, c0);
      this->mp_GapTable->setItem(row, 1, new QTableWidgetItem(QString::number(g.startIndex + ff)));
      this->mp_GapTable->setItem(row, 2, new QTableWidgetItem(QString::number(g.endIndex + ff)));
      this->mp_GapTable->setItem(row, 3, new QTableWidgetItem(QString::number(g.length())));
      QString sug = (g.length() <= 5) ? tr("Cubic Spline") : (g.length() <= 20 ? tr("PCHIP / Pattern") : tr("Rigid-Body / Pattern"));
      this->mp_GapTable->setItem(row, 4, new QTableWidgetItem(sug));
    }
  }

  this->mp_StatsLabel->setText(tr("<b>%1 markers scanned</b> — %2 gap(s) found (%3 occluded frames total)")
                               .arg(totalMarkers).arg(this->m_Gaps.size()).arg(totalGapFrames));
}

void GapFillDialog::onMethodChanged(int)
{
  auto m = this->selectedMethod();
  bool usesDonors = (m == mokka::biomech::GapFillMethod::PatternDonor ||
                     m == mokka::biomech::GapFillMethod::RigidBodySVD ||
                     m == mokka::biomech::GapFillMethod::AutoSmart);
  this->mp_DonorList->setEnabled(usesDonors);
}

void GapFillDialog::suggestDonorsForMarker(int pointId)
{
  QList<int> segmentMates;
  if (this->mp_Model)
  {
    const auto& segs = this->mp_Model->segments();
    for (auto it = segs.constBegin(); it != segs.constEnd(); ++it)
    {
      if (it.value()->markerIds.contains(pointId))
      {
        for (int mid : it.value()->markerIds)
        {
          if (mid != pointId && !segmentMates.contains(mid))
            segmentMates.append(mid);
        }
      }
    }
  }
  if (!segmentMates.isEmpty())
  {
    for (int i = 0; i < this->mp_DonorList->count(); ++i)
    {
      QListWidgetItem* item = this->mp_DonorList->item(i);
      int id = item->data(Qt::UserRole).toInt();
      item->setCheckState(segmentMates.contains(id) ? Qt::Checked : Qt::Unchecked);
    }
  }
}

void GapFillDialog::onGapSelectionChanged()
{
  auto ranges = this->mp_GapTable->selectedRanges();
  if (ranges.size() == 1 && ranges[0].rowCount() == 1)
  {
    int idx = ranges[0].topRow();
    if (idx >= 0 && idx < this->m_Gaps.size())
      this->suggestDonorsForMarker(this->m_Gaps[idx].pointId);
  }
}

std::vector<GapFillDialog::OwnedDonor> GapFillDialog::gatherSelectedDonors(int excludePointId) const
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
      od.coords(r, 0) = pv(r, 0);
      od.coords(r, 1) = pv(r, 1);
      od.coords(r, 2) = pv(r, 2);
      od.res(r) = pr(r);
    }
    donors.push_back(std::move(od));
  }
  return donors;
}

void GapFillDialog::onFillSelected()
{
  auto ranges = this->mp_GapTable->selectedRanges();
  if (ranges.isEmpty())
  {
    QMessageBox::information(this, tr("Fill Selected"), tr("Select one or more gap rows first."));
    return;
  }

  auto method = this->selectedMethod();
  QMap<int, QList<mokka::biomech::MarkerGap>> byMarker;
  for (const auto& r : ranges)
  {
    for (int row = r.topRow(); row <= r.bottomRow(); ++row)
    {
      if (row >= 0 && row < this->m_Gaps.size())
        byMarker[this->m_Gaps[row].pointId].append(this->m_Gaps[row].gap);
    }
  }

  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  QList<int> modIds;
  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());
  int filledGaps = 0;

  for (auto it = byMarker.constBegin(); it != byMarker.constEnd(); ++it)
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

    bool anyChanged = false;
    for (const auto& gap : it.value())
    {
      bool ok = false;
      if (method == mokka::biomech::GapFillMethod::Linear)
        ok = mokka::biomech::fillSingleGapLinear(mat, rv, gap);
      else if (method == mokka::biomech::GapFillMethod::CubicSpline)
        ok = mokka::biomech::fillSingleGapCubicSpline(mat, rv, gap);
      else if (method == mokka::biomech::GapFillMethod::PCHIP)
        ok = mokka::biomech::fillSingleGapPCHIP(mat, rv, gap);
      else if (method == mokka::biomech::GapFillMethod::PatternDonor)
      {
        if (!donorViews.empty())
          ok = mokka::biomech::fillSingleGapPattern(mat, rv, gap, donorViews[0]);
      }
      else if (method == mokka::biomech::GapFillMethod::RigidBodySVD)
      {
        if (donorViews.size() >= 3)
          ok = mokka::biomech::fillSingleGapRigidBodySVD(mat, rv, gap, donorViews);
      }
      else
      {
        if (gap.length() <= 5) ok = mokka::biomech::fillSingleGapCubicSpline(mat, rv, gap);
        else if (donorViews.size() >= 3 && mokka::biomech::fillSingleGapRigidBodySVD(mat, rv, gap, donorViews)) ok = true;
        else if (!donorViews.empty() && mokka::biomech::fillSingleGapPattern(mat, rv, gap, donorViews[0])) ok = true;
        else ok = mokka::biomech::fillSingleGapPCHIP(mat, rv, gap);
      }
      if (ok) { anyChanged = true; ++filledGaps; }
    }

    if (anyChanged)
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
    new SetPointsValues(this->mp_Acquisition, modIds, modVals, modRess, this->mp_Cmds->acquisitionCommand());
    this->mp_Cmds->push();
    this->m_Changed = true;
    this->refreshGaps();
  }
  QMessageBox::information(this, tr("Gap Fill"), tr("Filled %1 gap(s).").arg(filledGaps));
}

void GapFillDialog::onAutoFillAll()
{
  auto method = this->selectedMethod();
  int maxLen = this->mp_MaxLenSpin->value();
  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();

  QList<int> modIds;
  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());
  int totalFramesFilled = 0;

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
    if (ownedDonors.empty() && this->mp_Model)
    {
      const auto& segs = this->mp_Model->segments();
      QList<int> segDonors;
      for (auto sit = segs.constBegin(); sit != segs.constEnd(); ++sit)
      {
        if (sit.value()->markerIds.contains(it.key()))
        {
          for (int mid : sit.value()->markerIds)
            if (mid != it.key() && pts.contains(mid) && !segDonors.contains(mid))
              segDonors.append(mid);
        }
      }
      for (int mid : segDonors)
      {
        auto dbp = btkPts->GetItem(pts[mid]->btkidx);
        const auto& dpv = dbp->GetValues();
        const auto& dpr = dbp->GetResiduals();
        OwnedDonor od;
        od.coords.resize(dpv.rows(), 3);
        od.res.resize(dpr.rows());
        for (int r = 0; r < dpv.rows(); ++r)
        {
          od.coords(r, 0) = dpv(r, 0); od.coords(r, 1) = dpv(r, 1); od.coords(r, 2) = dpv(r, 2);
          od.res(r) = dpr(r);
        }
        ownedDonors.push_back(std::move(od));
      }
    }

    std::vector<mokka::biomech::DonorTrajectory> donorViews;
    for (const auto& od : ownedDonors)
      donorViews.push_back({&od.coords, &od.res});

    int filled = mokka::biomech::fillAllMarkerGaps(mat, rv, method, donorViews, maxLen);
    if (filled > 0)
    {
      totalFramesFilled += filled;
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
    new SetPointsValues(this->mp_Acquisition, modIds, modVals, modRess, this->mp_Cmds->acquisitionCommand());
    this->mp_Cmds->push();
    this->m_Changed = true;
    this->refreshGaps();
  }
  QMessageBox::information(this, tr("Auto-Fill Complete"),
                           tr("Filled %1 occluded frame(s) across %2 marker(s).")
                           .arg(totalFramesFilled).arg(modIds.size()));
}
