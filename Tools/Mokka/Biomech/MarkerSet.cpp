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
  if (ext == "vsk" || ext == "vst" || ext == "mvc" || ext == "xml")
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
    {"Pelvis", "Pelvis", cPelvis, {"LASI","RASI","SACR"}, {{"LASI","RASI"},{"RASI","SACR"},{"SACR","LASI"}}, {}}
  };

  return {pigLower, pigFull, cast, hh};
}

} // namespace mokka::biomech
