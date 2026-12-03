// Fuzz QJsonRpcMessage::fromJson (liteidex/src/3rdparty/qjsonrpc/src/qjsonrpcmessage.cpp), the
// JSON-RPC message decoder used for every message LiteIDE's qjsonrpc sockets/HTTP server receive
// (delve RPC, the qjsonrpc HTTP server). Reads back every field and re-encodes the message.
#include <cstddef>
#include <cstdint>
#include <QByteArray>
#include "qjsonrpcmessage.h"
#include "qt_quiet.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { mayhem_qt_quiet(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  QByteArray ba(reinterpret_cast<const char *>(data), int(size));
  QJsonRpcMessage m = QJsonRpcMessage::fromJson(ba);
  (void)m.type();
  (void)m.isValid();
  (void)m.id();
  (void)m.method();
  (void)m.params();
  (void)m.result();
  (void)m.errorCode();
  (void)m.errorMessage();
  (void)m.errorData();
  (void)m.toJson();
  if (m.type() == QJsonRpcMessage::Request) {
    (void)m.createResponse(m.params()).toJson();
    (void)m.createErrorResponse(QJsonRpc::InvalidParams, m.method()).toJson();
  }
  QJsonRpcMessage copy = QJsonRpcMessage::fromObject(m.toObject());
  (void)(copy == m);
  return 0;
}
