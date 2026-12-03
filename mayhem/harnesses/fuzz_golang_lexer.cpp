// Fuzz the vendored CPlusPlus::SimpleLexer in Go mode (liteidex/src/3rdparty/cplusplus), which
// LiteIDE's Go syntax highlighter runs on every line of an opened file
// (plugins/golangedit/golanghighlighter.cpp: GolangHighlighter::highlightBlock). The input is the
// file; each line is lexed with the state carried over from the previous line, after the same
// non-ASCII -> '_' substitution the highlighter applies.
#include <cstddef>
#include <cstdint>
#include <QString>
#include <QStringList>
#include "SimpleLexer.h"
#include "Token.h"
#include "qt_quiet.h"

using namespace CPlusPlus;

extern "C" int LLVMFuzzerInitialize(int *, char ***) { mayhem_qt_quiet(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  QString file = QString::fromUtf8(reinterpret_cast<const char *>(data), int(size));
  const QStringList lines = file.split(QLatin1Char('\n'));
  LanguageFeatures features;
  features.golangEnable = true;
  int state = 0;
  for (const QString &line : lines) {
    QString tk = line;
    for (int i = 0; i < tk.length(); i++)
      if (tk[i].unicode() > 0x7f) tk[i] = QLatin1Char('_');
    SimpleLexer tokenize;
    tokenize.setLanguageFeatures(features);
    QList<Token> tokens = tokenize(tk, state);
    state = tokenize.state();
    for (const Token &t : tokens) {
      (void)t.isKeyword();
      (void)t.isComment();
      (void)t.isLiteral();
    }
    if (!tokens.isEmpty()) {
      (void)SimpleLexer::tokenAt(tokens, tokens.last().begin());
      (void)SimpleLexer::tokenBefore(tokens, unsigned(tk.length()));
    }
  }
  return 0;
}
