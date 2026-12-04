#ifndef MokkaBiomech_GaitAnalysis_h
#define MokkaBiomech_GaitAnalysis_h

#include "SignalProcessing.h"
#include <Eigen/Core>
#include <string>
#include <vector>

namespace mokka::biomech
{

struct DetectedGaitEvent
{
  std::string label;   // "Foot Strike" or "Foot Off"
  std::string context; // "Right", "Left", or "General"
  int frame = 1;       // 1-based frame matching Acquisition::firstFrame()
  double timeSec = 0.0;
  int iconId = 1;      // 1 = Foot Strike, 2 = Foot Off (BTK convention)
  std::string description;
};

struct ForcePlateInput
{
  int plateIndex = 0;
  int samplePerPointFrame = 1;
  TrajectoryMatrix force;    // N x 3
  TrajectoryMatrix position; // N x 3 (PWA / COP in marker coordinate units)
  std::string manualContext; // "Auto", "Left", "Right", "General", or "" (skip)
};

struct FootMarkerSetInput
{
  const TrajectoryMatrix* leftHeel = nullptr;
  const TrajectoryMatrix* leftToe = nullptr;
  const TrajectoryMatrix* rightHeel = nullptr;
  const TrajectoryMatrix* rightToe = nullptr;
  const TrajectoryMatrix* pelvisCenter = nullptr; // optional (for Zeni; auto-approximated if null)
};

enum class KinematicGaitMethod
{
  ZeniExcursion = 0,
  OConnorFootVelocity = 1
};

// Detect multi-cycle gait events from force plates
std::vector<DetectedGaitEvent> detectGaitEventsForcePlate(
  const std::vector<ForcePlateInput>& plates,
  const FootMarkerSetInput& footMarkers,
  int firstFrame,
  double pointFreqHz,
  int roiStartFrame,
  int roiEndFrame,
  double thresholdN = 15.0,
  double minContactMs = 100.0,
  double minGapMs = 50.0,
  int verticalAxis = -1, // -1 = auto
  double coordScaleToMeters = 0.001);

// Detect multi-cycle gait events purely from kinematic markers (no force plate needed)
std::vector<DetectedGaitEvent> detectGaitEventsKinematic(
  const FootMarkerSetInput& footMarkers,
  int firstFrame,
  double pointFreqHz,
  int roiStartFrame,
  int roiEndFrame,
  KinematicGaitMethod method = KinematicGaitMethod::ZeniExcursion,
  int verticalAxis = -1,    // -1 = auto
  double minStepDurationMs = 300.0,
  double smoothCutoffHz = 6.0);

struct SpatiotemporalSummary
{
  int leftCycleCount = 0;
  int rightCycleCount = 0;
  double leftStrideTimeSec = 0.0;
  double rightStrideTimeSec = 0.0;
  double leftStancePct = 0.0;
  double rightStancePct = 0.0;
  double leftSwingPct = 0.0;
  double rightSwingPct = 0.0;
  double doubleSupportPct = 0.0;
  double cadenceStepsPerMin = 0.0;
  double leftStrideLengthM = 0.0;
  double rightStrideLengthM = 0.0;
  double leftStepLengthM = 0.0;
  double rightStepLengthM = 0.0;
  double walkingSpeedMps = 0.0;
};

SpatiotemporalSummary computeSpatiotemporalSummary(
  const std::vector<DetectedGaitEvent>& events,
  const FootMarkerSetInput& footMarkers,
  int firstFrame,
  double pointFreqHz,
  double coordScaleToMeters = 0.001);

struct ForceBalanceMetrics
{
  int plateIndex = 0;
  int activeSamples = 0;
  double contactDurationSec = 0.0;
  double peakVerticalForceN = 0.0;
  double verticalImpulseNs = 0.0;
  double maxLoadingRateNps = 0.0;
  double copPathLengthM = 0.0;
  double meanCopVelocityMps = 0.0;
  double copRangeAxis1M = 0.0;
  double copRangeAxis2M = 0.0;
  double swayArea95EllipseM2 = 0.0;
};

ForceBalanceMetrics computeForceBalanceMetrics(
  const ForcePlateInput& plate,
  double sampleRateHz,
  double thresholdN = 15.0,
  int verticalAxis = -1,
  double coordScaleToMeters = 0.001);

// Resample a scalar series over [startIdx .. endIdx] (0-based) into 101 points (0%..100%)
std::vector<double> resampleTo101(const Eigen::VectorXd& signal, int startIdx, int endIdx);

struct EnsembleCurve101
{
  std::vector<double> mean; // 101
  std::vector<double> sd;   // 101
  int cycleCount = 0;
};

EnsembleCurve101 computeEnsemble101(const Eigen::VectorXd& signal,
                                     const std::vector<std::pair<int, int>>& cycleSampleRanges);

} // namespace mokka::biomech

#endif // MokkaBiomech_GaitAnalysis_h
