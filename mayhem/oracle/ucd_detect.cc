// Oracle helper for mayhem/test.sh: print the charset libucd detects for a file.
#include <stdio.h>
#include "libucd.h"

int main(int argc, char **argv) {
  if (argc != 2) return 2;
  FILE *f = fopen(argv[1], "rb");
  if (!f) return 2;
  static char buf[1 << 20];
  size_t n = fread(buf, 1, sizeof(buf), f);
  fclose(f);
  ucd_t det;
  if (ucd_init(&det) != UCD_RESULT_OK) return 2;
  ucd_parse(&det, buf, n);
  ucd_end(&det);
  char name[UCD_MAX_ENCODING_NAME] = {0};
  ucd_results(&det, name, sizeof(name));
  ucd_clear(&det);
  printf("%s\n", name);
  return 0;
}
