// Fuzz the vendored libucd (Mozilla universal charset detector), which LiteIDE runs on every
// file it opens to guess the text encoding. Feed the file in two chunks, then read the result.
#include <stddef.h>
#include <stdint.h>
#include "libucd.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  ucd_t det;
  if (ucd_init(&det) != UCD_RESULT_OK) return 0;
  size_t half = size / 2;
  ucd_parse(&det, (const char *)data, half);
  ucd_parse(&det, (const char *)data + half, size - half);
  ucd_end(&det);
  char name[UCD_MAX_ENCODING_NAME];
  ucd_results(&det, name, sizeof(name));
  ucd_clear(&det);
  return 0;
}
