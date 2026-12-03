// Fuzz the vendored libvterm terminal emulator the way LiteIDE's terminal widget feeds it
// process output (liteidex/src/utils/vterm/vtermwidgetbase.cpp: vterm_input_write).
// The whole input is the byte stream from the child process; afterwards the screen is read back.
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "vterm.h"

static int damage(VTermRect r, void *u) { (void)r; (void)u; return 1; }
static int moverect(VTermRect d, VTermRect s, void *u) { (void)d; (void)s; (void)u; return 1; }
static int movecursor(VTermPos p, VTermPos o, int v, void *u) { (void)p; (void)o; (void)v; (void)u; return 1; }
static int settermprop(VTermProp p, VTermValue *v, void *u) { (void)p; (void)v; (void)u; return 1; }
static int bell(void *u) { (void)u; return 1; }
static int resize(int r, int c, void *u) { (void)r; (void)c; (void)u; return 1; }
static int sb_pushline(int c, const VTermScreenCell *cells, void *u) { (void)c; (void)cells; (void)u; return 1; }
static int sb_popline(int c, VTermScreenCell *cells, void *u) { (void)c; (void)cells; (void)u; return 0; }

static const VTermScreenCallbacks cbs = {
  .damage = damage, .moverect = moverect, .movecursor = movecursor,
  .settermprop = settermprop, .bell = bell, .resize = resize,
  .sb_pushline = sb_pushline, .sb_popline = sb_popline,
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  VTerm *vt = vterm_new(24, 80);
  vterm_set_utf8(vt, 1);
  VTermScreen *screen = vterm_obtain_screen(vt);
  vterm_screen_set_callbacks(screen, &cbs, NULL);
  vterm_screen_enable_altscreen(screen, 1);
  vterm_screen_reset(screen, 1);
  vterm_input_write(vt, (const char *)data, size);
  vterm_screen_flush_damage(screen);

  char text[24 * 80 * 4 + 1];
  VTermRect all = {.start_row = 0, .end_row = 24, .start_col = 0, .end_col = 80};
  vterm_screen_get_text(screen, text, sizeof(text) - 1, all);
  VTermPos pos;
  VTermScreenCell cell;
  for (pos.row = 0; pos.row < 24; pos.row++)
    for (pos.col = 0; pos.col < 80; pos.col += 7)
      vterm_screen_get_cell(screen, pos, &cell);
  char out[256];
  vterm_output_read(vt, out, sizeof(out));
  vterm_free(vt);
  return 0;
}
