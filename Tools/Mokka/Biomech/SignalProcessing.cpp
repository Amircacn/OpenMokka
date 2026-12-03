#include "SignalProcessing.h"

#include <btkEigen/SignalProcessing/IIRFilterDesign.h>
#include <btkEigen/SignalProcessing/FiltFilt.h>
#include <btkEigen/SignalProcessing/Filter.h>

#include <Eigen/LU>
#include <algorithm>
#include <cmath>
#include <complex>
#include <numeric>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace mokka::biomech
{

namespace
{

bool isSampleValid(const TrajectoryMatrix& coords, const ResidualVector& residuals, int i)
{
  if (i < 0 || i >= coords.rows())
    return false;
  if (residuals.size() == coords.rows() && residuals(i) < 0.0)
    return false;
  return std::isfinite(coords(i, 0)) && std::isfinite(coords(i, 1)) && std::isfinite(coords(i, 2));
}

struct ContiguousSpan
{
  int start;
  int end; // inclusive
};

std::vector<ContiguousSpan> findValidSpans(const TrajectoryMatrix& coords, const ResidualVector& residuals)
{
  std::vector<ContiguousSpan> spans;
  const int n = coords.rows();
  int i = 0;
  while (i < n)
  {
    while (i < n && !isSampleValid(coords, residuals, i))
      ++i;
    if (i >= n)
      break;
    int start = i;
    while (i < n && isSampleValid(coords, residuals, i))
      ++i;
    spans.push_back({start, i - 1});
  }
  return spans;
}

void fftInPlace(std::vector<std::complex<double>>& a)
{
  const size_t n = a.size();
  for (size_t i = 1, j = 0; i < n; ++i)
  {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1)
      j ^= bit;
    j ^= bit;
    if (i < j)
      std::swap(a[i], a[j]);
  }
  for (size_t len = 2; len <= n; len <<= 1)
  {
    double ang = -2.0 * M_PI / static_cast<double>(len);
    std::complex<double> wlen(std::cos(ang), std::sin(ang));
    for (size_t i = 0; i < n; i += len)
    {
      std::complex<double> w(1.0, 0.0);
      for (size_t j = 0; j < len / 2; ++j)
      {
        std::complex<double> u = a[i + j];
        std::complex<double> v = a[i + j + len / 2] * w;
        a[i + j] = u + v;
        a[i + j + len / 2] = u - v;
        w *= wlen;
      }
    }
  }
}

std::vector<double> savitzkyGolayWeights(int windowSize, int polyOrder)
{
  const int half = windowSize / 2;
  const int m = polyOrder + 1;
  Eigen::MatrixXd A(windowSize, m);
  for (int i = -half; i <= half; ++i)
  {
    double v = 1.0;
    for (int j = 0; j < m; ++j)
    {
      A(i + half, j) = v;
      v *= static_cast<double>(i);
    }
  }
  Eigen::MatrixXd AtA = A.transpose() * A;
  Eigen::VectorXd e0 = Eigen::VectorXd::Zero(m);
  e0(0) = 1.0;
  Eigen::VectorXd c;
  AtA.lu().solve(e0, &c);
  Eigen::VectorXd w = A * c;
  std::vector<double> weights(windowSize);
  for (int i = 0; i < windowSize; ++i)
    weights[i] = w(i);
  return weights;
}

} // namespace

Eigen::VectorXd butterworth1D(const Eigen::VectorXd& signal,
                              double sampleRateHz,
                              FilterType type,
                              double cutoffLowHz,
                              double cutoffHighHz,
                              int order,
                              bool zeroLag)
{
  if (signal.size() < 6 || sampleRateHz <= 0.0)
    return signal;
  const double nyq = sampleRateHz * 0.5;
  int n = std::clamp(order, 1, 10);
  if (zeroLag && (n % 2 != 0))
    n += 1;

  Eigen::Matrix<double, Eigen::Dynamic, 1> b, a;
  if (type == FilterType::LowPass)
  {
    double wn = std::clamp(cutoffLowHz / nyq, 1e-4, 0.99);
    if (zeroLag)
      btkEigen::adjustZeroLagButterworth(n, wn);
    btkEigen::butter(&b, &a, n, wn, btkEigen::LowPass);
  }
  else if (type == FilterType::HighPass)
  {
    double wn = std::clamp(cutoffLowHz / nyq, 1e-4, 0.99);
    if (zeroLag)
      btkEigen::adjustZeroLagButterworth(n, wn);
    btkEigen::butter(&b, &a, n, wn, btkEigen::HighPass);
  }
  else
  {
    double lo = std::clamp(cutoffLowHz / nyq, 1e-4, 0.98);
    double hi = std::clamp(cutoffHighHz / nyq, lo + 1e-4, 0.99);
    double wn[2] = {lo, hi};
    if (zeroLag)
      btkEigen::adjustZeroLagButterworth(n, &wn);
    btkEigen::butter(&b, &a, n, wn, btkEigen::BandPass);
  }

  // btkEigen::filtfilt requires signal length > 3*(max(a.size(), b.size()) - 1)
  int padMin = 3 * (std::max(a.size(), b.size()) - 1) + 1;
  if (signal.size() <= padMin)
    return signal;

  if (zeroLag)
    return btkEigen::filtfilt(b, a, signal);
  return btkEigen::filter(b, a, signal);
}

Eigen::VectorXd notchFilter1D(const Eigen::VectorXd& signal,
                              double sampleRateHz,
                              double notchFreqHz,
                              double qFactor,
                              bool zeroLag)
{
  if (signal.size() < 12 || sampleRateHz <= 0.0 || notchFreqHz <= 0.0 || notchFreqHz >= sampleRateHz * 0.5)
    return signal;

  // RBJ Audio EQ Cookbook 2nd-order notch biquad
  const double w0 = 2.0 * M_PI * notchFreqHz / sampleRateHz;
  const double alpha = std::sin(w0) / (2.0 * std::max(1.0, qFactor));
  const double a0 = 1.0 + alpha;

  Eigen::Matrix<double, Eigen::Dynamic, 1> b(3), a(3);
  b(0) = 1.0 / a0;
  b(1) = (-2.0 * std::cos(w0)) / a0;
  b(2) = 1.0 / a0;
  a(0) = 1.0;
  a(1) = (-2.0 * std::cos(w0)) / a0;
  a(2) = (1.0 - alpha) / a0;

  if (zeroLag && signal.size() > 9)
    return btkEigen::filtfilt(b, a, signal);
  return btkEigen::filter(b, a, signal);
}

Eigen::VectorXd rectify1D(const Eigen::VectorXd& signal)
{
  return signal.cwise().abs();
}

Eigen::VectorXd movingRMS1D(const Eigen::VectorXd& signal, int windowSamples)
{
  const int n = signal.size();
  if (n == 0)
    return signal;
  int w = std::max(1, windowSamples);
  if (w % 2 == 0)
    ++w;
  const int half = w / 2;

  std::vector<double> prefixSq(n + 1, 0.0);
  for (int i = 0; i < n; ++i)
  {
    double v = signal(i);
    prefixSq[i + 1] = prefixSq[i] + v * v;
  }

  Eigen::VectorXd out(n);
  for (int i = 0; i < n; ++i)
  {
    int l = std::max(0, i - half);
    int r = std::min(n - 1, i + half);
    double meanSq = (prefixSq[r + 1] - prefixSq[l]) / static_cast<double>(r - l + 1);
    out(i) = std::sqrt(std::max(0.0, meanSq));
  }
  return out;
}

Eigen::VectorXd movingAverage1D(const Eigen::VectorXd& signal, int windowSamples)
{
  const int n = signal.size();
  if (n == 0)
    return signal;
  int w = std::max(1, windowSamples);
  if (w % 2 == 0)
    ++w;
  const int half = w / 2;

  std::vector<double> prefix(n + 1, 0.0);
  for (int i = 0; i < n; ++i)
    prefix[i + 1] = prefix[i] + signal(i);

  Eigen::VectorXd out(n);
  for (int i = 0; i < n; ++i)
  {
    int l = std::max(0, i - half);
    int r = std::min(n - 1, i + half);
    out(i) = (prefix[r + 1] - prefix[l]) / static_cast<double>(r - l + 1);
  }
  return out;
}

Eigen::VectorXd normalizePercentMVC(const Eigen::VectorXd& signal, double mvcPeakValue)
{
  if (signal.size() == 0 || mvcPeakValue <= 1e-12)
    return signal;
  return signal * (100.0 / mvcPeakValue);
}

Eigen::VectorXd runEmgEnvelopePipeline(const Eigen::VectorXd& rawSignal,
                                       double sampleRateHz,
                                       double notchFreqHz,
                                       double bpLowHz,
                                       double bpHighHz,
                                       double envCutoffHz,
                                       bool useRmsEnvelope,
                                       int rmsWindowMs)
{
  if (rawSignal.size() < 16 || sampleRateHz <= 0.0)
    return rawSignal;

  // 1. Remove DC offset
  Eigen::VectorXd x = rawSignal.cwise() - (rawSignal.sum() / static_cast<double>(rawSignal.size()));

  // 2. Optional 50/60 Hz Notch filter (only if within Nyquist)
  if (notchFreqHz > 0.0 && notchFreqHz < sampleRateHz * 0.49)
    x = notchFilter1D(x, sampleRateHz, notchFreqHz, 30.0, true);

  // 3. Band-pass (clamped safely below Nyquist)
  double maxHigh = sampleRateHz * 0.45;
  if (bpLowHz > 0.0 && bpLowHz < maxHigh)
  {
    double effHigh = std::min(bpHighHz, maxHigh);
    if (effHigh > bpLowHz + 5.0)
      x = butterworth1D(x, sampleRateHz, FilterType::BandPass, bpLowHz, effHigh, 4, true);
    else
      x = butterworth1D(x, sampleRateHz, FilterType::HighPass, bpLowHz, 0.0, 4, true);
  }

  // 4. Full-wave rectification
  x = rectify1D(x);

  // 5. Linear envelope (Low-Pass or Moving RMS)
  if (useRmsEnvelope)
  {
    int winSamples = std::max(3, static_cast<int>(std::round(sampleRateHz * rmsWindowMs / 1000.0)));
    return movingRMS1D(x, winSamples);
  }
  else
  {
    double effEnv = std::clamp(envCutoffHz, 1.0, sampleRateHz * 0.4);
    return butterworth1D(x, sampleRateHz, FilterType::LowPass, effEnv, 0.0, 4, true);
  }
}

SpectralMetrics computeSpectralMetrics(const Eigen::VectorXd& signal, double sampleRateHz)
{
  SpectralMetrics m;
  const int n = signal.size();
  if (n < 4 || sampleRateHz <= 0.0)
    return m;

  double sumSq = 0.0;
  double sumAbs = 0.0;
  double maxAbs = 0.0;
  double mean = signal.sum() / static_cast<double>(n);
  for (int i = 0; i < n; ++i)
  {
    double v = signal(i);
    sumSq += v * v;
    double av = std::abs(v);
    sumAbs += av;
    if (av > maxAbs)
      maxAbs = av;
  }
  m.rms = std::sqrt(sumSq / static_cast<double>(n));
  m.iemg = sumAbs / sampleRateHz; // integral of |EMG| dt in V*s (or unit*s)
  m.peakAbs = maxAbs;

  // Next power of 2 for FFT of DC-removed Hann-windowed signal
  size_t nfft = 1;
  while (nfft < static_cast<size_t>(n))
    nfft <<= 1;

  std::vector<std::complex<double>> buf(nfft, std::complex<double>(0.0, 0.0));
  double winNorm = 0.0;
  for (int i = 0; i < n; ++i)
  {
    double w = 0.5 * (1.0 - std::cos(2.0 * M_PI * i / std::max(1, n - 1)));
    buf[i] = std::complex<double>((signal(i) - mean) * w, 0.0);
    winNorm += w * w;
  }
  if (winNorm <= 0.0)
    winNorm = 1.0;

  fftInPlace(buf);

  const size_t nBins = nfft / 2 + 1;
  m.frequenciesHz.resize(nBins);
  m.psd.resize(nBins);
  double df = sampleRateHz / static_cast<double>(nfft);
  double totalP = 0.0;
  double weightedF = 0.0;

  for (size_t k = 0; k < nBins; ++k)
  {
    double mag2 = std::norm(buf[k]);
    double scale = (k == 0 || k == nfft / 2) ? 1.0 : 2.0;
    double p = (scale * mag2) / (sampleRateHz * winNorm);
    double f = static_cast<double>(k) * df;
    m.frequenciesHz[k] = f;
    m.psd[k] = p;
    totalP += p;
    weightedF += f * p;
  }

  m.totalPower = totalP * df;
  if (totalP > 1e-18)
  {
    m.meanFreqHz = weightedF / totalP;
    double halfTarget = totalP * 0.5;
    double cum = 0.0;
    for (size_t k = 0; k < nBins; ++k)
    {
      double prev = cum;
      cum += m.psd[k];
      if (cum >= halfTarget)
      {
        double frac = (m.psd[k] > 1e-18) ? (halfTarget - prev) / m.psd[k] : 0.0;
        double f0 = (k > 0) ? m.frequenciesHz[k - 1] : 0.0;
        m.medianFreqHz = f0 + frac * df;
        break;
      }
    }
  }
  return m;
}

std::vector<EmgBurst> detectEmgBursts(const Eigen::VectorXd& signal,
                                      double sampleRateHz,
                                      double restStartSec,
                                      double restEndSec,
                                      double thresholdSD,
                                      double minBurstMs,
                                      double minSilenceMs,
                                      bool useTKEO)
{
  std::vector<EmgBurst> bursts;
  const int n = signal.size();
  if (n < 10 || sampleRateHz <= 0.0)
    return bursts;

  Eigen::VectorXd energy(n);
  if (useTKEO)
  {
    energy(0) = std::abs(signal(0) * signal(0));
    for (int i = 1; i < n - 1; ++i)
      energy(i) = std::abs(signal(i) * signal(i) - signal(i - 1) * signal(i + 1));
    energy(n - 1) = std::abs(signal(n - 1) * signal(n - 1));
    int win = std::max(3, static_cast<int>(std::round(sampleRateHz * 0.015)));
    energy = movingAverage1D(energy, win);
  }
  else
  {
    int win = std::max(3, static_cast<int>(std::round(sampleRateHz * 0.025)));
    energy = movingRMS1D(signal, win);
  }

  int r0 = std::clamp(static_cast<int>(std::round(restStartSec * sampleRateHz)), 0, n - 1);
  int r1 = std::clamp(static_cast<int>(std::round(restEndSec * sampleRateHz)), r0, n - 1);
  if (r1 <= r0 + 5)
  {
    // Auto-select quietest 10% window if user didn't give a valid baseline range
    int w = std::max(10, n / 10);
    double bestMean = 1e30;
    for (int i = 0; i + w <= n; i += std::max(1, w / 4))
    {
      double s = 0.0;
      for (int k = i; k < i + w; ++k)
        s += energy(k);
      if (s / w < bestMean)
      {
        bestMean = s / w;
        r0 = i;
        r1 = i + w - 1;
      }
    }
  }

  double sum = 0.0;
  for (int i = r0; i <= r1; ++i)
    sum += energy(i);
  double mean = sum / static_cast<double>(r1 - r0 + 1);
  double var = 0.0;
  for (int i = r0; i <= r1; ++i)
  {
    double d = energy(i) - mean;
    var += d * d;
  }
  double sd = std::sqrt(var / static_cast<double>(std::max(1, r1 - r0)));
  double thresh = mean + thresholdSD * sd;

  std::vector<bool> active(n, false);
  for (int i = 0; i < n; ++i)
    active[i] = (energy(i) > thresh);

  // Close brief silence gaps shorter than minSilenceMs
  int minSilenceSamples = std::max(0, static_cast<int>(std::round(sampleRateHz * minSilenceMs / 1000.0)));
  if (minSilenceSamples > 0)
  {
    int i = 0;
    while (i < n)
    {
      if (active[i])
      {
        int j = i + 1;
        while (j < n && active[j])
          ++j;
        int k = j;
        while (k < n && !active[k])
          ++k;
        if (k < n && (k - j) < minSilenceSamples)
        {
          for (int f = j; f < k; ++f)
            active[f] = true;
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
  }

  int minBurstSamples = std::max(1, static_cast<int>(std::round(sampleRateHz * minBurstMs / 1000.0)));
  int i = 0;
  while (i < n)
  {
    if (!active[i])
    {
      ++i;
      continue;
    }
    int start = i;
    while (i < n && active[i])
      ++i;
    int end = i - 1;
    if ((end - start + 1) >= minBurstSamples)
    {
      EmgBurst b;
      b.startSample = start;
      b.endSample = end;
      b.startSec = static_cast<double>(start) / sampleRateHz;
      b.endSec = static_cast<double>(end) / sampleRateHz;
      double pk = 0.0, s2 = 0.0;
      for (int k = start; k <= end; ++k)
      {
        double av = std::abs(signal(k));
        if (av > pk) pk = av;
        s2 += signal(k) * signal(k);
      }
      b.peakAbs = pk;
      b.rms = std::sqrt(s2 / static_cast<double>(end - start + 1));
      bursts.push_back(b);
    }
  }
  return bursts;
}

TrajectoryMatrix butterworthTrajectory(const TrajectoryMatrix& coords,
                                       const ResidualVector& residuals,
                                       double sampleRateHz,
                                       double cutoffHz,
                                       int order,
                                       bool zeroLag)
{
  TrajectoryMatrix out = coords;
  auto spans = findValidSpans(coords, residuals);
  for (const auto& sp : spans)
  {
    const int len = sp.end - sp.start + 1;
    if (len < 16)
      continue;
    for (int col = 0; col < 3; ++col)
    {
      Eigen::VectorXd seg(len);
      for (int i = 0; i < len; ++i)
        seg(i) = coords(sp.start + i, col);
      Eigen::VectorXd filt = butterworth1D(seg, sampleRateHz, FilterType::LowPass, cutoffHz, 0.0, order, zeroLag);
      for (int i = 0; i < len; ++i)
        out(sp.start + i, col) = filt(i);
    }
  }
  return out;
}

TrajectoryMatrix savitzkyGolayTrajectory(const TrajectoryMatrix& coords,
                                         const ResidualVector& residuals,
                                         int windowSize,
                                         int polyOrder)
{
  TrajectoryMatrix out = coords;
  int w = std::max(5, windowSize);
  if (w % 2 == 0)
    ++w;
  int p = std::clamp(polyOrder, 2, std::min(5, w - 2));
  std::vector<double> weights = savitzkyGolayWeights(w, p);
  const int half = w / 2;

  auto spans = findValidSpans(coords, residuals);
  for (const auto& sp : spans)
  {
    const int len = sp.end - sp.start + 1;
    if (len < w)
      continue;
    for (int col = 0; col < 3; ++col)
    {
      for (int i = 0; i < len; ++i)
      {
        double acc = 0.0;
        for (int k = -half; k <= half; ++k)
        {
          // Reflect at span boundaries
          int idx = i + k;
          if (idx < 0)
            idx = -idx;
          if (idx >= len)
            idx = 2 * len - 2 - idx;
          idx = std::clamp(idx, 0, len - 1);
          acc += weights[k + half] * coords(sp.start + idx, col);
        }
        out(sp.start + i, col) = acc;
      }
    }
  }
  return out;
}

int despikeTrajectory(TrajectoryMatrix& coords,
                      ResidualVector& residuals,
                      double madThreshold,
                      int maxConsecutiveSpikeFrames)
{
  const int n = coords.rows();
  if (n < 5)
    return 0;
  if (residuals.size() != n)
    residuals = ResidualVector::Ones(n);

  std::vector<double> speeds;
  speeds.reserve(n);
  std::vector<double> frameStep(n, 0.0);
  for (int i = 1; i < n; ++i)
  {
    if (isSampleValid(coords, residuals, i) && isSampleValid(coords, residuals, i - 1))
    {
      double dx = coords(i, 0) - coords(i - 1, 0);
      double dy = coords(i, 1) - coords(i - 1, 1);
      double dz = coords(i, 2) - coords(i - 1, 2);
      double d = std::sqrt(dx * dx + dy * dy + dz * dz);
      frameStep[i] = d;
      speeds.push_back(d);
    }
  }
  if (speeds.size() < 5)
    return 0;

  auto medFn = [](std::vector<double>& v) {
    size_t mid = v.size() / 2;
    std::nth_element(v.begin(), v.begin() + mid, v.end());
    return v[mid];
  };
  std::vector<double> tmp = speeds;
  double med = medFn(tmp);
  std::vector<double> absDev(speeds.size());
  for (size_t i = 0; i < speeds.size(); ++i)
    absDev[i] = std::abs(speeds[i] - med);
  double mad = medFn(absDev);
  double limit = med + madThreshold * std::max(mad * 1.4826, 1e-6);

  int removed = 0;
  for (int i = 1; i < n - 1; ++i)
  {
    if (!isSampleValid(coords, residuals, i))
      continue;
    // Check if frame i jumps far away from local median of valid neighbors [i-3..i+3]
    std::vector<double> nx, ny, nz;
    for (int k = std::max(0, i - 3); k <= std::min(n - 1, i + 3); ++k)
    {
      if (k != i && isSampleValid(coords, residuals, k))
      {
        nx.push_back(coords(k, 0));
        ny.push_back(coords(k, 1));
        nz.push_back(coords(k, 2));
      }
    }
    if (nx.size() < 3)
      continue;
    double mx = medFn(nx), my = medFn(ny), mz = medFn(nz);
    double dist = std::sqrt((coords(i, 0) - mx) * (coords(i, 0) - mx) +
                            (coords(i, 1) - my) * (coords(i, 1) - my) +
                            (coords(i, 2) - mz) * (coords(i, 2) - mz));
    if (dist > limit * static_cast<double>(std::max(1, maxConsecutiveSpikeFrames)))
    {
      residuals(i) = -1.0;
      coords(i, 0) = coords(i, 1) = coords(i, 2) = 0.0;
      ++removed;
    }
  }
  return removed;
}

} // namespace mokka::biomech
