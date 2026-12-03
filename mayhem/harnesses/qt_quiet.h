// Silence Qt's qDebug/qWarning chatter from the parsers; qFatal still aborts.
#pragma once
#include <QtGlobal>
#include <cstdlib>
static void mayhem_qt_msg(QtMsgType t, const QMessageLogContext &, const QString &) {
  if (t == QtFatalMsg) abort();
}
static void mayhem_qt_quiet() { qInstallMessageHandler(mayhem_qt_msg); }
