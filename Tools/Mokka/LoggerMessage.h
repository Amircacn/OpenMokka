#ifndef LoggerMessage_h
#define LoggerMessage_h

#define LOGGER_EXTERNAL_MESSAGE_ID "b5t5k5"

#include <QString>
#include <QtGlobal>
#include <QDebug>

enum MokkaLogLevel { MokkaLogInfo, MokkaLogWarn, MokkaLogErr };

inline void sengLogMessage(MokkaLogLevel level, const QString& msg)
{
  const QByteArray ba = msg.toLocal8Bit();
  switch (level)
  {
  case MokkaLogInfo:
    qDebug("%s%s", LOGGER_EXTERNAL_MESSAGE_ID, ba.constData());
    break;
  case MokkaLogWarn:
    qWarning("%s%s", LOGGER_EXTERNAL_MESSAGE_ID, ba.constData());
    break;
  case MokkaLogErr:
    qCritical("%s%s", LOGGER_EXTERNAL_MESSAGE_ID, ba.constData());
    break;
  }
}

inline void sengLogMessage(MokkaLogLevel level, const char* msg)
{
  switch (level)
  {
  case MokkaLogInfo:
    qDebug("%s%s", LOGGER_EXTERNAL_MESSAGE_ID, msg);
    break;
  case MokkaLogWarn:
    qWarning("%s%s", LOGGER_EXTERNAL_MESSAGE_ID, msg);
    break;
  case MokkaLogErr:
    qCritical("%s%s", LOGGER_EXTERNAL_MESSAGE_ID, msg);
    break;
  }
}

#define LOG_INFO(msg) \
  sengLogMessage(MokkaLogInfo, msg)

#define LOG_WARNING(msg) \
  sengLogMessage(MokkaLogWarn, msg)

#define LOG_ERROR(msg) \
  sengLogMessage(MokkaLogErr, msg)

#endif // LoggerMessage_h
