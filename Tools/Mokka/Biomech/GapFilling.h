#ifndef MokkaBiomech_GapFilling_h
#define MokkaBiomech_GapFilling_h

#include "SignalProcessing.h"
#include <vector>

namespace mokka::biomech
{

struct MarkerGap
{
  int startIndex = 0; // 0-based frame index
  int endIndex = 0;   // inclusive 0-based frame index
  int length() const { return endIndex - startIndex + 1; }
  bool touchesStart() const { return startIndex == 0; }
};

enum class GapFillMethod
{
  Linear = 0,
  CubicSpline = 1,
  PCHIP = 2,
  PatternDonor = 3,
  RigidBodySVD = 4,
  AutoSmart = 5
};

struct DonorTrajectory
{
  const TrajectoryMatrix* coords = nullptr;
  const ResidualVector* residuals = nullptr;
};

std::vector<MarkerGap> scanMarkerGaps(const TrajectoryMatrix& coords, const ResidualVector& residuals);

// Fills a single gap [gap.startIndex .. gap.endIndex]. Returns true if filled.
bool fillSingleGapLinear(TrajectoryMatrix& coords, ResidualVector& residuals, const MarkerGap& gap);
bool fillSingleGapCubicSpline(TrajectoryMatrix& coords, ResidualVector& residuals, const MarkerGap& gap);
bool fillSingleGapPCHIP(TrajectoryMatrix& coords, ResidualVector& residuals, const MarkerGap& gap);
bool fillSingleGapPattern(TrajectoryMatrix& coords,
                          ResidualVector& residuals,
                          const MarkerGap& gap,
                          const DonorTrajectory& donor);
bool fillSingleGapRigidBodySVD(TrajectoryMatrix& coords,
                               ResidualVector& residuals,
                               const MarkerGap& gap,
                               const std::vector<DonorTrajectory>& donors);

// Fills all (or selected) gaps up to maxGapLength (-1 = unlimited). Returns number of frames filled.
int fillAllMarkerGaps(TrajectoryMatrix& coords,
                      ResidualVector& residuals,
                      GapFillMethod method,
                      const std::vector<DonorTrajectory>& donors = {},
                      int maxGapLength = -1);

} // namespace mokka::biomech

#endif // MokkaBiomech_GapFilling_h
