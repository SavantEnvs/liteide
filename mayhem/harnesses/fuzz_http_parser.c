// Fuzz the vendored nodejs http-parser (liteidex/src/3rdparty/qjsonrpc/src/http-parser),
// the HTTP parser behind qjsonrpc's QJsonRpcHttpServer (qjsonrpchttpserver.cpp).
// Byte 0 picks request/response/both parsing and whether the input is fed in two pieces;
// the rest is the HTTP stream. The same bytes also go through http_parser_parse_url.
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "http_parser.h"

static int cb(http_parser *p) { (void)p; return 0; }
static int data_cb(http_parser *p, const char *at, size_t len) {
  // touch the reported span so ASan checks it lies inside the input
  volatile char sink = 0;
  for (size_t i = 0; i < len; i++) sink ^= at[i];
  (void)p; (void)sink;
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 1) return 0;
  uint8_t mode = data[0];
  const char *buf = (const char *)data + 1;
  size_t len = size - 1;

  http_parser_settings settings;
  memset(&settings, 0, sizeof(settings));
  settings.on_message_begin = cb;
  settings.on_url = data_cb;
  settings.on_status_complete = cb;
  settings.on_header_field = data_cb;
  settings.on_header_value = data_cb;
  settings.on_headers_complete = cb;
  settings.on_body = data_cb;
  settings.on_message_complete = cb;

  enum http_parser_type types[3] = {HTTP_REQUEST, HTTP_RESPONSE, HTTP_BOTH};
  http_parser parser;
  http_parser_init(&parser, types[(mode & 3) % 3]);
  size_t split = (mode & 4) ? len / 2 : len;
  size_t n = http_parser_execute(&parser, &settings, buf, split);
  if (n == split && HTTP_PARSER_ERRNO(&parser) == HPE_OK && split < len)
    http_parser_execute(&parser, &settings, buf + split, len - split);
  if (HTTP_PARSER_ERRNO(&parser) == HPE_OK)
    http_parser_execute(&parser, &settings, NULL, 0);  // EOF
  (void)http_errno_name(HTTP_PARSER_ERRNO(&parser));
  (void)http_should_keep_alive(&parser);

  struct http_parser_url u;
  memset(&u, 0, sizeof(u));
  http_parser_parse_url(buf, len, (mode & 8) != 0, &u);
  return 0;
}
