#ifndef BiomechBridge_h
#define BiomechBridge_h

#include "../Acquisition.h"
#include "Biomech/GaitAnalysis.h"

#include <QString>
#include <QStringList>
#include <algorithm>
#include <vector>

namespace mokka {
namespace bridge {

inline std::vector<biomech::ForcePlateInput> extractForcePlates(Acquisition* acq)
{
  std::vector<biomech::ForcePlateInput> plates;
  if (!acq) return plates;
  auto wrenches = acq->btkGroundReactionWrenches();
  if (!wrenches) return plates;

  for (int i = 0; i < wrenches->GetItemNumber(); ++i)
  {
    auto w = wrenches->GetItem(i);
    if (!w || !w->GetForce() || !w->GetPosition()) continue;
    const auto& fVal = w->GetForce()->GetValues();
    const auto& pVal = w->GetPosition()->GetValues();
    int n = static_cast<int>(fVal.rows());
    if (n <= 0) continue;

    biomech::ForcePlateInput fp;
    fp.plateIndex = i;
    fp.samplePerPointFrame = std::max(1, acq->analogSamplePerPointFrame());
    fp.manualContext = "Auto";
    fp.force = biomech::TrajectoryMatrix::Zero(n, 3);
    fp.position = biomech::TrajectoryMatrix::Zero(n, 3);
    for (int r = 0; r < n; ++r)
    {
      fp.force(r, 0) = fVal(r, 0);
      fp.force(r, 1) = fVal(r, 1);
      fp.force(r, 2) = fVal(r, 2);
      if (r < pVal.rows())
      {
        fp.position(r, 0) = pVal(r, 0);
        fp.position(r, 1) = pVal(r, 1);
        fp.position(r, 2) = pVal(r, 2);
      }
    }
    plates.push_back(std::move(fp));
  }
  return plates;
}

inline int findMarkerByCandidates(Acquisition* acq, const QStringList& candidates)
{
  if (!acq) return -1;
  const auto& pts = acq->points();
  for (const QString& c : candidates)
  {
    for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
    {
      Point* p = it.value();
      if (p->type != Point::Marker && p->type != Point::VirtualMarker && p->type != Point::VirtualMarkerForFrame)
        continue;
      if (p->label.compare(c, Qt::CaseInsensitive) == 0)
        return it.key();
    }
  }
  for (const QString& c : candidates)
  {
    for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
    {
      Point* p = it.value();
      if (p->type != Point::Marker && p->type != Point::VirtualMarker && p->type != Point::VirtualMarkerForFrame)
        continue;
      if (p->label.endsWith(":" + c, Qt::CaseInsensitive) || p->label.endsWith("_" + c, Qt::CaseInsensitive))
        return it.key();
    }
  }
  return -1;
}

inline bool extractMarkerTrajectory(Acquisition* acq, int pointId,
                                    biomech::TrajectoryMatrix& coords,
                                    biomech::ResidualVector& residuals)
{
  if (!acq || pointId < 0) return false;
  const auto& pts = acq->points();
  if (!pts.contains(pointId)) return false;
  auto bp = acq->btkAcquisition()->GetPoints()->GetItem(pts[pointId]->btkidx);
  const auto& pv = bp->GetValues();
  const auto& pr = bp->GetResiduals();
  int n = static_cast<int>(pv.rows());
  coords.resize(n, 3);
  residuals.resize(n);
  for (int r = 0; r < n; ++r)
  {
    coords(r, 0) = pv(r, 0);
    coords(r, 1) = pv(r, 1);
    coords(r, 2) = pv(r, 2);
    residuals(r) = (r < pr.rows()) ? pr(r) : 0.0;
  }
  return true;
}

struct OwnedFootMarkerData
{
  biomech::TrajectoryMatrix leftHeel, leftToe, rightHeel, rightToe, pelvisCenter;
  biomech::ResidualVector leftHeelRes, leftToeRes, rightHeelRes, rightToeRes, pelvisRes;
  bool hasLH = false, hasLT = false, hasRH = false, hasRT = false, hasPelvis = false;

  biomech::FootMarkerSetInput asInput() const
  {
    biomech::FootMarkerSetInput in;
    in.leftHeel = hasLH ? &leftHeel : nullptr;
    in.leftToe = hasLT ? &leftToe : nullptr;
    in.rightHeel = hasRH ? &rightHeel : nullptr;
    in.rightToe = hasRT ? &rightToe : nullptr;
    in.pelvisCenter = hasPelvis ? &pelvisCenter : nullptr;
    return in;
  }
};

inline OwnedFootMarkerData extractDefaultFootMarkers(Acquisition* acq)
{
  OwnedFootMarkerData data;
  int idLHeel = findMarkerByCandidates(acq, {"LHEE", "L_HEEL", "LHEEL", "L_FCC", "LFCC", "L.Heel", "LCalc"});
  int idLToe  = findMarkerByCandidates(acq, {"LTOE", "L_TOE", "LFM2", "L_FM2", "LTOE2", "LMT2", "L.Toe"});
  int idRHeel = findMarkerByCandidates(acq, {"RHEE", "R_HEEL", "RHEEL", "R_FCC", "RFCC", "R.Heel", "RCalc"});
  int idRToe  = findMarkerByCandidates(acq, {"RTOE", "R_TOE", "RFM2", "R_FM2", "RTOE2", "RMT2", "R.Toe"});
  int idPelvis = findMarkerByCandidates(acq, {"SACR", "LPSIS", "LPSI", "RPSI", "LASI", "RASI", "PELV", "PELVIS"});

  if (idLHeel >= 0) data.hasLH = extractMarkerTrajectory(acq, idLHeel, data.leftHeel, data.leftHeelRes);
  if (idLToe >= 0)  data.hasLT = extractMarkerTrajectory(acq, idLToe, data.leftToe, data.leftToeRes);
  if (idRHeel >= 0) data.hasRH = extractMarkerTrajectory(acq, idRHeel, data.rightHeel, data.rightHeelRes);
  if (idRToe >= 0)  data.hasRT = extractMarkerTrajectory(acq, idRToe, data.rightToe, data.rightToeRes);

  int idLAsi = findMarkerByCandidates(acq, {"LASI", "LASIS", "L_ASIS"});
  int idRAsi = findMarkerByCandidates(acq, {"RASI", "RASIS", "R_ASIS"});
  if (idLAsi >= 0 && idRAsi >= 0)
  {
    biomech::TrajectoryMatrix la, ra;
    biomech::ResidualVector lr, rr;
    if (extractMarkerTrajectory(acq, idLAsi, la, lr) &&
        extractMarkerTrajectory(acq, idRAsi, ra, rr) &&
        la.rows() == ra.rows() && la.rows() > 0)
    {
      data.pelvisCenter = 0.5 * (la + ra);
      data.pelvisRes = lr.cwise().min(rr);
      data.hasPelvis = true;
    }
  }
  else if (idPelvis >= 0)
  {
    data.hasPelvis = extractMarkerTrajectory(acq, idPelvis, data.pelvisCenter, data.pelvisRes);
  }
  return data;
}

inline QList<Event*> toMokkaEvents(const std::vector<biomech::DetectedGaitEvent>& detected,
                                   Acquisition* acq,
                                   QList<int>& outIds)
{
  QList<Event*> events;
  outIds.clear();
  for (const auto& d : detected)
  {
    Event* e = new Event();
    e->label = QString::fromStdString(d.label);
    e->context = QString::fromStdString(d.context);
    e->description = QString::fromStdString(d.description);
    e->subject = QString();
    e->frame = d.frame;
    e->time = d.timeSec;
    e->iconId = d.iconId;
    events.append(e);
    outIds.append(acq->generateNewEventId());
  }
  return events;
}

inline std::vector<biomech::DetectedGaitEvent> fromMokkaEvents(Acquisition* acq)
{
  std::vector<biomech::DetectedGaitEvent> out;
  if (!acq) return out;
  const auto& evs = acq->events();
  for (auto it = evs.constBegin(); it != evs.constEnd(); ++it)
  {
    Event* e = it.value();
    biomech::DetectedGaitEvent d;
    d.label = e->label.toStdString();
    d.context = e->context.toStdString();
    d.description = e->description.toStdString();
    d.frame = e->frame;
    d.timeSec = e->time;
    d.iconId = e->iconId;
    out.push_back(d);
  }
  std::sort(out.begin(), out.end(), [](const biomech::DetectedGaitEvent& a, const biomech::DetectedGaitEvent& b) {
    return a.frame < b.frame;
  });
  return out;
}

} // namespace bridge
} // namespace mokka

#endif // BiomechBridge_h
