#include "MarkerSetLabelingTool.h"
#include "../Acquisition.h"
#include "../Model.h"
#include "../UndoCommands.h"
#include "../MainWindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

void MarkerSetLabelingTool::RegisterTool(ToolsManager* manager)
{
  manager->addMarkerTool(tr("Marker Set && Raw C3D Labeling..."), ToolFactory<MarkerSetLabelingTool>);
}

MarkerSetLabelingTool::MarkerSetLabelingTool(QWidget* parent)
: AbstractTool("MarkerSet & Labeling", parent)
{}

AbstractTool::RunState MarkerSetLabelingTool::run(ToolCommands* cmds, ToolsData* const data)
{
  Acquisition* acq = data->acquisition();
  if (!acq || !acq->hasPoints())
  {
    QMessageBox::information(this->parentWidget(), tr("Marker Set & Labeling"),
                             tr("Load an acquisition with 3D points first."));
    return Cancel;
  }

  MarkerSetLabelingDialog dlg(acq, data->model(), cmds, this->parentWidget());
  dlg.exec();
  if (dlg.hasAppliedChanges())
  {
    TOOL_LOG_INFO("MarkerSet / labeling changes applied.");
    return Success;
  }
  return Cancel;
}

// ---------------------------------------------------------------------------

MarkerSetLabelingDialog::MarkerSetLabelingDialog(Acquisition* acq, Model* model, ToolCommands* cmds, QWidget* parent)
: QDialog(parent), mp_Acquisition(acq), mp_Model(model), mp_Cmds(cmds), m_Changed(false)
{
  this->setWindowTitle(tr("Marker Set Manager & Raw C3D Labeling"));
  this->resize(980, 620);

  QVBoxLayout* root = new QVBoxLayout(this);

  QGroupBox* setGroup = new QGroupBox(tr("Marker Set Definition (.mset / .vsk / .vst / .mvc)"), this);
  QVBoxLayout* setLayout = new QVBoxLayout(setGroup);
  QHBoxLayout* setRow1 = new QHBoxLayout();
  setRow1->addWidget(new QLabel(tr("Preset:"), this));
  this->mp_PresetCombo = new QComboBox(this);
  const auto presets = mokka::biomech::MarkerSetDefinition::builtinPresets();
  for (const auto& p : presets)
    this->mp_PresetCombo->addItem(p.name);
  setRow1->addWidget(this->mp_PresetCombo, 1);

  QPushButton* loadBtn = new QPushButton(tr("Load File..."), this);
  QPushButton* saveBtn = new QPushButton(tr("Save .mset..."), this);
  QPushButton* captureBtn = new QPushButton(tr("Create from Current C3D"), this);
  setRow1->addWidget(loadBtn);
  setRow1->addWidget(saveBtn);
  setRow1->addWidget(captureBtn);
  setLayout->addLayout(setRow1);

  QHBoxLayout* setRow2 = new QHBoxLayout();
  this->mp_ApplyColorsCheck = new QCheckBox(tr("Apply marker colors"), this);
  this->mp_ApplyColorsCheck->setChecked(true);
  this->mp_ApplyVirtualCheck = new QCheckBox(tr("Set VirtualMarker flags"), this);
  this->mp_ApplyVirtualCheck->setChecked(true);
  this->mp_CreateSegmentsCheck = new QCheckBox(tr("Build missing 3D stick segments"), this);
  this->mp_CreateSegmentsCheck->setChecked(true);
  QPushButton* applySetBtn = new QPushButton(tr("Apply MarkerSet to C3D"), this);
  this->mp_SetInfoLabel = new QLabel(this);
  setRow2->addWidget(this->mp_ApplyColorsCheck);
  setRow2->addWidget(this->mp_ApplyVirtualCheck);
  setRow2->addWidget(this->mp_CreateSegmentsCheck);
  setRow2->addStretch(1);
  setRow2->addWidget(this->mp_SetInfoLabel);
  setRow2->addWidget(applySetBtn);
  setLayout->addLayout(setRow2);
  root->addWidget(setGroup);

  QSplitter* splitter = new QSplitter(Qt::Horizontal, this);

  QWidget* leftPane = new QWidget(splitter);
  QVBoxLayout* leftLay = new QVBoxLayout(leftPane);
  leftLay->setContentsMargins(0, 0, 0, 0);
  leftLay->addWidget(new QLabel(tr("<b>Expected MarkerSet Labels</b> (double-click to assign to selected marker):"), leftPane));
  this->mp_ExpectedTable = new QTableWidget(0, 4, leftPane);
  this->mp_ExpectedTable->setHorizontalHeaderLabels(QStringList() << tr("Label") << tr("Segment") << tr("Type") << tr("Matched?"));
  this->mp_ExpectedTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  this->mp_ExpectedTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  this->mp_ExpectedTable->setSelectionMode(QAbstractItemView::SingleSelection);
  this->mp_ExpectedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  leftLay->addWidget(this->mp_ExpectedTable);

  QWidget* rightPane = new QWidget(splitter);
  QVBoxLayout* rightLay = new QVBoxLayout(rightPane);
  rightLay->setContentsMargins(0, 0, 0, 0);
  rightLay->addWidget(new QLabel(tr("<b>C3D Trajectories / Markers</b> (select 1 to rename/toggle virtual, or 2 to swap/stitch):"), rightPane));
  this->mp_MarkerTable = new QTableWidget(0, 6, rightPane);
  this->mp_MarkerTable->setHorizontalHeaderLabels(
      QStringList() << tr("ID") << tr("Label") << tr("Type") << tr("Valid %") << tr("Gaps") << tr("Frames"));
  this->mp_MarkerTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  this->mp_MarkerTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
  this->mp_MarkerTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  this->mp_MarkerTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
  this->mp_MarkerTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  rightLay->addWidget(this->mp_MarkerTable);

  splitter->setStretchFactor(0, 2);
  splitter->setStretchFactor(1, 3);
  root->addWidget(splitter, 1);

  QGroupBox* actionGroup = new QGroupBox(tr("Raw Trajectory Labeling & Repair Operations (All Undoable)"), this);
  QVBoxLayout* actLay = new QVBoxLayout(actionGroup);
  QHBoxLayout* actRow1 = new QHBoxLayout();
  actRow1->addWidget(new QLabel(tr("Assign Label:"), this));
  this->mp_AssignLabelCombo = new QComboBox(this);
  this->mp_AssignLabelCombo->setEditable(true);
  actRow1->addWidget(this->mp_AssignLabelCombo, 1);
  QPushButton* assignBtn = new QPushButton(tr("Assign to Selected"), this);
  QPushButton* toggleVirtualBtn = new QPushButton(tr("Toggle Virtual/Real"), this);
  QPushButton* autoUnlabeledBtn = new QPushButton(tr("Auto-Assign Missing Unlabeled"), this);
  actRow1->addWidget(assignBtn);
  actRow1->addWidget(toggleVirtualBtn);
  actRow1->addWidget(autoUnlabeledBtn);
  actLay->addLayout(actRow1);

  QHBoxLayout* actRow2 = new QHBoxLayout();
  int ff = acq->firstFrame();
  int lf = acq->lastFrame();
  actRow2->addWidget(new QLabel(tr("Swap Frame Range:"), this));
  this->mp_SwapStartSpin = new QSpinBox(this);
  this->mp_SwapStartSpin->setRange(ff, lf);
  this->mp_SwapStartSpin->setValue(ff);
  this->mp_SwapEndSpin = new QSpinBox(this);
  this->mp_SwapEndSpin->setRange(ff, lf);
  this->mp_SwapEndSpin->setValue(lf);
  QPushButton* swapBtn = new QPushButton(tr("Swap 2 Selected Markers in Range"), this);
  QPushButton* stitchBtn = new QPushButton(tr("Stitch/Merge 2 Selected Trajectories"), this);
  actRow2->addWidget(this->mp_SwapStartSpin);
  actRow2->addWidget(new QLabel(tr("to"), this));
  actRow2->addWidget(this->mp_SwapEndSpin);
  actRow2->addWidget(swapBtn);
  actRow2->addWidget(stitchBtn);
  actLay->addLayout(actRow2);
  root->addWidget(actionGroup);

  QDialogButtonBox* bbox = new QDialogButtonBox(QDialogButtonBox::Close, this);
  QPushButton* saveC3dBtn = bbox->addButton(tr("Save Clean C3D..."), QDialogButtonBox::ActionRole);
  root->addWidget(bbox);

  connect(this->mp_PresetCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(onPresetChanged(int)));
  connect(loadBtn, SIGNAL(clicked()), this, SLOT(onLoadMarkerSetFile()));
  connect(saveBtn, SIGNAL(clicked()), this, SLOT(onSaveMarkerSetFile()));
  connect(captureBtn, SIGNAL(clicked()), this, SLOT(onCreateFromAcquisition()));
  connect(applySetBtn, SIGNAL(clicked()), this, SLOT(onApplyMarkerSetColorsAndSegments()));
  connect(assignBtn, SIGNAL(clicked()), this, SLOT(onAssignSelectedLabel()));
  connect(swapBtn, SIGNAL(clicked()), this, SLOT(onSwapTwoMarkers()));
  connect(stitchBtn, SIGNAL(clicked()), this, SLOT(onStitchTwoMarkers()));
  connect(toggleVirtualBtn, SIGNAL(clicked()), this, SLOT(onToggleVirtualMarker()));
  connect(autoUnlabeledBtn, SIGNAL(clicked()), this, SLOT(onAutoMatchUnlabeled()));
  connect(this->mp_ExpectedTable, SIGNAL(cellDoubleClicked(int, int)), this, SLOT(onAssignSelectedLabel()));
  connect(bbox, SIGNAL(rejected()), this, SLOT(reject()));
  connect(saveC3dBtn, &QPushButton::clicked, this, [this]() {
    MainWindow* mw = qobject_cast<MainWindow*>(this->parentWidget());
    if (!mw && this->mp_Acquisition)
      mw = qobject_cast<MainWindow*>(this->mp_Acquisition->parent());
    if (mw) mw->saveAsFile();
  });

  if (!presets.isEmpty())
    this->m_MarkerSet = presets[0];
  this->refreshExpectedList();
  this->refreshMarkerTable();
}

int MarkerSetLabelingDialog::findMarkerIdByName(Acquisition* acq, const QString& name)
{
  const auto& pts = acq->points();
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    if (it.value()->label.compare(name, Qt::CaseInsensitive) == 0)
      return it.key();
  }
  return -1;
}

QList<int> MarkerSetLabelingDialog::selectedAcquisitionMarkerIds() const
{
  QList<int> ids;
  const auto ranges = this->mp_MarkerTable->selectedRanges();
  for (const auto& r : ranges)
  {
    for (int row = r.topRow(); row <= r.bottomRow(); ++row)
    {
      QTableWidgetItem* item = this->mp_MarkerTable->item(row, 0);
      if (item)
      {
        int id = item->data(Qt::UserRole).toInt();
        if (!ids.contains(id)) ids.append(id);
      }
    }
  }
  return ids;
}

void MarkerSetLabelingDialog::onPresetChanged(int index)
{
  const auto presets = mokka::biomech::MarkerSetDefinition::builtinPresets();
  if (index >= 0 && index < presets.size())
  {
    this->m_MarkerSet = presets[index];
    this->refreshExpectedList();
  }
}

void MarkerSetLabelingDialog::onLoadMarkerSetFile()
{
  QString path = QFileDialog::getOpenFileName(
      this, tr("Open Marker Set Definition"), QString(),
      tr("Marker Sets (*.mset *.vsk *.vst *.mvc);;All Files (*.*)"));
  if (path.isEmpty()) return;

  mokka::biomech::MarkerSetDefinition loaded;
  QString err;
  if (!mokka::biomech::MarkerSetDefinition::loadFromFile(path, loaded, &err))
  {
    QMessageBox::warning(this, tr("Load MarkerSet Failed"), err);
    return;
  }
  this->m_MarkerSet = loaded;
  this->refreshExpectedList();
}

void MarkerSetLabelingDialog::onSaveMarkerSetFile()
{
  QString path = QFileDialog::getSaveFileName(
      this, tr("Save Marker Set Definition"), this->m_MarkerSet.name + ".mset",
      tr("Mokka MarkerSet (*.mset)"));
  if (path.isEmpty()) return;

  QString err;
  if (!this->m_MarkerSet.saveToJsonFile(path, &err))
  {
    QMessageBox::warning(this, tr("Save MarkerSet Failed"), err);
    return;
  }
  QMessageBox::information(this, tr("MarkerSet Saved"), tr("Saved MarkerSet to:\n%1").arg(path));
}

void MarkerSetLabelingDialog::onCreateFromAcquisition()
{
  bool ok = false;
  QString name = QInputDialog::getText(this, tr("Create MarkerSet from C3D"),
                                       tr("Marker Set Name:"), QLineEdit::Normal,
                                       tr("CustomMarkerSet"), &ok);
  if (!ok || name.trimmed().isEmpty()) return;

  mokka::biomech::MarkerSetDefinition def;
  def.name = name.trimmed();
  def.description = "Captured from current acquisition";
  const auto& pts = this->mp_Acquisition->points();
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    Point* p = it.value();
    if (p->type != Point::Marker && p->type != Point::VirtualMarker && p->type != Point::VirtualMarkerForFrame)
      continue;
    mokka::biomech::MarkerSpec m;
    m.label = p->label;
    m.description = p->description;
    m.isVirtual = (p->type != Point::Marker);
    m.color = p->color;
    m.radius = p->radius;
    def.markers.append(m);
  }
  if (this->mp_Model)
  {
    const auto& segs = this->mp_Model->segments();
    for (auto it = segs.constBegin(); it != segs.constEnd(); ++it)
    {
      Segment* s = it.value();
      mokka::biomech::SegmentSpec sd;
      sd.label = s->label;
      sd.description = s->description;
      sd.color = s->color;
      for (const Pair& lk : s->links)
      {
        int id0 = lk.GetIds()[0];
        int id1 = lk.GetIds()[1];
        if (pts.contains(id0) && pts.contains(id1))
        {
          QString la = pts[id0]->label;
          QString lb = pts[id1]->label;
          sd.links.append(qMakePair(la, lb));
          if (!sd.markerLabels.contains(la)) sd.markerLabels.append(la);
          if (!sd.markerLabels.contains(lb)) sd.markerLabels.append(lb);
        }
      }
      def.segments.append(sd);
    }
  }
  this->m_MarkerSet = def;
  this->refreshExpectedList();
}

void MarkerSetLabelingDialog::onApplyMarkerSetColorsAndSegments()
{
  const auto& pts = this->mp_Acquisition->points();
  int colored = 0, virtualized = 0, segCreated = 0;

  for (const auto& mdef : this->m_MarkerSet.markers)
  {
    int id = findMarkerIdByName(this->mp_Acquisition, mdef.label);
    if (id < 0) continue;
    if (this->mp_ApplyColorsCheck->isChecked() && mdef.color.isValid())
    {
      new EditMarkersColor(this->mp_Acquisition, QVector<int>() << id, mdef.color, this->mp_Cmds->acquisitionCommand());
      ++colored;
    }
    if (this->mp_ApplyVirtualCheck->isChecked())
    {
      Point::Type targetType = mdef.isVirtual ? Point::VirtualMarker : Point::Marker;
      if (pts[id]->type != targetType)
      {
        new EditPointType(this->mp_Acquisition, id, targetType, this->mp_Cmds->acquisitionCommand());
        ++virtualized;
      }
    }
  }

  if (this->mp_CreateSegmentsCheck->isChecked() && this->mp_Model)
  {
    for (const auto& sdef : this->m_MarkerSet.segments)
    {
      QString sname = sdef.label;
      bool exists = false;
      for (auto it = this->mp_Model->segments().constBegin(); it != this->mp_Model->segments().constEnd(); ++it)
      {
        if (it.value()->label.compare(sname, Qt::CaseInsensitive) == 0)
        {
          exists = true;
          break;
        }
      }
      if (exists) continue;

      QVector<int> mIds;
      QVector<Pair> links;
      for (const auto& lk : sdef.links)
      {
        int idA = findMarkerIdByName(this->mp_Acquisition, lk.first);
        int idB = findMarkerIdByName(this->mp_Acquisition, lk.second);
        if (idA >= 0 && idB >= 0 && idA != idB)
        {
          if (!mIds.contains(idA)) mIds.push_back(idA);
          if (!mIds.contains(idB)) mIds.push_back(idB);
          links.push_back(Pair(idA, idB));
        }
      }
      if (!links.isEmpty())
      {
        QColor scol = sdef.color.isValid() ? sdef.color : QColor("#2ecc71");
        Segment* seg = new Segment(sname, this->m_MarkerSet.name, scol, mIds, links, QVector<Triad>());
        new InsertSegment(this->mp_Model, seg, this->mp_Cmds->visualConfigurationCommand());
        ++segCreated;
      }
    }
  }

  this->mp_Cmds->push();
  this->m_Changed = true;
  this->refreshMarkerTable();
  this->refreshExpectedList();
  QMessageBox::information(this, tr("MarkerSet Applied"),
                           tr("Updated %1 marker colors, %2 virtual flags, and created %3 3D stick segments.")
                           .arg(colored).arg(virtualized).arg(segCreated));
}

void MarkerSetLabelingDialog::onAssignSelectedLabel()
{
  QList<int> selIds = this->selectedAcquisitionMarkerIds();
  if (selIds.size() != 1)
  {
    QMessageBox::information(this, tr("Assign Label"), tr("Please select exactly ONE C3D marker row on the right."));
    return;
  }

  QString targetLabel = this->mp_AssignLabelCombo->currentText().trimmed();
  if (QObject::sender() == this->mp_ExpectedTable)
  {
    int row = this->mp_ExpectedTable->currentRow();
    if (row >= 0 && this->mp_ExpectedTable->item(row, 0))
      targetLabel = this->mp_ExpectedTable->item(row, 0)->text().trimmed();
  }
  if (targetLabel.isEmpty()) return;

  new EditPointLabel(this->mp_Acquisition, selIds.first(), targetLabel, this->mp_Cmds->acquisitionCommand());
  this->mp_Cmds->push();
  this->m_Changed = true;
  this->refreshMarkerTable();
  this->refreshExpectedList();
}

void MarkerSetLabelingDialog::onToggleVirtualMarker()
{
  QList<int> selIds = this->selectedAcquisitionMarkerIds();
  if (selIds.isEmpty())
  {
    QMessageBox::information(this, tr("Toggle Virtual Marker"), tr("Select one or more C3D markers first."));
    return;
  }
  for (int id : selIds)
  {
    Point::Type cur = this->mp_Acquisition->pointType(id);
    Point::Type next = (cur == Point::Marker) ? Point::VirtualMarker : Point::Marker;
    new EditPointType(this->mp_Acquisition, id, next, this->mp_Cmds->acquisitionCommand());
  }
  this->mp_Cmds->push();
  this->m_Changed = true;
  this->refreshMarkerTable();
}

void MarkerSetLabelingDialog::onAutoMatchUnlabeled()
{
  QStringList missingLabels;
  for (const auto& m : this->m_MarkerSet.markers)
  {
    if (findMarkerIdByName(this->mp_Acquisition, m.label) < 0)
      missingLabels << m.label;
  }
  if (missingLabels.isEmpty())
  {
    QMessageBox::information(this, tr("Auto-Assign"), tr("All expected MarkerSet labels are already present!"));
    return;
  }

  int assigned = 0;
  const auto& pts = this->mp_Acquisition->points();
  for (auto it = pts.constBegin(); it != pts.constEnd() && assigned < missingLabels.size(); ++it)
  {
    Point* p = it.value();
    if (p->type != Point::Marker) continue;
    if (p->label.startsWith("*") || p->label.startsWith("C_") || p->label.startsWith("Uname*", Qt::CaseInsensitive))
    {
      new EditPointLabel(this->mp_Acquisition, it.key(), missingLabels[assigned], this->mp_Cmds->acquisitionCommand());
      ++assigned;
    }
  }
  this->mp_Cmds->push();
  this->m_Changed = this->m_Changed || (assigned > 0);
  this->refreshMarkerTable();
  this->refreshExpectedList();
  QMessageBox::information(this, tr("Auto-Assign"),
                           tr("Assigned %1 unlabeled trajectories (* / Uname*) to missing MarkerSet labels.")
                           .arg(assigned));
}

void MarkerSetLabelingDialog::onSwapTwoMarkers()
{
  QList<int> selIds = this->selectedAcquisitionMarkerIds();
  if (selIds.size() != 2)
  {
    QMessageBox::warning(this, tr("Swap Markers"), tr("Select exactly TWO C3D markers in the right table."));
    return;
  }
  int ff = this->mp_Acquisition->firstFrame();
  int f1 = std::min(this->mp_SwapStartSpin->value(), this->mp_SwapEndSpin->value()) - ff;
  int f2 = std::max(this->mp_SwapStartSpin->value(), this->mp_SwapEndSpin->value()) - ff;
  int nFrames = this->mp_Acquisition->pointFrameNumber();
  f1 = std::max(0, std::min(nFrames - 1, f1));
  f2 = std::max(0, std::min(nFrames - 1, f2));

  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  auto pA = btkPts->GetItem(pts[selIds[0]]->btkidx);
  auto pB = btkPts->GetItem(pts[selIds[1]]->btkidx);

  QSharedPointer<QList<btk::Point::Values>> vals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> ress(new QList<btk::Point::Residuals>());
  btk::Point::Values vA = pA->GetValues();
  btk::Point::Values vB = pB->GetValues();
  btk::Point::Residuals rA = pA->GetResiduals();
  btk::Point::Residuals rB = pB->GetResiduals();

  for (int i = f1; i <= f2; ++i)
  {
    for (int c = 0; c < 3; ++c)
      std::swap(vA(i, c), vB(i, c));
    std::swap(rA(i), rB(i));
  }
  vals->append(vA);
  vals->append(vB);
  ress->append(rA);
  ress->append(rB);

  new SetPointsValues(this->mp_Acquisition, selIds, vals, ress, this->mp_Cmds->acquisitionCommand());
  this->mp_Cmds->push();
  this->m_Changed = true;
  this->refreshMarkerTable();
  QMessageBox::information(this, tr("Markers Swapped"),
                           tr("Swapped %1 and %2 for frames %3..%4.")
                           .arg(pts[selIds[0]]->label, pts[selIds[1]]->label)
                           .arg(f1 + ff).arg(f2 + ff));
}

void MarkerSetLabelingDialog::onStitchTwoMarkers()
{
  QList<int> selIds = this->selectedAcquisitionMarkerIds();
  if (selIds.size() != 2)
  {
    QMessageBox::warning(this, tr("Stitch Trajectories"),
                         tr("Select TWO markers (first/primary selected row receives missing frames from second)."));
    return;
  }
  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  auto pA = btkPts->GetItem(pts[selIds[0]]->btkidx);
  auto pB = btkPts->GetItem(pts[selIds[1]]->btkidx);

  btk::Point::Values vA = pA->GetValues();
  btk::Point::Values vB = pB->GetValues();
  btk::Point::Residuals rA = pA->GetResiduals();
  btk::Point::Residuals rB = pB->GetResiduals();

  int copied = 0;
  for (int i = 0; i < vA.rows(); ++i)
  {
    if (rA(i) < 0.0 && rB(i) >= 0.0)
    {
      vA(i, 0) = vB(i, 0);
      vA(i, 1) = vB(i, 1);
      vA(i, 2) = vB(i, 2);
      rA(i) = rB(i);
      rB(i) = -1.0;
      vB(i, 0) = vB(i, 1) = vB(i, 2) = 0.0;
      ++copied;
    }
  }
  QSharedPointer<QList<btk::Point::Values>> vals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> ress(new QList<btk::Point::Residuals>());
  vals->append(vA);
  vals->append(vB);
  ress->append(rA);
  ress->append(rB);

  new SetPointsValues(this->mp_Acquisition, selIds, vals, ress, this->mp_Cmds->acquisitionCommand());
  this->mp_Cmds->push();
  this->m_Changed = true;
  this->refreshMarkerTable();
  QMessageBox::information(this, tr("Trajectories Stitched"),
                           tr("Merged %1 valid frames from %2 into %3.")
                           .arg(copied).arg(pts[selIds[1]]->label, pts[selIds[0]]->label));
}

void MarkerSetLabelingDialog::refreshExpectedList()
{
  this->mp_ExpectedTable->setRowCount(this->m_MarkerSet.markers.size());
  this->mp_AssignLabelCombo->clear();

  int matched = 0;
  for (int i = 0; i < this->m_MarkerSet.markers.size(); ++i)
  {
    const auto& m = this->m_MarkerSet.markers[i];
    this->mp_AssignLabelCombo->addItem(m.label);
    bool found = (findMarkerIdByName(this->mp_Acquisition, m.label) >= 0);
    if (found) ++matched;

    QTableWidgetItem* c0 = new QTableWidgetItem(m.label);
    if (m.color.isValid()) c0->setForeground(m.color);
    this->mp_ExpectedTable->setItem(i, 0, c0);
    this->mp_ExpectedTable->setItem(i, 1, new QTableWidgetItem(m.segment));
    this->mp_ExpectedTable->setItem(i, 2, new QTableWidgetItem(m.isVirtual ? tr("Virtual") : tr("Marker")));
    QTableWidgetItem* c3 = new QTableWidgetItem(found ? tr("OK") : tr("Missing"));
    c3->setForeground(found ? QColor("#1b8a3a") : QColor("#b83227"));
    this->mp_ExpectedTable->setItem(i, 3, c3);
  }
  this->mp_SetInfoLabel->setText(tr("Matched %1 / %2 (%3 segs)")
                                 .arg(matched)
                                 .arg(this->m_MarkerSet.markers.size())
                                 .arg(this->m_MarkerSet.segments.size()));
}

void MarkerSetLabelingDialog::refreshMarkerTable()
{
  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  int nFrames = this->mp_Acquisition->pointFrameNumber();

  this->mp_MarkerTable->setRowCount(0);
  int row = 0;
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    Point* p = it.value();
    if (p->type != Point::Marker && p->type != Point::VirtualMarker && p->type != Point::VirtualMarkerForFrame)
      continue;

    auto bp = btkPts->GetItem(p->btkidx);
    const auto& res = bp->GetResiduals();
    int validCount = 0;
    int gapCount = 0;
    bool inGap = false;
    for (int f = 0; f < res.rows(); ++f)
    {
      if (res(f) >= 0.0)
      {
        ++validCount;
        inGap = false;
      }
      else if (!inGap)
      {
        inGap = true;
        ++gapCount;
      }
    }
    double pct = (nFrames > 0) ? (100.0 * validCount / nFrames) : 0.0;

    this->mp_MarkerTable->insertRow(row);
    QTableWidgetItem* idItem = new QTableWidgetItem(QString::number(it.key()));
    idItem->setData(Qt::UserRole, it.key());
    this->mp_MarkerTable->setItem(row, 0, idItem);
    this->mp_MarkerTable->setItem(row, 1, new QTableWidgetItem(p->label));
    this->mp_MarkerTable->setItem(row, 2, new QTableWidgetItem(p->type == Point::Marker ? tr("Marker") : tr("Virtual")));
    this->mp_MarkerTable->setItem(row, 3, new QTableWidgetItem(QString::number(pct, 'f', 1) + "%"));
    this->mp_MarkerTable->setItem(row, 4, new QTableWidgetItem(QString::number(gapCount)));
    this->mp_MarkerTable->setItem(row, 5, new QTableWidgetItem(QString("%1 / %2").arg(validCount).arg(nFrames)));
    ++row;
  }
}
