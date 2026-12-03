// Fuzz the vendored diff_match_patch (liteidex/src/3rdparty/diff_match_patch), which LiteIDE
// uses to apply gofmt/goimports output as a patch to the open document.
// Input layout: <text>\0<second>; <second> is parsed as patch text and applied to <text>,
// used as a delta against <text>, and diffed against <text>.
// diff_match_patch reports malformed patches/deltas by throwing QString / const char*
// (its documented error channel); those are caught. The "Can't happen" throws mark internal
// invariant violations and are turned into aborts so they surface as findings.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <QtCore>
#include "diff_match_patch.h"
#include "qt_quiet.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { mayhem_qt_quiet(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const char *p = reinterpret_cast<const char *>(data);
  const void *nul = memchr(p, 0, size);
  size_t n1 = nul ? size_t(static_cast<const char *>(nul) - p) : size;
  QString text = QString::fromUtf8(p, int(n1));
  QString second = nul ? QString::fromUtf8(p + n1 + 1, int(size - n1 - 1)) : QString();

  diff_match_patch dmp;
  dmp.Diff_Timeout = 0;  // no wall-clock deadline: results depend only on the input
  try {
    QList<Patch> patches = dmp.patch_fromText(second);
    (void)dmp.patch_toText(patches);
    (void)dmp.patch_apply(patches, text);
  } catch (const QString &) {
  } catch (const char *e) {
    if (strstr(e, "an't happen") || strstr(e, "should have been")) abort();
  }
  try {
    QList<Diff> diffs = dmp.diff_fromDelta(text, second);
    (void)dmp.diff_text2(diffs);
  } catch (const QString &) {
  } catch (const char *e) {
    if (strstr(e, "an't happen") || strstr(e, "should have been")) abort();
  }
  try {
    QList<Diff> diffs = dmp.diff_main(text, second, false);
    dmp.diff_cleanupSemantic(diffs);
    (void)dmp.diff_toDelta(diffs);
    (void)dmp.diff_levenshtein(diffs);
    QList<Patch> ps = dmp.patch_make(text, diffs);
    (void)dmp.patch_toText(ps);
  } catch (const QString &) {
  } catch (const char *e) {
    if (strstr(e, "an't happen") || strstr(e, "should have been")) abort();
  }
  return 0;
}
