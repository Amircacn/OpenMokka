#include "SignalProcessing.h"
#include "GapFilling.h"
#include "GaitAnalysis.h"
#include "MarkerSet.h"

#include <btkAcquisition.h>
#include <btkAcquisitionFileReader.h>
#include <btkAcquisitionFileWriter.h>
#include <btkEvent.h>
#include <btkPoint.h>
#include <btkAnalog.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <cassert>
#include <cmath>
#include <iostream>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

using namespace mokka::biomech;

int main(int argc, char** argv)
{
  QCoreApplication app(argc, argv);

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
            << events.size() << " gait events -> clean C3D round-trip OK)\n";
  return 0;
}
