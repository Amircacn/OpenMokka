#ifndef MokkaBiomech_MarkerSet_h
#define MokkaBiomech_MarkerSet_h

#include <QColor>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>
#include <array>

namespace mokka::biomech
{

struct MarkerSpec
{
  QString label;
  QString description;
  QString segment;
  QString side = "Center"; // Left, Right, Center
  bool isVirtual = false;
  QColor color = QColor(240, 240, 240);
  double radius = 6.0;
};

struct SegmentSpec
{
  QString label;
  QString description;
  QColor color = QColor(120, 180, 240);
  QStringList markerLabels;
  QList<QPair<QString, QString>> links;
  QList<std::array<QString, 3>> faces;
};

struct MarkerSetDefinition
{
  QString name;
  QString description;
  QList<MarkerSpec> markers;
  QList<SegmentSpec> segments;

  QStringList markerLabels() const;
  QStringList markersInSegment(const QString& segmentName) const;
  bool saveToJsonFile(const QString& path, QString* errorMsg = nullptr) const;
  static bool loadFromFile(const QString& path, MarkerSetDefinition& out, QString* errorMsg = nullptr);
  static QList<MarkerSetDefinition> builtinPresets();
};

} // namespace mokka::biomech

#endif // MokkaBiomech_MarkerSet_h
