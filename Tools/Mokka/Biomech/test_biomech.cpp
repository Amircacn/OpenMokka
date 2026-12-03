#include "SignalProcessing.h"
#include "GapFilling.h"
#include "GaitAnalysis.h"
#include "MarkerSet.h"

#include <QCoreApplication>
#include <QDir>
#include <cmath>
#include <iostream>
#include <cassert>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

using namespace mokka::biomech;

static void testSignalProcessing()
{
  // 1. Notch 50 Hz + Low-pass test at fs = 1000 Hz
  const int n = 2000;
  const double fs = 1000.0;
  Eigen::VectorXd sig(n);
  for (int i = 0; i < n; ++i)
  {
    double t = static_cast<double>(i) / fs;
    sig(i) = 1.0 * std::sin(2.0 * M_PI * 10.0 * t) + 2.0 * std::sin(2.0 * M_PI * 50.0 * t);
  }
  auto specBefore = computeSpectralMetrics(sig, fs);
  auto notched = notchFilter1D(sig, fs, 50.0, 30.0, true);
  auto specAfter = computeSpectralMetrics(notched, fs);
  assert(specAfter.rms < specBefore.rms * 0.6);
  assert(std::abs(specAfter.meanFreqHz - 10.0) < 3.0);

  // 2. EMG Envelope + Burst Detection
  Eigen::VectorXd emg = Eigen::VectorXd::Zero(n);
  for (int i = 0; i < n; ++i)
  {
    double t = static_cast<double>(i) / fs;
    double noise = 0.01 * std::sin(2.0 * M_PI * 137.0 * t);
    double burst = (i >= 500 && i <= 900) ? 1.0 * std::sin(2.0 * M_PI * 80.0 * t) : 0.0;
    emg(i) = noise + burst;
  }
  auto env = runEmgEnvelopePipeline(emg, fs, 50.0, 20.0, 450.0, 6.0, false, 50);
  assert(env(700) > env(200) * 10.0);
  auto bursts = detectEmgBursts(emg, fs, 0.05, 0.35, 3.0, 30.0, 20.0, true);
  assert(bursts.size() == 1);
  assert(std::abs(bursts[0].startSec - 0.50) < 0.05);
  assert(std::abs(bursts[0].endSec - 0.90) < 0.05);

  // 3. Trajectory despike + Savitzky-Golay
  TrajectoryMatrix traj(100, 3);
  ResidualVector res = ResidualVector::Ones(100);
  for (int i = 0; i < 100; ++i)
  {
    double t = static_cast<double>(i) * 0.01;
    traj(i, 0) = 100.0 * t;
    traj(i, 1) = 10.0 * std::sin(2.0 * M_PI * t);
    traj(i, 2) = 500.0;
  }
  traj(40, 2) = 900.0; // huge spike
  int despiked = despikeTrajectory(traj, res, 6.0, 2);
  assert(despiked >= 1 && res(40) < 0.0);

  std::cout << "[PASS] testSignalProcessing\n";
}

static void testGapFilling()
{
  const int n = 120;
  // Rigid body rotation + translation of 4 cluster markers
  std::vector<TrajectoryMatrix> donors(3, TrajectoryMatrix(n, 3));
  std::vector<ResidualVector> donorRes(3, ResidualVector::Ones(n));
  TrajectoryMatrix target(n, 3);
  TrajectoryMatrix truth(n, 3);
  ResidualVector targetRes = ResidualVector::Ones(n);

  Eigen::Vector3d localD[3] = {
    {50.0, 0.0, 0.0},
    {0.0, 60.0, 0.0},
    {0.0, 0.0, 40.0}
  };
  Eigen::Vector3d localTarget(30.0, 40.0, 20.0);

  for (int i = 0; i < n; ++i)
  {
    double ang = 0.03 * i;
    Eigen::Matrix3d R;
    R << std::cos(ang), -std::sin(ang), 0.0,
         std::sin(ang),  std::cos(ang), 0.0,
         0.0,            0.0,           1.0;
    Eigen::Vector3d trans(2.0 * i, 10.0 * std::sin(0.05 * i), 500.0);
    for (int d = 0; d < 3; ++d)
    {
      Eigen::Vector3d p = R * localD[d] + trans;
      donors[d].row(i) = p.transpose();
    }
    Eigen::Vector3d pt = R * localTarget + trans;
    truth.row(i) = pt.transpose();
    target.row(i) = pt.transpose();
  }

  // Create a 20-frame gap [40..59]
  for (int i = 40; i <= 59; ++i)
  {
    target.row(i).setZero();
    targetRes(i) = -1.0;
  }

  auto gaps = scanMarkerGaps(target, targetRes);
  assert(gaps.size() == 1 && gaps[0].length() == 20);

  // Test Rigid-Body SVD fill
  std::vector<DonorTrajectory> donorPtrs;
  for (int d = 0; d < 3; ++d)
    donorPtrs.push_back({&donors[d], &donorRes[d]});

  TrajectoryMatrix rbCoords = target;
  ResidualVector rbRes = targetRes;
  int filled = fillAllMarkerGaps(rbCoords, rbRes, GapFillMethod::RigidBodySVD, donorPtrs);
  assert(filled == 20);
  double maxErr = 0.0;
  for (int i = 40; i <= 59; ++i)
  {
    assert(rbRes(i) >= 0.0);
    double err = (rbCoords.row(i) - truth.row(i)).norm();
    if (err > maxErr) maxErr = err;
  }
  assert(maxErr < 1e-6);

  // Test PCHIP on short gap
  TrajectoryMatrix pchipCoords = target;
  ResidualVector pchipRes = targetRes;
  int filledP = fillAllMarkerGaps(pchipCoords, pchipRes, GapFillMethod::PCHIP);
  assert(filledP == 20);
  for (int i = 40; i <= 59; ++i)
    assert(pchipRes(i) >= 0.0);

  std::cout << "[PASS] testGapFilling (RigidBodySVD maxErr=" << maxErr << ")\n";
}

static void testGaitAnalysis()
{
  const double fs = 100.0;
  const int n = 400; // 4 seconds, ~4 gait cycles (1 Hz stride)
  TrajectoryMatrix lHeel(n, 3), lToe(n, 3), rHeel(n, 3), rToe(n, 3), pelvis(n, 3);
  for (int i = 0; i < n; ++i)
  {
    double t = static_cast<double>(i) / fs;
    double px = 1200.0 * t; // 1.2 m/s walking along +X, Z up
    pelvis.row(i) = Eigen::Vector3d(px, 0.0, 950.0);
    double phaseR = 2.0 * M_PI * 1.0 * t;
    double phaseL = phaseR + M_PI;
    rHeel.row(i) = Eigen::Vector3d(px + 300.0 * std::sin(phaseR), -100.0, 50.0 + 40.0 * std::max(0.0, -std::cos(phaseR)));
    rToe.row(i)  = Eigen::Vector3d(px + 300.0 * std::sin(phaseR - 0.5) + 120.0, -100.0, 30.0);
    lHeel.row(i) = Eigen::Vector3d(px + 300.0 * std::sin(phaseL),  100.0, 50.0 + 40.0 * std::max(0.0, -std::cos(phaseL)));
    lToe.row(i)  = Eigen::Vector3d(px + 300.0 * std::sin(phaseL - 0.5) + 120.0,  100.0, 30.0);
  }

  FootMarkerSetInput fm{&lHeel, &lToe, &rHeel, &rToe, &pelvis};
  auto kinEvents = detectGaitEventsKinematic(fm, 1, fs, 1, n, KinematicGaitMethod::ZeniExcursion, 2, 350.0, 6.0);
  assert(kinEvents.size() >= 8);

  auto st = computeSpatiotemporalSummary(kinEvents, fm, 1, fs, 0.001);
  assert(st.leftCycleCount >= 2 && st.rightCycleCount >= 2);
  assert(std::abs(st.cadenceStepsPerMin - 120.0) < 15.0);
  assert(std::abs(st.walkingSpeedMps - 1.2) < 0.25);

  // Force plate multi-cycle + COP test
  ForcePlateInput fp;
  fp.plateIndex = 0;
  fp.manualContext = "Auto";
  fp.force = TrajectoryMatrix::Zero(n, 3);
  fp.position = TrajectoryMatrix::Zero(n, 3);
  for (int i = 50; i <= 110; ++i)
  {
    fp.force(i, 2) = 700.0 * std::sin(M_PI * (i - 50) / 60.0);
    fp.position.row(i) = lHeel.row(i);
  }
  for (int i = 200; i <= 260; ++i)
  {
    fp.force(i, 2) = 720.0 * std::sin(M_PI * (i - 200) / 60.0);
    fp.position.row(i) = rHeel.row(i);
  }
  auto fpEvents = detectGaitEventsForcePlate({fp}, fm, 1, fs, 1, n, 20.0, 100.0, 50.0, 2, 0.001);
  assert(fpEvents.size() == 4);
  assert(fpEvents[0].context == "Left" && fpEvents[0].label == "Foot Strike");
  assert(fpEvents[2].context == "Right" && fpEvents[2].label == "Foot Strike");

  auto bal = computeForceBalanceMetrics(fp, fs, 20.0, 2, 0.001);
  assert(bal.peakVerticalForceN > 690.0);
  assert(bal.verticalImpulseNs > 200.0);

  std::cout << "[PASS] testGaitAnalysis (kinEvents=" << kinEvents.size()
            << ", fpEvents=" << fpEvents.size()
            << ", cadence=" << st.cadenceStepsPerMin << ")\n";
}

static void testMarkerSet()
{
  auto presets = MarkerSetDefinition::builtinPresets();
  assert(presets.size() >= 4);
  QString tmpPath = QDir::tempPath() + "/mokka_test_preset.mset";
  QString err;
  assert(presets[0].saveToJsonFile(tmpPath, &err));
  MarkerSetDefinition loaded;
  assert(MarkerSetDefinition::loadFromFile(tmpPath, loaded, &err));
  assert(loaded.markers.size() == presets[0].markers.size());
  assert(loaded.segments.size() == presets[0].segments.size());
  QFile::remove(tmpPath);
  std::cout << "[PASS] testMarkerSet\n";
}

int main(int argc, char** argv)
{
  QCoreApplication app(argc, argv);
  testSignalProcessing();
  testGapFilling();
  testGaitAnalysis();
  testMarkerSet();
  std::cout << "ALL MokkaBiomechTests PASSED!\n";
  return 0;
}
