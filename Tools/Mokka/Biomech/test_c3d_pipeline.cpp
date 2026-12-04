#include "SignalProcessing.h"
#include "GapFilling.h"
#include "GaitAnalysis.h"
#include "MarkerSet.h"

#include <btkAcquisition.h>
#include <btkAcquisitionFileReader.h>
#include <btkAcquisitionFileWriter.h>
#include <btkEvent.h>
#include <btkForcePlatformsExtractor.h>
#include <btkGroundReactionWrenchFilter.h>
#include <btkPoint.h>
#include <btkAnalog.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <cassert>
#include <cmath>
#include <iostream>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

using namespace mokka::biomech;

static void verifyAllPresetsAndCustomMarkerSet()
{
  auto presets = MarkerSetDefinition::builtinPresets();
  assert(presets.size() >= 7);
  bool hasIsbLower = false, hasIsbUpper = false, hasPig = false, hasOpenSim = false;
  for (const auto& p : presets)
  {
    if (p.name.contains("ISB Lower")) hasIsbLower = true;
    if (p.name.contains("ISB Upper")) hasIsbUpper = true;
    if (p.name.contains("Plug-in Gait")) hasPig = true;
    if (p.name.contains("OpenSim")) hasOpenSim = true;
  }
  assert(hasIsbLower && hasIsbUpper && hasPig && hasOpenSim);

  // Simulate user clicking "+ New Marker Set", typing marker names, linking, and saving .mset
  MarkerSetDefinition custom;
  custom.name = "UserLabCustom";
  custom.description = "Created in + New Marker Set test";
  MarkerSpec m1; m1.label = "C7_Test"; m1.segment = "Torso"; m1.color = QColor("#ff8ce182");
  MarkerSpec m2; m2.label = "LHEE_Test"; m2.segment = "Left"; m2.side = "Left"; m2.color = QColor("#ff46b9ff");
  custom.markers.append(m1);
  custom.markers.append(m2);
  custom.segments.append({"TestLink", "Custom", QColor("#ff38bdf8"), {"C7_Test", "LHEE_Test"}, {{"C7_Test", "LHEE_Test"}}, {}});

  QString msetPath = QDir::tempPath() + "/openmokka_custom_test.mset";
  QString err;
  assert(custom.saveToJsonFile(msetPath, &err));
  MarkerSetDefinition reloaded;
  assert(MarkerSetDefinition::loadFromFile(msetPath, reloaded, &err));
  assert(reloaded.name == "UserLabCustom");
  assert(reloaded.markers.size() == 2);
  assert(reloaded.segments.size() == 1);
  QFile::remove(msetPath);
  std::cout << "[PASS] verifyAllPresetsAndCustomMarkerSet (7 presets incl. ISB Lower/Upper, PiG, OpenSim, + New MarkerSet JSON)\n";
}

static void verifyRealRawC3DIfAvailable(const QString& gaitPath, const QString& emgPath)
{
  if (QFileInfo::exists(gaitPath))
  {
    auto reader = btk::AcquisitionFileReader::New();
    reader->SetFilename(gaitPath.toStdString());
    reader->Update();
    btk::Acquisition::Pointer acq = reader->GetOutput();
    double fs = acq->GetPointFrequency() > 0 ? acq->GetPointFrequency() : 100.0;
    int ff = acq->GetFirstFrame();
    int lf = acq->GetLastFrame();
    int nFrames = acq->GetPointFrameNumber();
    assert(acq->GetPointNumber() > 0 && nFrames > 20);

    // Pick first valid marker -> manually select 10 frames [f1..f2] -> Cut (residual=-1) -> Fill ONLY that single range!
    btk::Point::Pointer targetPt;
    for (auto it = acq->BeginPoint(); it != acq->EndPoint(); ++it)
    {
      if ((*it)->GetType() == btk::Point::Marker)
      {
        targetPt = *it;
        break;
      }
    }
    assert(targetPt);
    const auto& pv = targetPt->GetValues();
    const auto& pr = targetPt->GetResiduals();
    TrajectoryMatrix coords(pv.rows(), 3);
    ResidualVector res(pr.rows());
    for (int r = 0; r < pv.rows(); ++r)
    {
      coords(r, 0) = pv(r, 0); coords(r, 1) = pv(r, 1); coords(r, 2) = pv(r, 2);
      res(r) = pr(r);
    }

    int cutStart = std::min(nFrames - 15, nFrames / 3);
    int cutEnd = std::min(nFrames - 5, cutStart + 8);
    for (int f = cutStart; f <= cutEnd; ++f)
    {
      coords(f, 0) = coords(f, 1) = coords(f, 2) = 0.0;
      res(f) = -1.0;
    }
    auto gapsAfterCut = scanMarkerGaps(coords, res);
    bool foundManualCutGap = false;
    MarkerGap manualGap{cutStart, cutEnd};
    for (const auto& g : gapsAfterCut)
    {
      if (g.startIndex <= cutStart && g.endIndex >= cutEnd)
      {
        foundManualCutGap = true;
        manualGap = g;
        break;
      }
    }
    assert(foundManualCutGap);

    // Fill ONLY that selected gap using PCHIP
    if (manualGap.startIndex > 0 && manualGap.endIndex < nFrames - 1)
    {
      assert(fillSingleGapPCHIP(coords, res, manualGap));
      for (int f = cutStart; f <= cutEnd; ++f)
        assert(res(f) >= 0.0);
    }

    // Butterworth low-pass on trajectory
    coords = butterworthTrajectory(coords, res, fs, 6.0, 2, true);

    // Force plate + Balance COP metrics check
    auto fpExt = btk::ForcePlatformsExtractor::New();
    fpExt->SetInput(acq);
    auto grw = btk::GroundReactionWrenchFilter::New();
    grw->SetInput(fpExt->GetOutput());
    grw->Update();
    std::vector<ForcePlateInput> plates;
    for (int i = 0; i < grw->GetOutput()->GetItemNumber(); ++i)
    {
      auto w = grw->GetOutput()->GetItem(i);
      if (!w || !w->GetForce()) continue;
      ForcePlateInput fp;
      fp.plateIndex = i;
      fp.samplePerPointFrame = std::max(1, acq->GetNumberAnalogSamplePerFrame());
      fp.manualContext = "Auto";
      const auto& fv = w->GetForce()->GetValues();
      fp.force = TrajectoryMatrix::Zero(fv.rows(), 3);
      fp.position = TrajectoryMatrix::Zero(fv.rows(), 3);
      for (int r = 0; r < fv.rows(); ++r)
      {
        fp.force(r, 0) = fv(r, 0); fp.force(r, 1) = fv(r, 1); fp.force(r, 2) = fv(r, 2);
        if (w->GetPosition() && r < w->GetPosition()->GetValues().rows())
        {
          fp.position(r, 0) = w->GetPosition()->GetValues()(r, 0);
          fp.position(r, 1) = w->GetPosition()->GetValues()(r, 1);
          fp.position(r, 2) = w->GetPosition()->GetValues()(r, 2);
        }
      }
      plates.push_back(std::move(fp));
    }

    FootMarkerSetInput footIn;
    std::vector<DetectedGaitEvent> events;
    if (!plates.empty())
    {
      events = detectGaitEventsForcePlate(plates, footIn, ff, fs, ff, lf, 15.0, 80.0, 40.0, -1, 0.001);
      auto cop = computeForceBalanceMetrics(plates[0], fs, 15.0, -1, 0.001);
      assert(std::isfinite(cop.peakVerticalForceN));
    }

    // Write cleaned real C3D to temp and re-read
    QString outC3d = QDir::tempPath() + "/openmokka_real_gait_cleaned.c3d";
    QFile::remove(outC3d);
    auto writer = btk::AcquisitionFileWriter::New();
    writer->SetInput(acq);
    writer->SetFilename(outC3d.toStdString());
    writer->Update();
    auto reReader = btk::AcquisitionFileReader::New();
    reReader->SetFilename(outC3d.toStdString());
    reReader->Update();
    assert(reReader->GetOutput()->GetPointNumber() == acq->GetPointNumber());
    QFile::remove(outC3d);

    std::cout << "[PASS] Real Gait C3D (" << QFileInfo(gaitPath).fileName().toStdString()
              << ", pts=" << acq->GetPointNumber() << ", frames=" << nFrames
              << ", fp=" << plates.size()
              << ", fpSamples=" << (plates.empty() ? 0 : static_cast<int>(plates[0].force.rows()))
              << ", fpEvents=" << events.size() << ")\n";
  }

  if (QFileInfo::exists(emgPath))
  {
    auto reader = btk::AcquisitionFileReader::New();
    reader->SetFilename(emgPath.toStdString());
    reader->Update();
    btk::Acquisition::Pointer acq = reader->GetOutput();
    double aFs = acq->GetAnalogFrequency() > 0 ? acq->GetAnalogFrequency() : 1000.0;
    assert(acq->GetAnalogNumber() > 0);
    auto a0 = acq->GetAnalog(0);
    const auto& av = a0->GetValues();
    Eigen::VectorXd sig(av.rows());
    for (int r = 0; r < av.rows(); ++r) sig(r) = av(r);

    auto env = runEmgEnvelopePipeline(sig, aFs, 50.0, 20.0, std::min(450.0, aFs * 0.45), 6.0, false, 50);
    assert(env.size() == sig.size());
    auto spec = computeSpectralMetrics(sig, aFs);
    assert(std::isfinite(spec.medianFreqHz) && std::isfinite(spec.rms));
    auto bursts = detectEmgBursts(sig, aFs, 0.0, 0.0, 3.0, 25.0, 25.0, true);
    std::cout << "[PASS] Real EMG C3D (" << QFileInfo(emgPath).fileName().toStdString()
              << ", analogs=" << acq->GetAnalogNumber()
              << ", MDF=" << spec.medianFreqHz << " Hz, bursts=" << bursts.size() << ")\n";
  }
}

int main(int argc, char** argv)
{
  QCoreApplication app(argc, argv);

  verifyAllPresetsAndCustomMarkerSet();

  const int nPointFrames = 400; // 4.0s at 100 Hz
  const double pointFreq = 100.0;
  const int analogPerPoint = 10; // 1000 Hz analog/EMG
  const int nAnalogFrames = nPointFrames * analogPerPoint;
  const double analogFreq = pointFreq * analogPerPoint;

  btk::Acquisition::Pointer raw = btk::Acquisition::New();
  raw->Init(0, nPointFrames, 0, analogPerPoint);
  raw->SetFirstFrame(1);
  raw->SetPointFrequency(pointFreq);
  raw->SetPointUnit(btk::Point::Marker, "mm");

  auto addMarker = [&](const std::string& label, double phase, bool withGap) {
    auto pt = btk::Point::New(label, nPointFrames, btk::Point::Marker);
    for (int f = 0; f < nPointFrames; ++f)
    {
      double t = f / pointFreq;
      double x = 1100.0 * t + 220.0 * std::sin(2.0 * M_PI * 1.0 * t + phase);
      double y = 120.0;
      double z = 80.0 + 40.0 * (1.0 - std::cos(2.0 * M_PI * 1.0 * t + phase));
      if (withGap && f >= 120 && f <= 130)
        pt->SetDataSlice(f, 0.0, 0.0, 0.0, -1.0);
      else if (withGap && f == 250)
        pt->SetDataSlice(f, x, y, z + 350.0, 1.0);
      else
        pt->SetDataSlice(f, x, y, z, 1.0);
    }
    raw->AppendPoint(pt);
  };

  addMarker("LHEE", 0.0, true);
  addMarker("LTOE", -0.25, false);
  addMarker("RHEE", M_PI, false);
  addMarker("RTOE", M_PI - 0.25, false);
  auto sacrum = btk::Point::New("SACR", nPointFrames, btk::Point::Marker);
  for (int f = 0; f < nPointFrames; ++f)
  {
    double t = f / pointFreq;
    sacrum->SetDataSlice(f, 1100.0 * t, 0.0, 950.0, 1.0);
  }
  raw->AppendPoint(sacrum);

  auto emg = btk::Analog::New("EMG_LTA", nAnalogFrames);
  emg->SetUnit("V");
  for (int i = 0; i < nAnalogFrames; ++i)
  {
    double t = i / analogFreq;
    double hum = 0.4 * std::sin(2.0 * M_PI * 50.0 * t);
    double act = (i >= 1000 && i <= 1800) ? 1.2 * std::sin(2.0 * M_PI * 95.0 * t) : 0.02 * std::sin(2.0 * M_PI * 120.0 * t);
    emg->GetValues()(i) = 0.5 + hum + act;
  }
  raw->AppendAnalog(emg);

  QString rawPath = QDir::tempPath() + "/mokkapro_raw_test.c3d";
  QString cleanPath = QDir::tempPath() + "/mokkapro_clean_test.c3d";
  QFile::remove(rawPath);
  QFile::remove(cleanPath);

  {
    auto writer = btk::AcquisitionFileWriter::New();
    writer->SetInput(raw);
    writer->SetFilename(rawPath.toStdString());
    writer->Update();
  }

  btk::Acquisition::Pointer loaded;
  {
    auto reader = btk::AcquisitionFileReader::New();
    reader->SetFilename(rawPath.toStdString());
    reader->Update();
    loaded = reader->GetOutput();
  }
  assert(loaded->GetPointNumber() == 5);
  assert(loaded->GetAnalogNumber() == 1);

  TrajectoryMatrix lhCoords, ltCoords, rhCoords, rtCoords, pvCoords;
  for (auto it = loaded->BeginPoint(); it != loaded->EndPoint(); ++it)
  {
    auto pt = *it;
    const auto& pv = pt->GetValues();
    const auto& pr = pt->GetResiduals();
    TrajectoryMatrix coords(pv.rows(), 3);
    ResidualVector res(pr.rows());
    for (int r = 0; r < pv.rows(); ++r)
    {
      coords(r, 0) = pv(r, 0); coords(r, 1) = pv(r, 1); coords(r, 2) = pv(r, 2);
      res(r) = pr(r);
    }
    if (pt->GetLabel() == "LHEE")
    {
      auto gapsBefore = scanMarkerGaps(coords, res);
      assert(gapsBefore.size() == 1);
      assert(gapsBefore[0].length() == 11);
    }

    std::vector<DonorTrajectory> noDonors;
    despikeTrajectory(coords, res, 4.0, 4);
    fillAllMarkerGaps(coords, res, GapFillMethod::AutoSmart, noDonors, 50);
    coords = butterworthTrajectory(coords, res, pointFreq, 6.0, 2, true);

    auto gapsAfter = scanMarkerGaps(coords, res);
    assert(gapsAfter.empty());

    for (int r = 0; r < pv.rows(); ++r)
      pt->SetDataSlice(r, coords(r, 0), coords(r, 1), coords(r, 2), res(r));

    if (pt->GetLabel() == "LHEE") lhCoords = coords;
    else if (pt->GetLabel() == "LTOE") ltCoords = coords;
    else if (pt->GetLabel() == "RHEE") rhCoords = coords;
    else if (pt->GetLabel() == "RTOE") rtCoords = coords;
    else if (pt->GetLabel() == "SACR") pvCoords = coords;
  }

  assert(lhCoords(250, 2) < 250.0);

  {
    auto srcA = loaded->GetAnalog(0);
    const auto& av = srcA->GetValues();
    Eigen::VectorXd sig(av.rows());
    for (int r = 0; r < av.rows(); ++r) sig(r) = av(r);
    Eigen::VectorXd env = runEmgEnvelopePipeline(sig, analogFreq, 50.0, 20.0, 450.0, 6.0, false, 50);
    assert(env(1400) > env(300) * 5.0);

    auto newA = btk::Analog::New("EMG_LTA_ENV", nAnalogFrames);
    newA->SetUnit("V");
    for (int r = 0; r < nAnalogFrames; ++r) newA->GetValues()(r) = env(r);
    loaded->AppendAnalog(newA);
  }

  FootMarkerSetInput footIn;
  footIn.leftHeel = &lhCoords;
  footIn.leftToe = &ltCoords;
  footIn.rightHeel = &rhCoords;
  footIn.rightToe = &rtCoords;
  footIn.pelvisCenter = &pvCoords;

  auto events = detectGaitEventsKinematic(
      footIn, loaded->GetFirstFrame(), pointFreq,
      loaded->GetFirstFrame(), loaded->GetLastFrame(),
      KinematicGaitMethod::ZeniExcursion);
  assert(events.size() >= 8);
  for (const auto& ev : events)
  {
    auto bev = btk::Event::New(ev.label, ev.timeSec, ev.context, btk::Event::Unknown, "", ev.description,
                               ev.iconId);
    bev->SetFrame(ev.frame);
    loaded->AppendEvent(bev);
  }

  // Test 0-100% cycle ensemble resampling
  Eigen::VectorXd lheeZ(lhCoords.rows());
  for (int r = 0; r < lhCoords.rows(); ++r) lheeZ(r) = lhCoords(r, 2);
  std::vector<std::pair<int, int>> cycles = {{20, 120}, {120, 220}, {220, 320}};
  auto ens = computeEnsemble101(lheeZ, cycles);
  assert(ens.mean.size() == 101 && ens.sd.size() == 101 && ens.cycleCount == 3);

  {
    auto writer = btk::AcquisitionFileWriter::New();
    writer->SetInput(loaded);
    writer->SetFilename(cleanPath.toStdString());
    writer->Update();
  }
  btk::Acquisition::Pointer verify;
  {
    auto reader = btk::AcquisitionFileReader::New();
    reader->SetFilename(cleanPath.toStdString());
    reader->Update();
    verify = reader->GetOutput();
  }
  assert(verify->GetPointNumber() == 5);
  assert(verify->GetAnalogNumber() == 2);
  assert(verify->GetEventNumber() == static_cast<int>(events.size()));
  for (auto it = verify->BeginPoint(); it != verify->EndPoint(); ++it)
  {
    for (int f = 0; f < (*it)->GetFrameNumber(); ++f)
      assert((*it)->GetResiduals()(f) >= 0.0);
  }

  QFile::remove(rawPath);
  QFile::remove(cleanPath);
  std::cout << "[PASS] MokkaC3DPipelineTests (raw C3D -> despike + gap fill + filter + EMG env + "
            << events.size() << " gait events + 101pt ensemble -> clean C3D round-trip OK)\n";

  // Also test real raw BTK sample C3Ds if present
  verifyRealRawC3DIfAvailable(
      "C:/Users/Amir/.gemini/antigravity/scratch/MokkaProject/BTK-0.2.1/BTK/Testing/Data/Input/C3DSamples/others/Gait.c3d",
      "C:/Users/Amir/.gemini/antigravity/scratch/MokkaProject/BTK-0.2.1/BTK/Testing/Data/Input/C3DSamples/others/1123x01EMG.c3d");

  return 0;
}
