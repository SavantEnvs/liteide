// Fuzz the vendored cmark-gfm exactly as LiteIDE's markdown preview drives it
// (liteidex/src/3rdparty/cmark/libcmark.cpp cmark::markdown_to_html): same options, same five
// GFM extensions, parse, render HTML. Also renders the other output formats from the same tree.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include "cmark-gfm.h"
#include "cmark-gfm-core-extensions.h"

static const char *exts[] = {"table", "strikethrough", "autolink", "tagfilter", "tasklist"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  cmark_gfm_core_extensions_ensure_registered();
  const int options = CMARK_OPT_UNSAFE | CMARK_OPT_FOOTNOTES | CMARK_OPT_GITHUB_PRE_LANG;
  cmark_parser *parser = cmark_parser_new(options);
  for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); i++) {
    cmark_syntax_extension *ext = cmark_find_syntax_extension(exts[i]);
    if (ext) cmark_parser_attach_syntax_extension(parser, ext);
  }
  cmark_parser_feed(parser, (const char *)data, size);
  cmark_node *doc = cmark_parser_finish(parser);
  cmark_llist *el = cmark_parser_get_syntax_extensions(parser);
  free(cmark_render_html(doc, options, el));
  free(cmark_render_xml(doc, options));
  free(cmark_render_commonmark(doc, options, 80));
  free(cmark_render_plaintext(doc, options, 80));
  free(cmark_render_man(doc, options, 80));
  free(cmark_render_latex(doc, options, 80));
  cmark_parser_free(parser);
  cmark_node_free(doc);
  return 0;
}
