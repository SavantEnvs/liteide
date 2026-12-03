// Fuzz the vendored QJson parser (liteidex/src/3rdparty/qjson: bison parser + json_scanner) and
// round-trip a successful parse through QJson::Serializer.
#include <cstddef>
#include <cstdint>
#include <QByteArray>
#include <QVariant>
#include "parser.h"
#include "serializer.h"
#include "qt_quiet.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { mayhem_qt_quiet(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  QByteArray ba(reinterpret_cast<const char *>(data), int(size));
  QJson::Parser parser;
  bool ok = false;
  QVariant v = parser.parse(ba, &ok);
  if (ok) {
    QJson::Serializer s;
    (void)s.serialize(v);
  } else {
    (void)parser.errorString();
    (void)parser.errorLine();
  }
  return 0;
}
