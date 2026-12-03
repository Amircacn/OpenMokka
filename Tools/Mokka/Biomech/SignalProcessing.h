#ifndef MokkaBiomech_SignalProcessing_h
#define MokkaBiomech_SignalProcessing_h

#include <Eigen/Core>
#include <vector>

namespace mokka::biomech
{

enum class FilterType
{
  LowPass = 0,
  HighPass = 1,
  BandPass = 2
};

struct SpectralMetrics
{
  double rms = 0.0;
  double iemg = 0.0;
  double peakAbs = 0.0;
  double medianFreqHz = 0.0; // MDF
  double meanFreqHz = 0.0;   // MNF
  double totalPower = 0.0;
  std::vector<double> frequenciesHz;
  std::vector<double> psd;
};

struct EmgBurst
{
  int startSample = 0;
  int endSample = 0;
  double startSec = 0.0;
  double endSec = 0.0;
  double peakAbs = 0.0;
  double rms = 0.0;
};

// 1D analog / EMG signal processing
Eigen::VectorXd butterworth1D(const Eigen::VectorXd& signal,
                              double sampleRateHz,
                              FilterType type,
                              double cutoffLowHz,
                              double cutoffHighHz,
                              int order,
                              bool zeroLag = true);

Eigen::VectorXd notchFilter1D(const Eigen::VectorXd& signal,
                              double sampleRateHz,
                              double notchFreqHz = 50.0,
                              double qFactor = 30.0,
                              bool zeroLag = true);

Eigen::VectorXd rectify1D(const Eigen::VectorXd& signal);

Eigen::VectorXd movingRMS1D(const Eigen::VectorXd& signal, int windowSamples);

Eigen::VectorXd movingAverage1D(const Eigen::VectorXd& signal, int windowSamples);

Eigen::VectorXd normalizePercentMVC(const Eigen::VectorXd& signal, double mvcPeakValue);

// Full standard EMG pipeline: optional Notch -> BandPass -> DC Offset removal -> Rectify -> Envelope (LowPass or RMS)
Eigen::VectorXd runEmgEnvelopePipeline(const Eigen::VectorXd& rawSignal,
                                       double sampleRateHz,
                                       double notchFreqHz = 50.0,
                                       double bpLowHz = 20.0,
                                       double bpHighHz = 450.0,
                                       double envCutoffHz = 6.0,
                                       bool useRmsEnvelope = false,
                                       int rmsWindowMs = 50);

SpectralMetrics computeSpectralMetrics(const Eigen::VectorXd& signal, double sampleRateHz);

std::vector<EmgBurst> detectEmgBursts(const Eigen::VectorXd& signal,
                                      double sampleRateHz,
                                      double restStartSec,
                                      double restEndSec,
                                      double thresholdSD = 3.0,
                                      double minBurstMs = 30.0,
                                      double minSilenceMs = 25.0,
                                      bool useTKEO = true);

// 3D marker trajectory processing (segment-aware around occluded frames where residuals < 0)
using TrajectoryMatrix = Eigen::Matrix<double, Eigen::Dynamic, 3>;
using ResidualVector = Eigen::Matrix<double, Eigen::Dynamic, 1>;

TrajectoryMatrix butterworthTrajectory(const TrajectoryMatrix& coords,
                                       const ResidualVector& residuals,
                                       double sampleRateHz,
                                       double cutoffHz,
                                       int order = 4,
                                       bool zeroLag = true);

TrajectoryMatrix savitzkyGolayTrajectory(const TrajectoryMatrix& coords,
                                         const ResidualVector& residuals,
                                         int windowSize = 9,
                                         int polyOrder = 3);

// Detects isolated trajectory spikes via MAD of step-to-step displacements and marks them occluded (residual = -1)
int despikeTrajectory(TrajectoryMatrix& coords,
                      ResidualVector& residuals,
                      double madThreshold = 8.0,
                      int maxConsecutiveSpikeFrames = 3);

} // namespace mokka::biomech

#endif // MokkaBiomech_SignalProcessing_h
