// Fuzz the GDB/MI value parser (liteidex/src/3rdparty/qtc_gdbmi/gdbmi.cpp) that LiteIDE's gdb and
// delve debugger plugins run on every line the debugger prints. Parses the input as one MI value
// and as a sequence of results, then re-serialises and walks the tree.
#include <cstddef>
#include <cstdint>
#include <QByteArray>
#include "gdbmi.h"
#include "qt_quiet.h"

static void walk(const GdbMiValue &v, int depth) {
  if (depth > 64) return;
  (void)v.findChild("name");
  (void)v.toAddress();
  for (int i = 0; i < v.childCount(); i++) walk(v.childAt(i), depth + 1);
}

extern "C" int LLVMFuzzerInitialize(int *, char ***) { mayhem_qt_quiet(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  QByteArray ba(reinterpret_cast<const char *>(data), int(size));
  GdbMiValue v;
  v.fromString(ba);
  walk(v, 0);
  (void)v.toString(true, 0);
  GdbMiValue m;
  m.fromStringMultiple(ba);
  walk(m, 0);
  (void)m.toString(false, 0);
  (void)GdbMiValue::escapeCString(ba);
  return 0;
}
