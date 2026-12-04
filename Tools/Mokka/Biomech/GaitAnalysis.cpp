#include "GaitAnalysis.h"

#include <algorithm>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace mokka::biomech
{

namespace
{

int detectVerticalAxisForce(const std::vector<ForcePlateInput>& plates)
{
  double axisScore[3] = {0.0, 0.0, 0.0};
  for (const auto& p : plates)
  {
    for (int i = 0; i < p.force.rows(); ++i)
    {
      for (int c = 0; c < 3; ++c)
      {
        double v = std::abs(p.force(i, c));
        if (v > axisScore[c])
          axisScore[c] = v;
      }
    }
  }
  int best = 2;
  if (axisScore[1] > axisScore[best]) best = 1;
  if (axisScore[0] > axisScore[best]) best = 0;
  return best;
}

int detectVerticalAxisMarkers(const FootMarkerSetInput& fm)
{
  // Heuristic: among X, Y, Z, the axis with smallest overall travel range and non-zero elevation above 0,
  // or standard Z/Y check: compare variance along Y vs Z across foot markers
  const TrajectoryMatrix* refs[4] = {fm.leftHeel, fm.leftToe, fm.rightHeel, fm.rightToe};
  double minV[3] = {1e12, 1e12, 1e12};
  double maxV[3] = {-1e12, -1e12, -1e12};
  for (auto* m : refs)
  {
    if (!m || m->rows() == 0) continue;
    for (int i = 0; i < m->rows(); ++i)
    {
      if (!std::isfinite((*m)(i, 0))) continue;
      for (int c = 0; c < 3; ++c)
      {
        minV[c] = std::min(minV[c], (*m)(i, c));
        maxV[c] = std::max(maxV[c], (*m)(i, c));
      }
    }
  }
  // Typically progression axis has much larger range than vertical (unless treadmill).
  // Between Y (1) and Z (2), check which has smaller positive minimum near floor (0) or smaller range vs progression
  double rY = maxV[1] - minV[1];
  double rZ = maxV[2] - minV[2];
  // If Y stays near floor (< 500 mm) and Z has large range (walking along Z? rare), or vice versa:
  // In standard biomechanics: Vicon/Qualisys = Z up (2), MotionAnalysis/OptiTrack/TDF = Y up (1).
  // Compare min values near 0 and mean height of pelvis if available:
  if (fm.pelvisCenter && fm.pelvisCenter->rows() > 0)
  {
    double meanY = fm.pelvisCenter->col(1).sum() / fm.pelvisCenter->rows();
    double meanZ = fm.pelvisCenter->col(2).sum() / fm.pelvisCenter->rows();
    if (std::abs(meanY) > std::abs(meanZ) * 1.5)
      return 1;
    return 2;
  }
  return (rY < rZ) ? 1 : 2;
}

std::vector<int> findLocalExtrema(const Eigen::VectorXd& x,
                                  int startIdx,
                                  int endIdx,
                                  bool findMaxima,
                                  int minDistanceSamples,
                                  double minProminence)
{
  std::vector<int> peaks;
  startIdx = std::max(1, startIdx);
  endIdx = std::min(static_cast<int>(x.size()) - 2, endIdx);
  if (endIdx <= startIdx)
    return peaks;

  // Candidate extrema
  struct Cand { int idx; double val; };
  std::vector<Cand> cands;
  for (int i = startIdx; i <= endIdx; ++i)
  {
    if (findMaxima)
    {
      if (x(i) > x(i - 1) && x(i) >= x(i + 1))
        cands.push_back({i, x(i)});
    }
    else
    {
      if (x(i) < x(i - 1) && x(i) <= x(i + 1))
        cands.push_back({i, x(i)});
    }
  }

  // Filter by prominence against local neighborhood
  std::vector<Cand> valid;
  int win = std::max(5, minDistanceSamples);
  for (const auto& c : cands)
  {
    int l = std::max(startIdx - 1, c.idx - win);
    int r = std::min(endIdx + 1, c.idx + win);
    double extremeOpposite = c.val;
    for (int k = l; k <= r; ++k)
    {
      if (findMaxima) extremeOpposite = std::min(extremeOpposite, x(k));
      else extremeOpposite = std::max(extremeOpposite, x(k));
    }
    double prom = std::abs(c.val - extremeOpposite);
    if (prom >= minProminence)
      valid.push_back(c);
  }

  // Greedy non-maximum suppression by amplitude
  std::sort(valid.begin(), valid.end(), [findMaxima](const Cand& a, const Cand& b) {
    return findMaxima ? (a.val > b.val) : (a.val < b.val);
  });

  std::vector<bool> suppressed(x.size(), false);
  for (const auto& c : valid)
  {
    if (suppressed[c.idx])
      continue;
    peaks.push_back(c.idx);
    int l = std::max(0, c.idx - minDistanceSamples);
    int r = std::min(static_cast<int>(x.size()) - 1, c.idx + minDistanceSamples);
    for (int k = l; k <= r; ++k)
      suppressed[k] = true;
  }
  std::sort(peaks.begin(), peaks.end());
  return peaks;
}

Eigen::Vector3d computePelvisPoint(const FootMarkerSetInput& fm, int idx)
{
  if (fm.pelvisCenter && idx < fm.pelvisCenter->rows())
    return fm.pelvisCenter->row(idx).transpose();
  // Fallback midpoint of available foot markers (works cleanly as moving body reference if pelvis not supplied)
  Eigen::Vector3d sum = Eigen::Vector3d::Zero();
  int cnt = 0;
  const TrajectoryMatrix* refs[4] = {fm.leftHeel, fm.leftToe, fm.rightHeel, fm.rightToe};
  for (auto* m : refs)
  {
    if (m && idx < m->rows())
    {
      sum += m->row(idx).transpose();
      ++cnt;
    }
  }
  if (cnt > 0)
    return sum / static_cast<double>(cnt);
  return Eigen::Vector3d::Zero();
}

Eigen::Vector3d estimateProgressionDirection(const FootMarkerSetInput& fm,
                                             int startIdx,
                                             int endIdx,
                                             int vertAxis)
{
  Eigen::Vector3d p0 = computePelvisPoint(fm, startIdx);
  Eigen::Vector3d p1 = computePelvisPoint(fm, endIdx);
  Eigen::Vector3d diff = p1 - p0;
  diff(vertAxis) = 0.0;
  if (diff.norm() > 1e-4)
    return diff.normalized();
  // Treadmill / static fallback: check heel-to-toe vector direction!
  if (fm.rightToe && fm.rightHeel && startIdx < fm.rightToe->rows() && startIdx < fm.rightHeel->rows())
  {
    Eigen::Vector3d ht = fm.rightToe->row(startIdx).transpose() - fm.rightHeel->row(startIdx).transpose();
    ht(vertAxis) = 0.0;
    if (ht.norm() > 1e-4)
      return ht.normalized();
  }
  if (fm.leftToe && fm.leftHeel && startIdx < fm.leftToe->rows() && startIdx < fm.leftHeel->rows())
  {
    Eigen::Vector3d ht = fm.leftToe->row(startIdx).transpose() - fm.leftHeel->row(startIdx).transpose();
    ht(vertAxis) = 0.0;
    if (ht.norm() > 1e-4)
      return ht.normalized();
  }
  Eigen::Vector3d fallback = Eigen::Vector3d::Zero();
  fallback((vertAxis == 0) ? 1 : 0) = 1.0;
  return fallback;
}

std::string inferSideFromCop(const TrajectoryMatrix& cop,
                             int copIdx,
                             int markerIdx,
                             const FootMarkerSetInput& fm,
                             int vertAxis)
{
  if (copIdx < 0 || copIdx >= cop.rows())
    return "General";
  Eigen::Vector3d c = cop.row(copIdx).transpose();
  auto dist2D = [&](const TrajectoryMatrix* m) -> double {
    if (!m || markerIdx < 0 || markerIdx >= m->rows())
      return 1e18;
    Eigen::Vector3d p = m->row(markerIdx).transpose();
    if (!std::isfinite(p(0)))
      return 1e18;
    Eigen::Vector3d d = p - c;
    d(vertAxis) = 0.0;
    return d.norm();
  };
  double dL = std::min(dist2D(fm.leftHeel), dist2D(fm.leftToe));
  double dR = std::min(dist2D(fm.rightHeel), dist2D(fm.rightToe));
  if (dL >= 1e17 && dR >= 1e17)
    return "General";
  return (dL <= dR) ? "Left" : "Right";
}

} // namespace

std::vector<DetectedGaitEvent> detectGaitEventsForcePlate(
  const std::vector<ForcePlateInput>& plates,
  const FootMarkerSetInput& footMarkers,
  int firstFrame,
  double pointFreqHz,
  int roiStartFrame,
  int roiEndFrame,
  double thresholdN,
  double minContactMs,
  double minGapMs,
  int verticalAxis,
  double /*coordScaleToMeters*/)
{
  std::vector<DetectedGaitEvent> events;
  if (plates.empty() || pointFreqHz <= 0.0)
    return events;

  int vAxis = (verticalAxis >= 0 && verticalAxis <= 2) ? verticalAxis : detectVerticalAxisForce(plates);
  int minContactFrames = std::max(2, static_cast<int>(std::round(pointFreqHz * minContactMs / 1000.0)));
  int minGapFrames = std::max(1, static_cast<int>(std::round(pointFreqHz * minGapMs / 1000.0)));

  for (const auto& plate : plates)
  {
    if (plate.manualContext.empty())
      continue; // Explicitly disabled in manual mapping

    const int n = plate.force.rows();
    if (n < 4)
      continue;

    const int ratio = std::max(1, plate.samplePerPointFrame);
    const int minContactSamples = minContactFrames * ratio;
    const int minGapSamples = minGapFrames * ratio;

    int i0 = std::clamp((roiStartFrame - firstFrame) * ratio, 0, n - 1);
    int i1 = std::clamp((roiEndFrame - firstFrame + 1) * ratio - 1, i0, n - 1);

    // Check sign convention of vertical GRF (some plates report negative vertical reaction)
    double maxPos = 0.0, maxNeg = 0.0;
    for (int i = i0; i <= i1; ++i)
    {
      double v = plate.force(i, vAxis);
      if (v > maxPos) maxPos = v;
      if (-v > maxNeg) maxNeg = -v;
    }
    double sign = (maxNeg > maxPos * 1.5) ? -1.0 : 1.0;

    std::vector<bool> on(n, false);
    for (int i = i0; i <= i1; ++i)
      on[i] = ((plate.force(i, vAxis) * sign) >= thresholdN);

    // Close tiny drop-outs shorter than minGapSamples
    int i = i0;
    while (i <= i1)
    {
      if (on[i])
      {
        int j = i + 1;
        while (j <= i1 && on[j]) ++j;
        int k = j;
        while (k <= i1 && !on[k]) ++k;
        if (k <= i1 && (k - j) < minGapSamples)
        {
          for (int f = j; f < k; ++f) on[f] = true;
          i = j;
          continue;
        }
        i = k;
      }
      else
      {
        ++i;
      }
    }

    // Extract all valid stance intervals >= minContactSamples
    i = i0;
    while (i <= i1)
    {
      if (!on[i])
      {
        ++i;
        continue;
      }
      int strikeIdx = i;
      while (i <= i1 && on[i]) ++i;
      int offIdx = i - 1;
      if ((offIdx - strikeIdx + 1) < minContactSamples)
        continue;

      int midCopIdx = (strikeIdx + offIdx) / 2;
      int midMarkerIdx = midCopIdx / ratio;
      std::string ctx = plate.manualContext;
      if (ctx == "Auto")
        ctx = inferSideFromCop(plate.position, midCopIdx, midMarkerIdx, footMarkers, vAxis);

      if (strikeIdx > i0)
      {
        DetectedGaitEvent fs;
        fs.label = "Foot Strike";
        fs.context = ctx;
        fs.frame = firstFrame + strikeIdx / ratio;
        fs.timeSec = static_cast<double>(fs.frame - firstFrame) / pointFreqHz;
        fs.iconId = 1;
        fs.description = "Force plate #" + std::to_string(plate.plateIndex + 1) + " Foot Strike";
        events.push_back(fs);
      }
      if (offIdx < i1)
      {
        DetectedGaitEvent fo;
        fo.label = "Foot Off";
        fo.context = ctx;
        fo.frame = firstFrame + offIdx / ratio;
        fo.timeSec = static_cast<double>(fo.frame - firstFrame) / pointFreqHz;
        fo.iconId = 2;
        fo.description = "Force plate #" + std::to_string(plate.plateIndex + 1) + " Foot Off";
        events.push_back(fo);
      }
    }
  }

  std::sort(events.begin(), events.end(), [](const DetectedGaitEvent& a, const DetectedGaitEvent& b) {
    return a.frame < b.frame;
  });
  return events;
}

std::vector<DetectedGaitEvent> detectGaitEventsKinematic(
  const FootMarkerSetInput& footMarkers,
  int firstFrame,
  double pointFreqHz,
  int roiStartFrame,
  int roiEndFrame,
  KinematicGaitMethod method,
  int verticalAxis,
  double minStepDurationMs,
  double smoothCutoffHz)
{
  std::vector<DetectedGaitEvent> events;
  if (pointFreqHz <= 0.0)
    return events;

  int vAxis = (verticalAxis >= 0 && verticalAxis <= 2) ? verticalAxis : detectVerticalAxisMarkers(footMarkers);
  int minDist = std::max(5, static_cast<int>(std::round(pointFreqHz * minStepDurationMs / 1000.0)));

  auto processSide = [&](const std::string& side, const TrajectoryMatrix* heel, const TrajectoryMatrix* toe) {
    if (!heel && !toe)
      return;
    const TrajectoryMatrix* primary = heel ? heel : toe;
    const int n = primary->rows();
    if (n < 20)
      return;

    int i0 = std::clamp(roiStartFrame - firstFrame, 0, n - 1);
    int i1 = std::clamp(roiEndFrame - firstFrame, i0, n - 1);
    if (i1 - i0 < 15)
      return;

    Eigen::VectorXd strikeSignal = Eigen::VectorXd::Zero(n);
    Eigen::VectorXd offSignal = Eigen::VectorXd::Zero(n);

    if (method == KinematicGaitMethod::ZeniExcursion)
    {
      Eigen::Vector3d prog = estimateProgressionDirection(footMarkers, i0, i1, vAxis);
      for (int i = 0; i < n; ++i)
      {
        Eigen::Vector3d pel = computePelvisPoint(footMarkers, i);
        // Use local step-wise progression if walking turns, or overall prog
        if (heel && i < heel->rows())
          strikeSignal(i) = (heel->row(i).transpose() - pel).dot(prog);
        if (toe && i < toe->rows())
          offSignal(i) = (toe->row(i).transpose() - pel).dot(prog);
        else if (heel && i < heel->rows())
          offSignal(i) = strikeSignal(i);
      }

      if (smoothCutoffHz > 0.5 && n > 20)
      {
        strikeSignal = butterworth1D(strikeSignal, pointFreqHz, FilterType::LowPass, smoothCutoffHz, 0.0, 4, true);
        offSignal = butterworth1D(offSignal, pointFreqHz, FilterType::LowPass, smoothCutoffHz, 0.0, 4, true);
      }

      double ampS = strikeSignal.segment(i0, i1 - i0 + 1).maxCoeff() - strikeSignal.segment(i0, i1 - i0 + 1).minCoeff();
      double ampO = offSignal.segment(i0, i1 - i0 + 1).maxCoeff() - offSignal.segment(i0, i1 - i0 + 1).minCoeff();

      auto fsIdx = findLocalExtrema(strikeSignal, i0 + 1, i1 - 1, true, minDist, ampS * 0.20);
      auto foIdx = findLocalExtrema(offSignal, i0 + 1, i1 - 1, false, minDist, ampO * 0.20);

      for (int idx : fsIdx)
      {
        DetectedGaitEvent ev;
        ev.label = "Foot Strike";
        ev.context = side;
        ev.frame = firstFrame + idx;
        ev.timeSec = static_cast<double>(ev.frame - 1) / pointFreqHz;
        ev.iconId = 1;
        ev.description = "Kinematic (Zeni) Foot Strike";
        events.push_back(ev);
      }
      for (int idx : foIdx)
      {
        DetectedGaitEvent ev;
        ev.label = "Foot Off";
        ev.context = side;
        ev.frame = firstFrame + idx;
        ev.timeSec = static_cast<double>(ev.frame - 1) / pointFreqHz;
        ev.iconId = 2;
        ev.description = "Kinematic (Zeni) Foot Off";
        events.push_back(ev);
      }
    }
    else // O'Connor et al. (2007) Foot Velocity Algorithm
    {
      Eigen::VectorXd fz(n);
      for (int i = 0; i < n; ++i)
      {
        if (heel && toe && i < heel->rows() && i < toe->rows())
          fz(i) = 0.5 * ((*heel)(i, vAxis) + (*toe)(i, vAxis));
        else if (heel && i < heel->rows())
          fz(i) = (*heel)(i, vAxis);
        else
          fz(i) = (*toe)(i, vAxis);
      }
      if (smoothCutoffHz > 0.5 && n > 20)
        fz = butterworth1D(fz, pointFreqHz, FilterType::LowPass, smoothCutoffHz, 0.0, 4, true);

      Eigen::VectorXd vz = Eigen::VectorXd::Zero(n);
      for (int i = 1; i < n - 1; ++i)
        vz(i) = (fz(i + 1) - fz(i - 1)) * (0.5 * pointFreqHz);

      double ampV = vz.segment(i0, i1 - i0 + 1).maxCoeff() - vz.segment(i0, i1 - i0 + 1).minCoeff();
      auto fsIdx = findLocalExtrema(vz, i0 + 2, i1 - 2, false, minDist, ampV * 0.20);
      auto foIdx = findLocalExtrema(vz, i0 + 2, i1 - 2, true, minDist, ampV * 0.20);

      for (int idx : fsIdx)
      {
        DetectedGaitEvent ev;
        ev.label = "Foot Strike";
        ev.context = side;
        ev.frame = firstFrame + idx;
        ev.timeSec = static_cast<double>(ev.frame - 1) / pointFreqHz;
        ev.iconId = 1;
        ev.description = "Kinematic (O'Connor FVA) Foot Strike";
        events.push_back(ev);
      }
      for (int idx : foIdx)
      {
        DetectedGaitEvent ev;
        ev.label = "Foot Off";
        ev.context = side;
        ev.frame = firstFrame + idx;
        ev.timeSec = static_cast<double>(ev.frame - 1) / pointFreqHz;
        ev.iconId = 2;
        ev.description = "Kinematic (O'Connor FVA) Foot Off";
        events.push_back(ev);
      }
    }
  };

  processSide("Left", footMarkers.leftHeel, footMarkers.leftToe);
  processSide("Right", footMarkers.rightHeel, footMarkers.rightToe);

  std::sort(events.begin(), events.end(), [](const DetectedGaitEvent& a, const DetectedGaitEvent& b) {
    return a.frame < b.frame;
  });
  return events;
}

SpatiotemporalSummary computeSpatiotemporalSummary(
  const std::vector<DetectedGaitEvent>& events,
  const FootMarkerSetInput& footMarkers,
  int firstFrame,
  double pointFreqHz,
  double coordScaleToMeters)
{
  SpatiotemporalSummary s;
  if (pointFreqHz <= 0.0)
    return s;

  auto analyzeSide = [&](const std::string& side,
                         const TrajectoryMatrix* heel,
                         int& cycleCount,
                         double& strideTimeSum,
                         double& stancePctSum,
                         double& strideLenSum) {
    std::vector<int> fs, fo;
    for (const auto& e : events)
    {
      if (e.context == side)
      {
        if (e.label == "Foot Strike") fs.push_back(e.frame);
        else if (e.label == "Foot Off") fo.push_back(e.frame);
      }
    }
    std::sort(fs.begin(), fs.end());
    std::sort(fo.begin(), fo.end());

    int nStance = 0;
    for (size_t i = 0; i + 1 < fs.size(); ++i)
    {
      int f0 = fs[i], f1 = fs[i + 1];
      if (f1 <= f0) continue;
      double dt = static_cast<double>(f1 - f0) / pointFreqHz;
      strideTimeSum += dt;
      ++cycleCount;

      if (heel)
      {
        int i0 = f0 - firstFrame;
        int i1 = f1 - firstFrame;
        if (i0 >= 0 && i1 < heel->rows())
        {
          double dist = (heel->row(i1) - heel->row(i0)).norm() * coordScaleToMeters;
          strideLenSum += dist;
        }
      }

      for (int offF : fo)
      {
        if (offF > f0 && offF < f1)
        {
          stancePctSum += 100.0 * static_cast<double>(offF - f0) / static_cast<double>(f1 - f0);
          ++nStance;
          break;
        }
      }
    }
    if (cycleCount > 0)
    {
      strideTimeSum /= cycleCount;
      strideLenSum /= cycleCount;
    }
    if (nStance > 0)
      stancePctSum /= nStance;
  };

  double lStrideT = 0.0, lStance = 0.0, lStrideL = 0.0;
  double rStrideT = 0.0, rStance = 0.0, rStrideL = 0.0;
  analyzeSide("Left", footMarkers.leftHeel, s.leftCycleCount, lStrideT, lStance, lStrideL);
  analyzeSide("Right", footMarkers.rightHeel, s.rightCycleCount, rStrideT, rStance, rStrideL);

  s.leftStrideTimeSec = lStrideT;
  s.rightStrideTimeSec = rStrideT;
  s.leftStancePct = lStance;
  s.rightStancePct = rStance;
  s.leftSwingPct = (lStance > 0.0) ? (100.0 - lStance) : 0.0;
  s.rightSwingPct = (rStance > 0.0) ? (100.0 - rStance) : 0.0;
  s.leftStrideLengthM = lStrideL;
  s.rightStrideLengthM = rStrideL;
  s.leftStepLengthM = (lStrideL > 0.0) ? (0.5 * lStrideL) : 0.0;
  s.rightStepLengthM = (rStrideL > 0.0) ? (0.5 * rStrideL) : 0.0;

  double avgStrideT = 0.0;
  if (s.leftCycleCount > 0 && s.rightCycleCount > 0)
    avgStrideT = 0.5 * (lStrideT + rStrideT);
  else if (s.leftCycleCount > 0)
    avgStrideT = lStrideT;
  else if (s.rightCycleCount > 0)
    avgStrideT = rStrideT;

  if (avgStrideT > 0.0)
  {
    s.cadenceStepsPerMin = 120.0 / avgStrideT;
    double avgLen = (s.leftCycleCount > 0 && s.rightCycleCount > 0) ? 0.5 * (lStrideL + rStrideL)
                    : (s.leftCycleCount > 0 ? lStrideL : rStrideL);
    s.walkingSpeedMps = avgLen / avgStrideT;
  }

  if (lStance > 0.0 && rStance > 0.0)
    s.doubleSupportPct = std::max(0.0, (lStance + rStance) - 100.0);

  return s;
}

ForceBalanceMetrics computeForceBalanceMetrics(
  const ForcePlateInput& plate,
  double sampleRateHz,
  double thresholdN,
  int verticalAxis,
  double coordScaleToMeters)
{
  ForceBalanceMetrics m;
  m.plateIndex = plate.plateIndex;
  const int n = plate.force.rows();
  if (n < 2 || sampleRateHz <= 0.0)
    return m;

  int vAxis = (verticalAxis >= 0 && verticalAxis <= 2) ? verticalAxis : detectVerticalAxisForce({plate});
  int a1 = (vAxis == 0) ? 1 : 0;
  int a2 = (vAxis == 2) ? 1 : 2;

  double maxPos = 0.0, maxNeg = 0.0;
  for (int i = 0; i < n; ++i)
  {
    double v = plate.force(i, vAxis);
    if (v > maxPos) maxPos = v;
    if (-v > maxNeg) maxNeg = -v;
  }
  double sign = (maxNeg > maxPos * 1.5) ? -1.0 : 1.0;

  std::vector<double> x1, x2;
  x1.reserve(n);
  x2.reserve(n);
  double dt = 1.0 / sampleRateHz;

  for (int i = 0; i < n; ++i)
  {
    double fz = plate.force(i, vAxis) * sign;
    if (fz >= thresholdN)
    {
      ++m.activeSamples;
      if (fz > m.peakVerticalForceN)
        m.peakVerticalForceN = fz;
      m.verticalImpulseNs += fz * dt;
      if (i > 0)
      {
        double df = (fz - plate.force(i - 1, vAxis) * sign) * sampleRateHz;
        if (df > m.maxLoadingRateNps)
          m.maxLoadingRateNps = df;
      }
      if (i < plate.position.rows())
      {
        double c1 = plate.position(i, a1) * coordScaleToMeters;
        double c2 = plate.position(i, a2) * coordScaleToMeters;
        if (std::isfinite(c1) && std::isfinite(c2))
        {
          x1.push_back(c1);
          x2.push_back(c2);
        }
      }
    }
  }

  m.contactDurationSec = static_cast<double>(m.activeSamples) * dt;
  if (x1.size() >= 2)
  {
    double path = 0.0;
    double min1 = x1[0], max1 = x1[0], min2 = x2[0], max2 = x2[0];
    double sum1 = 0.0, sum2 = 0.0;
    for (size_t i = 0; i < x1.size(); ++i)
    {
      sum1 += x1[i];
      sum2 += x2[i];
      min1 = std::min(min1, x1[i]);
      max1 = std::max(max1, x1[i]);
      min2 = std::min(min2, x2[i]);
      max2 = std::max(max2, x2[i]);
      if (i > 0)
      {
        double d1 = x1[i] - x1[i - 1];
        double d2 = x2[i] - x2[i - 1];
        path += std::sqrt(d1 * d1 + d2 * d2);
      }
    }
    m.copPathLengthM = path;
    m.meanCopVelocityMps = path / (static_cast<double>(x1.size() - 1) * dt);
    m.copRangeAxis1M = max1 - min1;
    m.copRangeAxis2M = max2 - min2;

    // 95% confidence ellipse area: pi * chi2(0.95, 2) * sqrt(lambda1 * lambda2), chi2(0.95, 2) = 5.991
    double mean1 = sum1 / static_cast<double>(x1.size());
    double mean2 = sum2 / static_cast<double>(x2.size());
    double s11 = 0.0, s22 = 0.0, s12 = 0.0;
    for (size_t i = 0; i < x1.size(); ++i)
    {
      double d1 = x1[i] - mean1;
      double d2 = x2[i] - mean2;
      s11 += d1 * d1;
      s22 += d2 * d2;
      s12 += d1 * d2;
    }
    double denom = static_cast<double>(x1.size() - 1);
    s11 /= denom;
    s22 /= denom;
    s12 /= denom;
    double det = std::max(0.0, s11 * s22 - s12 * s12);
    m.swayArea95EllipseM2 = M_PI * 5.9914645 * std::sqrt(det);
  }
  return m;
}

std::vector<double> resampleTo101(const Eigen::VectorXd& signal, int startIdx, int endIdx)
{
  std::vector<double> out(101, 0.0);
  if (signal.size() == 0 || endIdx <= startIdx || startIdx < 0 || endIdx >= signal.size())
    return out;

  const double span = static_cast<double>(endIdx - startIdx);
  for (int k = 0; k <= 100; ++k)
  {
    double pos = static_cast<double>(startIdx) + (static_cast<double>(k) / 100.0) * span;
    int i0 = static_cast<int>(std::floor(pos));
    int i1 = std::min(endIdx, i0 + 1);
    double t = pos - static_cast<double>(i0);
    out[k] = (1.0 - t) * signal(i0) + t * signal(i1);
  }
  return out;
}

EnsembleCurve101 computeEnsemble101(const Eigen::VectorXd& signal,
                                     const std::vector<std::pair<int, int>>& cycleSampleRanges)
{
  EnsembleCurve101 res;
  res.mean.assign(101, 0.0);
  res.sd.assign(101, 0.0);
  if (signal.size() == 0 || cycleSampleRanges.empty())
    return res;

  std::vector<std::vector<double>> curves;
  for (const auto& r : cycleSampleRanges)
  {
    if (r.second > r.first && r.first >= 0 && r.second < signal.size())
      curves.push_back(resampleTo101(signal, r.first, r.second));
  }
  res.cycleCount = static_cast<int>(curves.size());
  if (res.cycleCount == 0)
    return res;

  for (int k = 0; k <= 100; ++k)
  {
    double sum = 0.0;
    for (const auto& c : curves)
      sum += c[k];
    res.mean[k] = sum / static_cast<double>(res.cycleCount);
    if (res.cycleCount > 1)
    {
      double var = 0.0;
      for (const auto& c : curves)
      {
        double d = c[k] - res.mean[k];
        var += d * d;
      }
      res.sd[k] = std::sqrt(var / static_cast<double>(res.cycleCount - 1));
    }
  }
  return res;
}

} // namespace mokka::biomech
