#include "GapFilling.h"

#include <Eigen/LU>
#include <Eigen/SVD>
#include <algorithm>
#include <cmath>

namespace mokka::biomech
{

namespace
{

bool isFrameValid(const TrajectoryMatrix& coords, const ResidualVector& residuals, int idx)
{
  if (idx < 0 || idx >= coords.rows())
    return false;
  if (residuals.size() == coords.rows() && residuals(idx) < 0.0)
    return false;
  return std::isfinite(coords(idx, 0)) && std::isfinite(coords(idx, 1)) && std::isfinite(coords(idx, 2));
}

bool isDonorValid(const DonorTrajectory& d, int idx)
{
  if (!d.coords || !d.residuals)
    return false;
  return isFrameValid(*d.coords, *d.residuals, idx);
}

// Collect up to k valid frames immediately before gap.startIndex and after gap.endIndex
void collectBoundaryFrames(const TrajectoryMatrix& coords,
                           const ResidualVector& residuals,
                           const MarkerGap& gap,
                           int countBefore,
                           int countAfter,
                           std::vector<int>& outIndices)
{
  outIndices.clear();
  std::vector<int> before;
  for (int i = gap.startIndex - 1; i >= 0 && static_cast<int>(before.size()) < countBefore; --i)
  {
    if (isFrameValid(coords, residuals, i))
      before.push_back(i);
  }
  std::reverse(before.begin(), before.end());
  for (int idx : before)
    outIndices.push_back(idx);

  int n = coords.rows();
  int addedAfter = 0;
  for (int i = gap.endIndex + 1; i < n && addedAfter < countAfter; ++i)
  {
    if (isFrameValid(coords, residuals, i))
    {
      outIndices.push_back(i);
      ++addedAfter;
    }
  }
}

// Evaluate natural cubic spline through sorted knots (x_k, y_k)
double evalNaturalCubicSpline(const std::vector<double>& x, const std::vector<double>& y, double xq)
{
  const int m = static_cast<int>(x.size());
  if (m == 0) return 0.0;
  if (m == 1) return y[0];
  if (m == 2)
  {
    double t = (xq - x[0]) / std::max(1e-12, x[1] - x[0]);
    return y[0] + t * (y[1] - y[0]);
  }

  std::vector<double> h(m - 1);
  for (int i = 0; i < m - 1; ++i)
    h[i] = std::max(1e-12, x[i + 1] - x[i]);

  Eigen::MatrixXd A = Eigen::MatrixXd::Zero(m, m);
  Eigen::VectorXd rhs = Eigen::VectorXd::Zero(m);
  A(0, 0) = 1.0;
  A(m - 1, m - 1) = 1.0;
  for (int i = 1; i < m - 1; ++i)
  {
    A(i, i - 1) = h[i - 1];
    A(i, i) = 2.0 * (h[i - 1] + h[i]);
    A(i, i + 1) = h[i];
    rhs(i) = 3.0 * ((y[i + 1] - y[i]) / h[i] - (y[i] - y[i - 1]) / h[i - 1]);
  }
  Eigen::VectorXd c;
  A.lu().solve(rhs, &c);

  int seg = 0;
  for (int i = 0; i < m - 1; ++i)
  {
    if (xq >= x[i] && xq <= x[i + 1])
    {
      seg = i;
      break;
    }
    if (xq > x[i + 1])
      seg = i;
  }
  double dx = xq - x[seg];
  double bi = (y[seg + 1] - y[seg]) / h[seg] - h[seg] * (2.0 * c(seg) + c(seg + 1)) / 3.0;
  double di = (c(seg + 1) - c(seg)) / (3.0 * h[seg]);
  return y[seg] + bi * dx + c(seg) * dx * dx + di * dx * dx * dx;
}

// Fritsch-Carlson PCHIP interpolation (monotone, no cubic ringing/overshoot)
double evalPCHIP(const std::vector<double>& x, const std::vector<double>& y, double xq)
{
  const int m = static_cast<int>(x.size());
  if (m == 0) return 0.0;
  if (m == 1) return y[0];
  if (m == 2)
  {
    double t = (xq - x[0]) / std::max(1e-12, x[1] - x[0]);
    return y[0] + t * (y[1] - y[0]);
  }

  std::vector<double> h(m - 1), delta(m - 1);
  for (int i = 0; i < m - 1; ++i)
  {
    h[i] = std::max(1e-12, x[i + 1] - x[i]);
    delta[i] = (y[i + 1] - y[i]) / h[i];
  }

  std::vector<double> d(m, 0.0);
  for (int k = 1; k < m - 1; ++k)
  {
    if (delta[k - 1] * delta[k] > 0.0)
    {
      double w1 = 2.0 * h[k] + h[k - 1];
      double w2 = h[k] + 2.0 * h[k - 1];
      d[k] = (w1 + w2) / (w1 / delta[k - 1] + w2 / delta[k]);
    }
  }
  auto edgeSlope = [](double h0, double h1, double d0, double d1) {
    double s = ((2.0 * h0 + h1) * d0 - h0 * d1) / std::max(1e-12, h0 + h1);
    if (s * d0 <= 0.0)
      return 0.0;
    if ((d0 * d1 <= 0.0) && (std::abs(s) > std::abs(3.0 * d0)))
      return 3.0 * d0;
    return s;
  };
  d[0] = edgeSlope(h[0], h[1], delta[0], delta[1]);
  d[m - 1] = edgeSlope(h[m - 2], h[m - 3], delta[m - 2], delta[m - 3]);

  int seg = 0;
  for (int i = 0; i < m - 1; ++i)
  {
    if (xq >= x[i] && xq <= x[i + 1])
    {
      seg = i;
      break;
    }
    if (xq > x[i + 1])
      seg = i;
  }

  double t = (xq - x[seg]) / h[seg];
  double t2 = t * t;
  double t3 = t2 * t;
  double h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
  double h10 = t3 - 2.0 * t2 + t;
  double h01 = -2.0 * t3 + 3.0 * t2;
  double h11 = t3 - t2;
  return h00 * y[seg] + h10 * h[seg] * d[seg] + h01 * y[seg + 1] + h11 * h[seg] * d[seg + 1];
}

// Compute optimal proper rigid transform (R, T) mapping ptsRef -> ptsTarget via Kabsch SVD
bool computeRigidTransformKabsch(const std::vector<Eigen::Vector3d>& ptsRef,
                                 const std::vector<Eigen::Vector3d>& ptsTarget,
                                 Eigen::Matrix3d& R,
                                 Eigen::Vector3d& T)
{
  const int k = static_cast<int>(ptsRef.size());
  if (k < 3 || static_cast<int>(ptsTarget.size()) != k)
    return false;

  Eigen::Vector3d cRef = Eigen::Vector3d::Zero();
  Eigen::Vector3d cTgt = Eigen::Vector3d::Zero();
  for (int i = 0; i < k; ++i)
  {
    cRef += ptsRef[i];
    cTgt += ptsTarget[i];
  }
  cRef /= static_cast<double>(k);
  cTgt /= static_cast<double>(k);

  Eigen::Matrix3d H = Eigen::Matrix3d::Zero();
  for (int i = 0; i < k; ++i)
  {
    Eigen::Vector3d p = ptsRef[i] - cRef;
    Eigen::Vector3d q = ptsTarget[i] - cTgt;
    H += p * q.transpose();
  }

  Eigen::SVD<Eigen::Matrix3d> svd(H);
  Eigen::Matrix3d U = svd.matrixU();
  Eigen::Matrix3d V = svd.matrixV();
  R = V * U.transpose();
  if (R.determinant() < 0.0)
  {
    V.col(2) *= -1.0;
    R = V * U.transpose();
  }
  T = cTgt - R * cRef;
  return true;
}

} // namespace

std::vector<MarkerGap> scanMarkerGaps(const TrajectoryMatrix& coords, const ResidualVector& residuals)
{
  std::vector<MarkerGap> gaps;
  const int n = coords.rows();
  int i = 0;
  while (i < n)
  {
    if (isFrameValid(coords, residuals, i))
    {
      ++i;
      continue;
    }
    int start = i;
    while (i < n && !isFrameValid(coords, residuals, i))
      ++i;
    gaps.push_back({start, i - 1});
  }
  return gaps;
}

bool fillSingleGapLinear(TrajectoryMatrix& coords, ResidualVector& residuals, const MarkerGap& gap)
{
  const int n = coords.rows();
  if (gap.startIndex <= 0 || gap.endIndex >= n - 1)
    return false;
  int left = gap.startIndex - 1;
  int right = gap.endIndex + 1;
  if (!isFrameValid(coords, residuals, left) || !isFrameValid(coords, residuals, right))
    return false;

  if (residuals.size() != n)
    residuals = ResidualVector::Ones(n);

  double span = static_cast<double>(right - left);
  for (int i = gap.startIndex; i <= gap.endIndex; ++i)
  {
    double t = static_cast<double>(i - left) / span;
    for (int c = 0; c < 3; ++c)
      coords(i, c) = coords(left, c) + t * (coords(right, c) - coords(left, c));
    residuals(i) = 0.0;
  }
  return true;
}

bool fillSingleGapCubicSpline(TrajectoryMatrix& coords, ResidualVector& residuals, const MarkerGap& gap)
{
  const int n = coords.rows();
  if (gap.startIndex <= 0 || gap.endIndex >= n - 1)
    return false;

  std::vector<int> knots;
  collectBoundaryFrames(coords, residuals, gap, 4, 4, knots);
  if (knots.size() < 2)
    return false;
  if (knots.front() > gap.startIndex || knots.back() < gap.endIndex)
    return false;

  if (residuals.size() != n)
    residuals = ResidualVector::Ones(n);

  std::vector<double> x(knots.size());
  for (size_t i = 0; i < knots.size(); ++i)
    x[i] = static_cast<double>(knots[i]);

  for (int c = 0; c < 3; ++c)
  {
    std::vector<double> y(knots.size());
    for (size_t i = 0; i < knots.size(); ++i)
      y[i] = coords(knots[i], c);
    for (int f = gap.startIndex; f <= gap.endIndex; ++f)
      coords(f, c) = evalNaturalCubicSpline(x, y, static_cast<double>(f));
  }
  for (int f = gap.startIndex; f <= gap.endIndex; ++f)
    residuals(f) = 0.0;
  return true;
}

bool fillSingleGapPCHIP(TrajectoryMatrix& coords, ResidualVector& residuals, const MarkerGap& gap)
{
  const int n = coords.rows();
  if (gap.startIndex <= 0 || gap.endIndex >= n - 1)
    return false;

  std::vector<int> knots;
  collectBoundaryFrames(coords, residuals, gap, 4, 4, knots);
  if (knots.size() < 2)
    return false;
  if (knots.front() > gap.startIndex || knots.back() < gap.endIndex)
    return false;

  if (residuals.size() != n)
    residuals = ResidualVector::Ones(n);

  std::vector<double> x(knots.size());
  for (size_t i = 0; i < knots.size(); ++i)
    x[i] = static_cast<double>(knots[i]);

  for (int c = 0; c < 3; ++c)
  {
    std::vector<double> y(knots.size());
    for (size_t i = 0; i < knots.size(); ++i)
      y[i] = coords(knots[i], c);
    for (int f = gap.startIndex; f <= gap.endIndex; ++f)
      coords(f, c) = evalPCHIP(x, y, static_cast<double>(f));
  }
  for (int f = gap.startIndex; f <= gap.endIndex; ++f)
    residuals(f) = 0.0;
  return true;
}

bool fillSingleGapPattern(TrajectoryMatrix& coords,
                          ResidualVector& residuals,
                          const MarkerGap& gap,
                          const DonorTrajectory& donor)
{
  const int n = coords.rows();
  if (!donor.coords || donor.coords->rows() != n)
    return false;

  // Verify donor is valid across the whole gap
  for (int f = gap.startIndex; f <= gap.endIndex; ++f)
  {
    if (!isDonorValid(donor, f))
      return false;
  }

  int leftRef = -1;
  for (int i = gap.startIndex - 1; i >= 0; --i)
  {
    if (isFrameValid(coords, residuals, i) && isDonorValid(donor, i))
    {
      leftRef = i;
      break;
    }
  }
  int rightRef = -1;
  for (int i = gap.endIndex + 1; i < n; ++i)
  {
    if (isFrameValid(coords, residuals, i) && isDonorValid(donor, i))
    {
      rightRef = i;
      break;
    }
  }

  if (leftRef < 0 && rightRef < 0)
    return false;
  if (residuals.size() != n)
    residuals = ResidualVector::Ones(n);

  Eigen::Vector3d offsetLeft = Eigen::Vector3d::Zero();
  Eigen::Vector3d offsetRight = Eigen::Vector3d::Zero();
  if (leftRef >= 0)
    offsetLeft = coords.row(leftRef).transpose() - donor.coords->row(leftRef).transpose();
  if (rightRef >= 0)
    offsetRight = coords.row(rightRef).transpose() - donor.coords->row(rightRef).transpose();

  for (int f = gap.startIndex; f <= gap.endIndex; ++f)
  {
    Eigen::Vector3d off;
    if (leftRef >= 0 && rightRef >= 0)
    {
      double t = static_cast<double>(f - leftRef) / static_cast<double>(rightRef - leftRef);
      off = (1.0 - t) * offsetLeft + t * offsetRight;
    }
    else if (leftRef >= 0)
    {
      off = offsetLeft;
    }
    else
    {
      off = offsetRight;
    }
    Eigen::Vector3d rec = donor.coords->row(f).transpose() + off;
    coords(f, 0) = rec(0);
    coords(f, 1) = rec(1);
    coords(f, 2) = rec(2);
    residuals(f) = 0.0;
  }
  return true;
}

bool fillSingleGapRigidBodySVD(TrajectoryMatrix& coords,
                               ResidualVector& residuals,
                               const MarkerGap& gap,
                               const std::vector<DonorTrajectory>& donors)
{
  const int n = coords.rows();
  if (donors.size() < 3)
    return false;

  // Find valid boundary frames leftRef and rightRef where target AND >= 3 common donors are valid
  int leftRef = -1;
  for (int i = gap.startIndex - 1; i >= 0; --i)
  {
    if (!isFrameValid(coords, residuals, i))
      continue;
    int validDonors = 0;
    for (const auto& d : donors)
      if (d.coords && d.coords->rows() == n && isDonorValid(d, i))
        ++validDonors;
    if (validDonors >= 3)
    {
      leftRef = i;
      break;
    }
  }

  int rightRef = -1;
  for (int i = gap.endIndex + 1; i < n; ++i)
  {
    if (!isFrameValid(coords, residuals, i))
      continue;
    int validDonors = 0;
    for (const auto& d : donors)
      if (d.coords && d.coords->rows() == n && isDonorValid(d, i))
        ++validDonors;
    if (validDonors >= 3)
    {
      rightRef = i;
      break;
    }
  }

  if (leftRef < 0 && rightRef < 0)
    return false;
  if (residuals.size() != n)
    residuals = ResidualVector::Ones(n);

  auto reconstructFromRef = [&](int refFrame, int frame, Eigen::Vector3d& outPos) -> bool {
    std::vector<Eigen::Vector3d> pRef, pCur;
    for (const auto& d : donors)
    {
      if (d.coords && d.coords->rows() == n && isDonorValid(d, refFrame) && isDonorValid(d, frame))
      {
        pRef.push_back(d.coords->row(refFrame).transpose());
        pCur.push_back(d.coords->row(frame).transpose());
      }
    }
    if (pRef.size() < 3)
      return false;
    Eigen::Matrix3d R;
    Eigen::Vector3d T;
    if (!computeRigidTransformKabsch(pRef, pCur, R, T))
      return false;
    Eigen::Vector3d targetRef = coords.row(refFrame).transpose();
    outPos = R * targetRef + T;
    return true;
  };

  for (int f = gap.startIndex; f <= gap.endIndex; ++f)
  {
    Eigen::Vector3d posL, posR;
    bool okL = (leftRef >= 0) && reconstructFromRef(leftRef, f, posL);
    bool okR = (rightRef >= 0) && reconstructFromRef(rightRef, f, posR);
    if (!okL && !okR)
      return false;

    Eigen::Vector3d pos;
    if (okL && okR)
    {
      double t = static_cast<double>(f - leftRef) / static_cast<double>(rightRef - leftRef);
      pos = (1.0 - t) * posL + t * posR;
    }
    else
    {
      pos = okL ? posL : posR;
    }
    coords(f, 0) = pos(0);
    coords(f, 1) = pos(1);
    coords(f, 2) = pos(2);
    residuals(f) = 0.0;
  }
  return true;
}

int fillAllMarkerGaps(TrajectoryMatrix& coords,
                      ResidualVector& residuals,
                      GapFillMethod method,
                      const std::vector<DonorTrajectory>& donors,
                      int maxGapLength)
{
  auto gaps = scanMarkerGaps(coords, residuals);
  int framesFilled = 0;

  for (const auto& gap : gaps)
  {
    if (maxGapLength > 0 && gap.length() > maxGapLength)
      continue;

    bool ok = false;
    switch (method)
    {
    case GapFillMethod::Linear:
      ok = fillSingleGapLinear(coords, residuals, gap);
      break;
    case GapFillMethod::CubicSpline:
      ok = fillSingleGapCubicSpline(coords, residuals, gap);
      break;
    case GapFillMethod::PCHIP:
      ok = fillSingleGapPCHIP(coords, residuals, gap);
      break;
    case GapFillMethod::PatternDonor:
      for (const auto& d : donors)
      {
        if (fillSingleGapPattern(coords, residuals, gap, d))
        {
          ok = true;
          break;
        }
      }
      break;
    case GapFillMethod::RigidBodySVD:
      ok = fillSingleGapRigidBodySVD(coords, residuals, gap, donors);
      break;
    case GapFillMethod::AutoSmart:
      if (gap.length() <= 10 && !gap.touchesStart() && gap.endIndex < coords.rows() - 1)
        ok = fillSingleGapPCHIP(coords, residuals, gap);
      if (!ok && donors.size() >= 3)
        ok = fillSingleGapRigidBodySVD(coords, residuals, gap, donors);
      if (!ok && !donors.empty())
      {
        for (const auto& d : donors)
        {
          if (fillSingleGapPattern(coords, residuals, gap, d))
          {
            ok = true;
            break;
          }
        }
      }
      if (!ok)
        ok = fillSingleGapPCHIP(coords, residuals, gap);
      break;
    }
    if (ok)
      framesFilled += gap.length();
  }
  return framesFilled;
}

} // namespace mokka::biomech
