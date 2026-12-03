#!/usr/bin/env bash
#
# mayhem/build.sh — build LiteIDE's fuzz harnesses and the oracle suite.
#
# LiteIDE itself is a qmake/Qt-widgets GUI; the code that parses untrusted data lives in the vendored
# libraries under liteidex/src/3rdparty. Each library is compiled here straight from its sources
# (the same files its qmake .pri lists), instrumented with $SANITIZER_FLAGS + $DEBUG_FLAGS, into a
# static archive under mayhem/out/fuzz, and linked into its harness twice (libFuzzer + standalone).
# The QtCore-based parsers link the system Qt5Core (apt qtbase5-dev).
# The oracle suite (upstream http-parser test.c, upstream diff_match_patch_test.cpp, and two small
# known-answer helpers for cmark-gfm and libucd) is built separately with normal flags under
# mayhem/out/test. Everything is rebuilt from scratch on each run (idempotent, offline).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
TP="$SRC/liteidex/src/3rdparty"
H="$SRC/mayhem/harnesses"
OUT="$SRC/mayhem/out"
QT_CFLAGS="$(pkg-config --cflags Qt5Core) -fPIC"
QT_LIBS="$(pkg-config --libs Qt5Core)"

rm -rf "$OUT"
mkdir -p "$OUT/fuzz" "$OUT/test"

# lib <mode fuzz|test> <name> <compiler> <flags> <sources...> -> $OUT/<mode>/lib<name>.a
lib() {
  local mode="$1" name="$2" comp="$3" flags="$4"; shift 4
  local dir="$OUT/$mode/obj-$name"; mkdir -p "$dir"
  local objs=() pids=() i=0 pid
  for s in "$@"; do
    local o="$dir/$i-$(basename "$s").o"; i=$((i + 1))
    # shellcheck disable=SC2086
    $comp $flags -c "$s" -o "$o" &
    pids+=("$!"); objs+=("$o")
    if (( ${#pids[@]} >= MAYHEM_JOBS )); then for pid in "${pids[@]}"; do wait "$pid"; done; pids=(); fi
  done
  for pid in "${pids[@]}"; do wait "$pid"; done
  ar rcs "$OUT/$mode/lib$name.a" "${objs[@]}"
}

CMARK_INC="-DCMARK_GFM_STATIC_DEFINE -DCMARK_GFM_EXTENSIONS_STATIC_DEFINE -I$TP/cmark -I$TP/cmark/src -I$TP/cmark/extensions"
HP_INC="-I$TP/qjsonrpc/src/http-parser"
VT_INC="-I$TP/libvterm/include"
UCD_INC="-I$TP/libucd/include -I$TP/libucd/src"
GDBMI_INC="-I$TP/qtc_gdbmi"
QJSON_INC="-I$TP/qjson/src"
DMP_INC="-I$TP/diff_match_patch -I$SRC/liteidex/src/api"
LEX_INC="-I$TP/cplusplus"
RPC_INC="-I$TP/qjsonrpc/src"
LEX_SRCS=("$TP/cplusplus/SimpleLexer.cpp" "$TP/cplusplus/Lexer.cpp" "$TP/cplusplus/Token.cpp" "$TP/cplusplus/Keywords.cpp"
          "$TP/cplusplus/gokeyword.cpp" "$TP/cplusplus/gobuiltin.cpp" "$TP/cplusplus/gopredecl.cpp" "$TP/cplusplus/gotypes.cpp")
QJSON_SRCS=("$TP/qjson/src/parser.cpp" "$TP/qjson/src/json_scanner.cpp" "$TP/qjson/src/serializer.cpp")

F="$SANITIZER_FLAGS $DEBUG_FLAGS -O1"
# SanCov on every fuzzed object (library AND harness), unconditionally — also with empty SANITIZER_FLAGS.
FC="$F -fsanitize=fuzzer-no-link"
# With no sanitizer runtime (SANITIZER_FLAGS=''), nothing defines the SanCov callbacks the objects
# reference, so the standalone reproducers link libFuzzer's no-main runtime for them.
SA_LIBS=""
if [ -z "$SANITIZER_FLAGS" ]; then
  res="$($CXX -print-resource-dir)"
  for a in "$res/lib/linux/libclang_rt.fuzzer_no_main-x86_64.a" "$res/lib/x86_64-pc-linux-gnu/libclang_rt.fuzzer_no_main.a"; do
    if [ -f "$a" ]; then SA_LIBS="$a"; break; fi
  done
  [ -n "$SA_LIBS" ] || { echo "libclang_rt.fuzzer_no_main not found under $res" >&2; exit 1; }
fi

# 1) the vendored libraries, sanitized
lib fuzz http_parser "$CC" "$FC $HP_INC" "$TP/qjsonrpc/src/http-parser/http_parser.c"
lib fuzz cmark "$CC" "$FC $CMARK_INC" "$TP"/cmark/src/*.c "$TP"/cmark/extensions/*.c
lib fuzz vterm "$CC" "$FC -std=c99 $VT_INC" "$TP"/libvterm/src/*.c
# libucd stores state numbers >2 in the 3-valued enum nsSMState by design (nsCodingStateMachine.h:58);
# -fsanitize=enum fires on every multi-byte input, so only that one UBSan check is relaxed, only here.
lib fuzz ucd "$CXX" "$FC -fno-sanitize=enum $UCD_INC" "$TP"/libucd/src/*.cpp
lib fuzz gdbmi "$CXX" "$FC $QT_CFLAGS $GDBMI_INC" "$TP/qtc_gdbmi/gdbmi.cpp"
lib fuzz qjson "$CXX" "$FC $QT_CFLAGS $QJSON_INC" "${QJSON_SRCS[@]}"
# json_parser.cc is bison 2.x output whose error recovery does YYLLOC_DEFAULT(yyloc, (yyerror_range - 1), 2)
# (json_parser.cc:744): it forms a pointer to element -1 of `location yyerror_range[2]` and reads only
# [1] and [2] through it. -fsanitize=array-bounds reports that on every syntax error, so only that one
# UBSan check is relaxed, only on this generated file; ASan still catches any real out-of-bounds access.
lib fuzz qjson_parser "$CXX" "$FC -fno-sanitize=array-bounds $QT_CFLAGS $QJSON_INC" "$TP/qjson/src/json_parser.cc"
lib fuzz dmp "$CXX" "$FC $QT_CFLAGS $DMP_INC" "$TP/diff_match_patch/diff_match_patch.cpp"
lib fuzz golang_lexer "$CXX" "$FC $QT_CFLAGS $LEX_INC" "${LEX_SRCS[@]}"
lib fuzz jsonrpc "$CXX" "$FC $QT_CFLAGS $RPC_INC" "$TP/qjsonrpc/src/qjsonrpcmessage.cpp"

$CXX $F -c "$SRC/mayhem/lsan_off.cc" -o "$OUT/fuzz/lsan_off.o"
$CC $F -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/fuzz/standalone_main.o"

# 2) the harnesses: <target> <compiler> <harness> <flags> <libs>
harness() {
  local t="$1" comp="$2" src="$3" flags="$4" libs="$5"
  # shellcheck disable=SC2086
  $comp $FC $flags -c "$src" -o "$OUT/fuzz/$t.o"
  # shellcheck disable=SC2086
  $CXX $F $LIB_FUZZING_ENGINE "$OUT/fuzz/$t.o" $libs "$OUT/fuzz/lsan_off.o" -lm -o "$SRC/fuzz_$t"
  # shellcheck disable=SC2086
  $CXX $F "$OUT/fuzz/standalone_main.o" "$OUT/fuzz/$t.o" $libs "$OUT/fuzz/lsan_off.o" $SA_LIBS -lm -o "$SRC/fuzz_$t-standalone"
}
harness http_parser "$CC" "$H/fuzz_http_parser.c" "$HP_INC" "$OUT/fuzz/libhttp_parser.a"
harness cmark "$CC" "$H/fuzz_cmark.c" "$CMARK_INC" "$OUT/fuzz/libcmark.a"
harness vterm "$CC" "$H/fuzz_vterm.c" "-std=c99 $VT_INC" "$OUT/fuzz/libvterm.a"
harness ucd "$CXX" "$H/fuzz_ucd.cc" "$UCD_INC" "$OUT/fuzz/libucd.a"
harness gdbmi "$CXX" "$H/fuzz_gdbmi.cpp" "$QT_CFLAGS $GDBMI_INC" "$OUT/fuzz/libgdbmi.a $QT_LIBS"
harness qjson "$CXX" "$H/fuzz_qjson.cpp" "$QT_CFLAGS $QJSON_INC" "$OUT/fuzz/libqjson.a $OUT/fuzz/libqjson_parser.a $OUT/fuzz/libqjson.a $QT_LIBS"
harness diff_match_patch "$CXX" "$H/fuzz_diff_match_patch.cpp" "$QT_CFLAGS $DMP_INC" "$OUT/fuzz/libdmp.a $QT_LIBS"
harness golang_lexer "$CXX" "$H/fuzz_golang_lexer.cpp" "$QT_CFLAGS $LEX_INC" "$OUT/fuzz/libgolang_lexer.a $QT_LIBS"
harness jsonrpc_message "$CXX" "$H/fuzz_jsonrpc_message.cpp" "$QT_CFLAGS $RPC_INC" "$OUT/fuzz/libjsonrpc.a $QT_LIBS"

# 3) the oracle suite, normal flags
T="-O1 $COVERAGE_FLAGS"
$CC $T $HP_INC "$TP/qjsonrpc/src/http-parser/test.c" "$TP/qjsonrpc/src/http-parser/http_parser.c" -o "$OUT/test/http_parser_test"
$CXX $T $QT_CFLAGS $DMP_INC "$TP/diff_match_patch/diff_match_patch_test.cpp" "$TP/diff_match_patch/diff_match_patch.cpp" $QT_LIBS -o "$OUT/test/dmp_test"
lib test cmark "$CC" "$T $CMARK_INC" "$TP"/cmark/src/*.c "$TP"/cmark/extensions/*.c
$CC $T $CMARK_INC "$SRC/mayhem/oracle/cmark_render.c" "$OUT/test/libcmark.a" -o "$OUT/test/cmark_render"
$CXX $T $UCD_INC "$SRC/mayhem/oracle/ucd_detect.cc" "$TP"/libucd/src/*.cpp -o "$OUT/test/ucd_detect"

ls -l "$SRC"/fuzz_*
