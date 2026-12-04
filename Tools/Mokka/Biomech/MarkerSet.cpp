#include "MarkerSet.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QXmlStreamReader>

namespace mokka::biomech
{

QStringList MarkerSetDefinition::markerLabels() const
{
  QStringList res;
  for (const auto& m : markers)
    res.append(m.label);
  return res;
}

QStringList MarkerSetDefinition::markersInSegment(const QString& segmentName) const
{
  QStringList res;
  for (const auto& m : markers)
  {
    if (m.segment.compare(segmentName, Qt::CaseInsensitive) == 0)
      res.append(m.label);
  }
  return res;
}

bool MarkerSetDefinition::saveToJsonFile(const QString& path, QString* errorMsg) const
{
  QJsonObject root;
  root["format"] = "MokkaProMarkerSet";
  root["version"] = 1;
  root["name"] = name;
  root["description"] = description;

  QJsonArray mArr;
  for (const auto& m : markers)
  {
    QJsonObject o;
    o["label"] = m.label;
    o["description"] = m.description;
    o["segment"] = m.segment;
    o["side"] = m.side;
    o["isVirtual"] = m.isVirtual;
    o["color"] = m.color.name(QColor::HexArgb);
    o["radius"] = m.radius;
    mArr.append(o);
  }
  root["markers"] = mArr;

  QJsonArray sArr;
  for (const auto& s : segments)
  {
    QJsonObject o;
    o["label"] = s.label;
    o["description"] = s.description;
    o["color"] = s.color.name(QColor::HexArgb);
    o["markers"] = QJsonArray::fromStringList(s.markerLabels);
    QJsonArray lArr;
    for (const auto& lk : s.links)
      lArr.append(QJsonArray{lk.first, lk.second});
    o["links"] = lArr;
    QJsonArray fArr;
    for (const auto& fc : s.faces)
      fArr.append(QJsonArray{fc[0], fc[1], fc[2]});
    o["faces"] = fArr;
    sArr.append(o);
  }
  root["segments"] = sArr;

  QFile f(path);
  if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
  {
    if (errorMsg) *errorMsg = f.errorString();
    return false;
  }
  f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
  return true;
}

static bool loadFromVskOrMvcXml(const QString& path, MarkerSetDefinition& out, QString* errorMsg)
{
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly))
  {
    if (errorMsg) *errorMsg = f.errorString();
    return false;
  }
  out = MarkerSetDefinition();
  out.name = QFileInfo(path).completeBaseName();
  QXmlStreamReader xml(&f);
  QStringList seenMarkers;
  while (!xml.atEnd())
  {
    xml.readNext();
    if (xml.isStartElement())
    {
      const QString tag = xml.name().toString();
      if (tag == "Marker" || tag == "Target" || tag == "Point")
      {
        QString lbl = xml.attributes().value("NAME").toString();
        if (lbl.isEmpty()) lbl = xml.attributes().value("label").toString();
        if (lbl.isEmpty()) lbl = xml.attributes().value("name").toString();
        if (!lbl.isEmpty() && !seenMarkers.contains(lbl))
        {
          seenMarkers.append(lbl);
          MarkerSpec ms;
          ms.label = lbl;
          QString rStr = xml.attributes().value("RGB").toString();
          QString colorStr = xml.attributes().value("color").toString();
          if (!colorStr.isEmpty())
            ms.color = QColor(colorStr);
          else if (!rStr.isEmpty())
          {
            QStringList parts = rStr.split(' ', Qt::SkipEmptyParts);
            if (parts.size() >= 3)
              ms.color = QColor(parts[0].toInt(), parts[1].toInt(), parts[2].toInt());
          }
          if (lbl.startsWith("L", Qt::CaseInsensitive)) ms.side = "Left";
          else if (lbl.startsWith("R", Qt::CaseInsensitive)) ms.side = "Right";
          out.markers.append(ms);
        }
      }
      else if (tag == "Stick")
      {
        QString m1 = xml.attributes().value("MARKER1").toString();
        QString m2 = xml.attributes().value("MARKER2").toString();
        if (!m1.isEmpty() && !m2.isEmpty())
        {
          if (out.segments.isEmpty())
          {
            SegmentSpec seg;
            seg.label = "Skeleton";
            out.segments.append(seg);
          }
          out.segments[0].links.append({m1, m2});
          if (!out.segments[0].markerLabels.contains(m1)) out.segments[0].markerLabels.append(m1);
          if (!out.segments[0].markerLabels.contains(m2)) out.segments[0].markerLabels.append(m2);
        }
      }
    }
  }
  if (xml.hasError())
  {
    if (errorMsg) *errorMsg = xml.errorString();
    return false;
  }
  return !out.markers.isEmpty() || !out.segments.isEmpty();
}

bool MarkerSetDefinition::loadFromFile(const QString& path, MarkerSetDefinition& out, QString* errorMsg)
{
  QString ext = QFileInfo(path).suffix().toLower();
  if (ext == "vsk" || ext == "vst" || ext == "mvc" || ext == "xml" || ext == "mars")
    return loadFromVskOrMvcXml(path, out, errorMsg);

  QFile f(path);
  if (!f.open(QIODevice::ReadOnly))
  {
    if (errorMsg) *errorMsg = f.errorString();
    return false;
  }
  QJsonParseError perr;
  QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &perr);
  if (perr.error != QJsonParseError::NoError || !doc.isObject())
  {
    if (errorMsg) *errorMsg = perr.errorString();
    return false;
  }
  QJsonObject root = doc.object();
  out = MarkerSetDefinition();
  out.name = root["name"].toString(QFileInfo(path).completeBaseName());
  out.description = root["description"].toString();

  for (const QJsonValue& v : root["markers"].toArray())
  {
    QJsonObject o = v.toObject();
    MarkerSpec m;
    m.label = o["label"].toString();
    if (m.label.isEmpty()) continue;
    m.description = o["description"].toString();
    m.segment = o["segment"].toString();
    m.side = o["side"].toString("Center");
    m.isVirtual = o["isVirtual"].toBool(false);
    m.color = QColor(o["color"].toString("#fff0f0f0"));
    m.radius = o["radius"].toDouble(6.0);
    out.markers.append(m);
  }
  for (const QJsonValue& v : root["segments"].toArray())
  {
    QJsonObject o = v.toObject();
    SegmentSpec s;
    s.label = o["label"].toString();
    if (s.label.isEmpty()) continue;
    s.description = o["description"].toString();
    s.color = QColor(o["color"].toString("#ff78b4f0"));
    for (const QJsonValue& mv : o["markers"].toArray())
      s.markerLabels.append(mv.toString());
    for (const QJsonValue& lv : o["links"].toArray())
    {
      QJsonArray pair = lv.toArray();
      if (pair.size() >= 2)
        s.links.append({pair[0].toString(), pair[1].toString()});
    }
    for (const QJsonValue& fv : o["faces"].toArray())
    {
      QJsonArray tri = fv.toArray();
      if (tri.size() >= 3)
        s.faces.append({tri[0].toString(), tri[1].toString(), tri[2].toString()});
    }
    out.segments.append(s);
  }
  return true;
}

static MarkerSpec mk(const QString& lbl, const QString& seg, const QString& side, const QColor& c)
{
  MarkerSpec m;
  m.label = lbl;
  m.segment = seg;
  m.side = side;
  m.color = c;
  m.radius = 6.0;
  return m;
}

QList<MarkerSetDefinition> MarkerSetDefinition::builtinPresets()
{
  const QColor cPelvis(230, 190, 50);
  const QColor cLeft(70, 185, 255);
  const QColor cRight(255, 105, 95);
  const QColor cTrunk(140, 225, 130);

  // 1. Plug-in Gait Lower Body (16 markers)
  MarkerSetDefinition pigLower;
  pigLower.name = "Plug-in Gait Lower Body (16)";
  pigLower.description = "Conventional Vicon Plug-in Gait Lower Body marker set with Pelvis, Thighs, Shanks, and Feet.";
  pigLower.markers = {
    mk("LASI", "Pelvis", "Left", cPelvis), mk("RASI", "Pelvis", "Right", cPelvis),
    mk("LPSI", "Pelvis", "Left", cPelvis), mk("RPSI", "Pelvis", "Right", cPelvis),
    mk("LTHI", "L_Thigh", "Left", cLeft), mk("LKNE", "L_Thigh", "Left", cLeft),
    mk("LTIB", "L_Shank", "Left", cLeft), mk("LANK", "L_Shank", "Left", cLeft),
    mk("LHEE", "L_Foot", "Left", cLeft), mk("LTOE", "L_Foot", "Left", cLeft),
    mk("RTHI", "R_Thigh", "Right", cRight), mk("RKNE", "R_Thigh", "Right", cRight),
    mk("RTIB", "R_Shank", "Right", cRight), mk("RANK", "R_Shank", "Right", cRight),
    mk("RHEE", "R_Foot", "Right", cRight), mk("RTOE", "R_Foot", "Right", cRight)
  };
  pigLower.segments = {
    {"Pelvis", "Pelvis segment", cPelvis, {"LASI","RASI","RPSI","LPSI"},
      {{"LASI","RASI"},{"RASI","RPSI"},{"RPSI","LPSI"},{"LPSI","LASI"}}, {}},
    {"L_Thigh", "Left thigh", cLeft, {"LASI","LTHI","LKNE"},
      {{"LASI","LTHI"},{"LTHI","LKNE"},{"LASI","LKNE"}}, {}},
    {"L_Shank", "Left shank", cLeft, {"LKNE","LTIB","LANK"},
      {{"LKNE","LTIB"},{"LTIB","LANK"},{"LKNE","LANK"}}, {}},
    {"L_Foot", "Left foot", cLeft, {"LANK","LHEE","LTOE"},
      {{"LANK","LHEE"},{"LHEE","LTOE"},{"LTOE","LANK"}}, {}},
    {"R_Thigh", "Right thigh", cRight, {"RASI","RTHI","RKNE"},
      {{"RASI","RTHI"},{"RTHI","RKNE"},{"RASI","RKNE"}}, {}},
    {"R_Shank", "Right shank", cRight, {"RKNE","RTIB","RANK"},
      {{"RKNE","RTIB"},{"RTIB","RANK"},{"RKNE","RANK"}}, {}},
    {"R_Foot", "Right foot", cRight, {"RANK","RHEE","RTOE"},
      {{"RANK","RHEE"},{"RHEE","RTOE"},{"RTOE","RANK"}}, {}}
  };

  // 2. Plug-in Gait Full Body (39 markers)
  MarkerSetDefinition pigFull = pigLower;
  pigFull.name = "Plug-in Gait Full Body (39)";
  pigFull.description = "Full-body Plug-in Gait marker set (Head, Torso, Upper Limbs, Pelvis, Lower Limbs).";
  pigFull.markers.append({
    mk("LFHD", "Head", "Left", cTrunk), mk("RFHD", "Head", "Right", cTrunk),
    mk("LBHD", "Head", "Left", cTrunk), mk("RBHD", "Head", "Right", cTrunk),
    mk("C7", "Torso", "Center", cTrunk), mk("T10", "Torso", "Center", cTrunk),
    mk("CLAV", "Torso", "Center", cTrunk), mk("STRN", "Torso", "Center", cTrunk),
    mk("RBAK", "Torso", "Right", cTrunk),
    mk("LSHO", "L_Arm", "Left", cLeft), mk("LUPA", "L_Arm", "Left", cLeft),
    mk("LELB", "L_Arm", "Left", cLeft), mk("LFRM", "L_Forearm", "Left", cLeft),
    mk("LWRA", "L_Forearm", "Left", cLeft), mk("LWRB", "L_Forearm", "Left", cLeft),
    mk("LFIN", "L_Hand", "Left", cLeft),
    mk("RSHO", "R_Arm", "Right", cRight), mk("RUPA", "R_Arm", "Right", cRight),
    mk("RELB", "R_Arm", "Right", cRight), mk("RFRM", "R_Forearm", "Right", cRight),
    mk("RWRA", "R_Forearm", "Right", cRight), mk("RWRB", "R_Forearm", "Right", cRight),
    mk("RFIN", "R_Hand", "Right", cRight)
  });
  pigFull.segments.append({
    {"Head", "Head", cTrunk, {"LFHD","RFHD","RBHD","LBHD"},
      {{"LFHD","RFHD"},{"RFHD","RBHD"},{"RBHD","LBHD"},{"LBHD","LFHD"}}, {}},
    {"Torso", "Torso", cTrunk, {"C7","T10","STRN","CLAV","LSHO","RSHO"},
      {{"C7","CLAV"},{"CLAV","STRN"},{"C7","T10"},{"LSHO","CLAV"},{"RSHO","CLAV"}}, {}},
    {"L_UpperLimb", "Left arm", cLeft, {"LSHO","LUPA","LELB","LFRM","LWRA","LWRB","LFIN"},
      {{"LSHO","LELB"},{"LELB","LWRA"},{"LELB","LWRB"},{"LWRA","LWRB"},{"LWRA","LFIN"}}, {}},
    {"R_UpperLimb", "Right arm", cRight, {"RSHO","RUPA","RELB","RFRM","RWRA","RWRB","RFIN"},
      {{"RSHO","RELB"},{"RELB","RWRA"},{"RELB","RWRB"},{"RWRA","RWRB"},{"RWRA","RFIN"}}, {}}
  });

  // 3. CAST / IOR Lower Body (clusters for Rigid-Body gap filling!)
  MarkerSetDefinition cast;
  cast.name = "CAST / IOR Lower Body (Clusters)";
  cast.description = "6DOF cluster-based marker set (Pelvis, Thigh/Shank 4-marker clusters, Foot) ideal for Rigid-Body SVD gap filling.";
  cast.markers = {
    mk("LASIS", "Pelvis", "Left", cPelvis), mk("RASIS", "Pelvis", "Right", cPelvis),
    mk("LPSIS", "Pelvis", "Left", cPelvis), mk("RPSIS", "Pelvis", "Right", cPelvis),
    mk("LTH1", "L_ThighCluster", "Left", cLeft), mk("LTH2", "L_ThighCluster", "Left", cLeft),
    mk("LTH3", "L_ThighCluster", "Left", cLeft), mk("LTH4", "L_ThighCluster", "Left", cLeft),
    mk("LSK1", "L_ShankCluster", "Left", cLeft), mk("LSK2", "L_ShankCluster", "Left", cLeft),
    mk("LSK3", "L_ShankCluster", "Left", cLeft), mk("LSK4", "L_ShankCluster", "Left", cLeft),
    mk("LCAL", "L_Foot", "Left", cLeft), mk("LFM1", "L_Foot", "Left", cLeft), mk("LVM5", "L_Foot", "Left", cLeft),
    mk("RTH1", "R_ThighCluster", "Right", cRight), mk("RTH2", "R_ThighCluster", "Right", cRight),
    mk("RTH3", "R_ThighCluster", "Right", cRight), mk("RTH4", "R_ThighCluster", "Right", cRight),
    mk("RSK1", "R_ShankCluster", "Right", cRight), mk("RSK2", "R_ShankCluster", "Right", cRight),
    mk("RSK3", "R_ShankCluster", "Right", cRight), mk("RSK4", "R_ShankCluster", "Right", cRight),
    mk("RCAL", "R_Foot", "Right", cRight), mk("RFM1", "R_Foot", "Right", cRight), mk("RVM5", "R_Foot", "Right", cRight)
  };
  cast.segments = {
    {"Pelvis", "Pelvis", cPelvis, {"LASIS","RASIS","RPSIS","LPSIS"},
      {{"LASIS","RASIS"},{"RASIS","RPSIS"},{"RPSIS","LPSIS"},{"LPSIS","LASIS"}}, {}},
    {"L_ThighCluster", "Left thigh cluster", cLeft, {"LTH1","LTH2","LTH3","LTH4"},
      {{"LTH1","LTH2"},{"LTH2","LTH3"},{"LTH3","LTH4"},{"LTH4","LTH1"}}, {}},
    {"L_ShankCluster", "Left shank cluster", cLeft, {"LSK1","LSK2","LSK3","LSK4"},
      {{"LSK1","LSK2"},{"LSK2","LSK3"},{"LSK3","LSK4"},{"LSK4","LSK1"}}, {}},
    {"R_ThighCluster", "Right thigh cluster", cRight, {"RTH1","RTH2","RTH3","RTH4"},
      {{"RTH1","RTH2"},{"RTH2","RTH3"},{"RTH3","RTH4"},{"RTH4","RTH1"}}, {}},
    {"R_ShankCluster", "Right shank cluster", cRight, {"RSK1","RSK2","RSK3","RSK4"},
      {{"RSK1","RSK2"},{"RSK2","RSK3"},{"RSK3","RSK4"},{"RSK4","RSK1"}}, {}}
  };

  // 4. Helen Hayes (15 markers)
  MarkerSetDefinition hh;
  hh.name = "Helen Hayes (15)";
  hh.description = "Classic Helen Hayes / Kadaba clinical gait marker set.";
  hh.markers = {
    mk("SACR", "Pelvis", "Center", cPelvis),
    mk("LASI", "Pelvis", "Left", cPelvis), mk("RASI", "Pelvis", "Right", cPelvis),
    mk("LTHI", "L_Thigh", "Left", cLeft), mk("LKNE", "L_Thigh", "Left", cLeft),
    mk("LTIB", "L_Shank", "Left", cLeft), mk("LANK", "L_Shank", "Left", cLeft),
    mk("LHEE", "L_Foot", "Left", cLeft), mk("LTOE", "L_Foot", "Left", cLeft),
    mk("RTHI", "R_Thigh", "Right", cRight), mk("RKNE", "R_Thigh", "Right", cRight),
    mk("RTIB", "R_Shank", "Right", cRight), mk("RANK", "R_Shank", "Right", cRight),
    mk("RHEE", "R_Foot", "Right", cRight), mk("RTOE", "R_Foot", "Right", cRight)
  };
  hh.segments = {
    {"Pelvis", "Pelvis", cPelvis, {"LASI","RASI","SACR"}, {{"LASI","RASI"},{"RASI","SACR"},{"SACR","LASI"}}, {}},
    {"L_Leg", "Left leg", cLeft, {"LASI","LKNE","LANK","LHEE","LTOE"}, {{"LASI","LKNE"},{"LKNE","LANK"},{"LANK","LHEE"},{"LHEE","LTOE"},{"LTOE","LANK"}}, {}},
    {"R_Leg", "Right leg", cRight, {"RASI","RKNE","RANK","RHEE","RTOE"}, {{"RASI","RKNE"},{"RKNE","RANK"},{"RANK","RHEE"},{"RHEE","RTOE"},{"RTOE","RANK"}}, {}}
  };

  // 5. ISB Lower Limb (Wu et al. 2002 Recommendation)
  MarkerSetDefinition isbLower;
  isbLower.name = "ISB Lower Limb (Wu et al. 2002)";
  isbLower.description = "International Society of Biomechanics standardized lower extremity landmarks (Pelvis, Femur, Tibia/Fibula, Calcaneus/Foot).";
  isbLower.markers = {
    mk("LASIS", "Pelvis", "Left", cPelvis), mk("RASIS", "Pelvis", "Right", cPelvis),
    mk("LPSIS", "Pelvis", "Left", cPelvis), mk("RPSIS", "Pelvis", "Right", cPelvis),
    mk("LGT", "L_Femur", "Left", cLeft), mk("LLE", "L_Femur", "Left", cLeft), mk("LME", "L_Femur", "Left", cLeft),
    mk("LHF", "L_Tibia", "Left", cLeft), mk("LTT", "L_Tibia", "Left", cLeft), mk("LLM", "L_Tibia", "Left", cLeft), mk("LMM", "L_Tibia", "Left", cLeft),
    mk("LCA", "L_Foot", "Left", cLeft), mk("LFM1", "L_Foot", "Left", cLeft), mk("LFM2", "L_Foot", "Left", cLeft), mk("LFM5", "L_Foot", "Left", cLeft),
    mk("RGT", "R_Femur", "Right", cRight), mk("RLE", "R_Femur", "Right", cRight), mk("RME", "R_Femur", "Right", cRight),
    mk("RHF", "R_Tibia", "Right", cRight), mk("RTT", "R_Tibia", "Right", cRight), mk("RLM", "R_Tibia", "Right", cRight), mk("RMM", "R_Tibia", "Right", cRight),
    mk("RCA", "R_Foot", "Right", cRight), mk("RFM1", "R_Foot", "Right", cRight), mk("RFM2", "R_Foot", "Right", cRight), mk("RFM5", "R_Foot", "Right", cRight)
  };
  isbLower.segments = {
    {"ISB_Pelvis", "Pelvis", cPelvis, {"LASIS","RASIS","RPSIS","LPSIS"},
      {{"LASIS","RASIS"},{"RASIS","RPSIS"},{"RPSIS","LPSIS"},{"LPSIS","LASIS"}}, {}},
    {"ISB_L_Femur", "Left Femur", cLeft, {"LGT","LLE","LME"},
      {{"LGT","LLE"},{"LGT","LME"},{"LLE","LME"}}, {}},
    {"ISB_L_Tibia", "Left Tibia/Fibula", cLeft, {"LHF","LTT","LLM","LMM"},
      {{"LHF","LTT"},{"LHF","LLM"},{"LTT","LMM"},{"LLM","LMM"}}, {}},
    {"ISB_L_Foot", "Left Calcaneus/Foot", cLeft, {"LCA","LFM1","LFM2","LFM5"},
      {{"LCA","LFM1"},{"LCA","LFM2"},{"LCA","LFM5"},{"LFM1","LFM5"}}, {}},
    {"ISB_R_Femur", "Right Femur", cRight, {"RGT","RLE","RME"},
      {{"RGT","RLE"},{"RGT","RME"},{"RLE","RME"}}, {}},
    {"ISB_R_Tibia", "Right Tibia/Fibula", cRight, {"RHF","RTT","RLM","RMM"},
      {{"RHF","RTT"},{"RHF","RLM"},{"RTT","RMM"},{"RLM","RMM"}}, {}},
    {"ISB_R_Foot", "Right Calcaneus/Foot", cRight, {"RCA","RFM1","RFM2","RFM5"},
      {{"RCA","RFM1"},{"RCA","RFM2"},{"RCA","RFM5"},{"RFM1","RFM5"}}, {}}
  };

  // 6. ISB Upper Limb (Wu et al. 2005 Recommendation)
  MarkerSetDefinition isbUpper;
  isbUpper.name = "ISB Upper Limb (Wu et al. 2005)";
  isbUpper.description = "ISB standardized thorax, clavicle, scapula, humerus, forearm & hand landmarks (Wu et al. 2005).";
  isbUpper.markers = {
    mk("C7", "Thorax", "Center", cTrunk), mk("T8", "Thorax", "Center", cTrunk),
    mk("IJ", "Thorax", "Center", cTrunk), mk("PX", "Thorax", "Center", cTrunk),
    mk("LSC", "L_Shoulder", "Left", cLeft), mk("LAC", "L_Shoulder", "Left", cLeft),
    mk("LAA", "L_Shoulder", "Left", cLeft), mk("LTS", "L_Shoulder", "Left", cLeft), mk("LAI", "L_Shoulder", "Left", cLeft),
    mk("LEL", "L_Humerus", "Left", cLeft), mk("LEM", "L_Humerus", "Left", cLeft),
    mk("LRS", "L_Forearm", "Left", cLeft), mk("LUS", "L_Forearm", "Left", cLeft),
    mk("LMCP2", "L_Hand", "Left", cLeft), mk("LMCP5", "L_Hand", "Left", cLeft),
    mk("RSC", "R_Shoulder", "Right", cRight), mk("RAC", "R_Shoulder", "Right", cRight),
    mk("RAA", "R_Shoulder", "Right", cRight), mk("RTS", "R_Shoulder", "Right", cRight), mk("RAI", "R_Shoulder", "Right", cRight),
    mk("REL", "R_Humerus", "Right", cRight), mk("REM", "R_Humerus", "Right", cRight),
    mk("RRS", "R_Forearm", "Right", cRight), mk("RUS", "R_Forearm", "Right", cRight),
    mk("RMCP2", "R_Hand", "Right", cRight), mk("RMCP5", "R_Hand", "Right", cRight)
  };
  isbUpper.segments = {
    {"ISB_Thorax", "Thorax", cTrunk, {"C7","T8","IJ","PX"},
      {{"C7","IJ"},{"IJ","PX"},{"PX","T8"},{"T8","C7"}}, {}},
    {"ISB_L_Scapula", "Left Scapula/Clavicle", cLeft, {"LSC","LAC","LAA","LTS","LAI"},
      {{"LSC","LAC"},{"LAC","LAA"},{"LAA","LTS"},{"LTS","LAI"},{"LAI","LAA"}}, {}},
    {"ISB_L_Arm", "Left Humerus & Forearm", cLeft, {"LAC","LEL","LEM","LRS","LUS","LMCP2","LMCP5"},
      {{"LAC","LEL"},{"LEL","LEM"},{"LEL","LRS"},{"LEM","LUS"},{"LRS","LUS"},{"LRS","LMCP2"},{"LUS","LMCP5"}}, {}},
    {"ISB_R_Scapula", "Right Scapula/Clavicle", cRight, {"RSC","RAC","RAA","RTS","RAI"},
      {{"RSC","RAC"},{"RAC","RAA"},{"RAA","RTS"},{"RTS","RAI"},{"RAI","RAA"}}, {}},
    {"ISB_R_Arm", "Right Humerus & Forearm", cRight, {"RAC","REL","REM","RRS","RUS","RMCP2","RMCP5"},
      {{"RAC","REL"},{"REL","REM"},{"REL","RRS"},{"REM","RUS"},{"RRS","RUS"},{"RRS","RMCP2"},{"RUS","RMCP5"}}, {}}
  };

  // 7. OpenSim Gait2392 / Rajagopal Lower Limb + Torso
  MarkerSetDefinition opensim;
  opensim.name = "OpenSim Gait2392 / Rajagopal";
  opensim.description = "OpenSim musculoskeletal simulation marker template (Torso, Pelvis, Thigh/Shank Clusters, Knee/Ankle/Foot).";
  opensim.markers = {
    mk("Sternum", "Torso", "Center", cTrunk), mk("C7", "Torso", "Center", cTrunk),
    mk("L_Acromium", "Torso", "Left", cLeft), mk("R_Acromium", "Torso", "Right", cRight),
    mk("L.ASIS", "Pelvis", "Left", cPelvis), mk("R.ASIS", "Pelvis", "Right", cPelvis),
    mk("L.PSIS", "Pelvis", "Left", cPelvis), mk("R.PSIS", "Pelvis", "Right", cPelvis),
    mk("L.Thigh.Upper", "L_Thigh", "Left", cLeft), mk("L.Thigh.Front", "L_Thigh", "Left", cLeft), mk("L.Thigh.Rear", "L_Thigh", "Left", cLeft),
    mk("L.Knee.Lat", "L_Thigh", "Left", cLeft), mk("L.Knee.Med", "L_Thigh", "Left", cLeft),
    mk("L.Shank.Upper", "L_Shank", "Left", cLeft), mk("L.Shank.Front", "L_Shank", "Left", cLeft), mk("L.Shank.Rear", "L_Shank", "Left", cLeft),
    mk("L.Ankle.Lat", "L_Shank", "Left", cLeft), mk("L.Ankle.Med", "L_Shank", "Left", cLeft),
    mk("L.Heel", "L_Foot", "Left", cLeft), mk("L.Toe.Tip", "L_Foot", "Left", cLeft), mk("L.MT5", "L_Foot", "Left", cLeft),
    mk("R.Thigh.Upper", "R_Thigh", "Right", cRight), mk("R.Thigh.Front", "R_Thigh", "Right", cRight), mk("R.Thigh.Rear", "R_Thigh", "Right", cRight),
    mk("R.Knee.Lat", "R_Thigh", "Right", cRight), mk("R.Knee.Med", "R_Thigh", "Right", cRight),
    mk("R.Shank.Upper", "R_Shank", "Right", cRight), mk("R.Shank.Front", "R_Shank", "Right", cRight), mk("R.Shank.Rear", "R_Shank", "Right", cRight),
    mk("R.Ankle.Lat", "R_Shank", "Right", cRight), mk("R.Ankle.Med", "R_Shank", "Right", cRight),
    mk("R.Heel", "R_Foot", "Right", cRight), mk("R.Toe.Tip", "R_Foot", "Right", cRight), mk("R.MT5", "R_Foot", "Right", cRight)
  };
  opensim.segments = {
    {"OS_Pelvis", "Pelvis", cPelvis, {"L.ASIS","R.ASIS","R.PSIS","L.PSIS"},
      {{"L.ASIS","R.ASIS"},{"R.ASIS","R.PSIS"},{"R.PSIS","L.PSIS"},{"L.PSIS","L.ASIS"}}, {}},
    {"OS_L_Leg", "Left Leg", cLeft, {"L.ASIS","L.Knee.Lat","L.Ankle.Lat","L.Heel","L.Toe.Tip"},
      {{"L.ASIS","L.Knee.Lat"},{"L.Knee.Lat","L.Ankle.Lat"},{"L.Ankle.Lat","L.Heel"},{"L.Heel","L.Toe.Tip"},{"L.Toe.Tip","L.Ankle.Lat"}}, {}},
    {"OS_R_Leg", "Right Leg", cRight, {"R.ASIS","R.Knee.Lat","R.Ankle.Lat","R.Heel","R.Toe.Tip"},
      {{"R.ASIS","R.Knee.Lat"},{"R.Knee.Lat","R.Ankle.Lat"},{"R.Ankle.Lat","R.Heel"},{"R.Heel","R.Toe.Tip"},{"R.Toe.Tip","R.Ankle.Lat"}}, {}}
  };

  return {pigLower, pigFull, isbLower, isbUpper, cast, hh, opensim};
}

} // namespace mokka::biomech
