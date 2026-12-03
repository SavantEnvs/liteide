// Oracle helper for mayhem/test.sh: render a markdown file to HTML with the same options and
// extensions LiteIDE's preview uses (cmark::markdown_to_html), print it to stdout.
#include <stdio.h>
#include <stdlib.h>
#include "cmark-gfm.h"
#include "cmark-gfm-core-extensions.h"

int main(int argc, char **argv) {
  if (argc != 2) return 2;
  FILE *f = fopen(argv[1], "rb");
  if (!f) return 2;
  static char buf[1 << 20];
  size_t n = fread(buf, 1, sizeof(buf), f);
  fclose(f);
  static const char *exts[] = {"table", "strikethrough", "autolink", "tagfilter", "tasklist"};
  cmark_gfm_core_extensions_ensure_registered();
  const int options = CMARK_OPT_UNSAFE | CMARK_OPT_FOOTNOTES | CMARK_OPT_GITHUB_PRE_LANG;
  cmark_parser *p = cmark_parser_new(options);
  for (int i = 0; i < 5; i++) cmark_parser_attach_syntax_extension(p, cmark_find_syntax_extension(exts[i]));
  cmark_parser_feed(p, buf, n);
  cmark_node *doc = cmark_parser_finish(p);
  char *html = cmark_render_html(doc, options, cmark_parser_get_syntax_extensions(p));
  fputs(html, stdout);
  free(html);
  cmark_parser_free(p);
  cmark_node_free(doc);
  return 0;
}
