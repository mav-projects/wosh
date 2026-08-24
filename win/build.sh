#!/usr/bin/env bash
# Full build of the native Windows mosh (single self-contained exe: launcher +
# client in one binary).
#   Usage: bash win/build.sh
# Produces win/mosh.exe
cd "$(dirname "$0")/.." || exit 1
mkdir -p win/obj
LOG="win/build.log"; : > "$LOG"

# mosh's .proto files use optimize_for = LITE_RUNTIME, so we can link the much
# smaller protobuf-lite (sheds ~50 abseil DLLs) and static-link a single exe.
PBCF="$(pkg-config --cflags protobuf-lite)"
PBLIB="$(pkg-config --libs --static protobuf-lite)"
SSLLIB="$(pkg-config --libs --static openssl)"
CXXFLAGS="-std=gnu++17 -O2 -I. -Isrc/include -include src/util/win_compat.h $PBCF"
# Static link everything so the exe runs standalone in Windows Terminal without
# needing the MSYS2 mingw64\bin DLLs on PATH.
STATIC="-static -static-libgcc -static-libstdc++"
LIBS="$STATIC $PBLIB $SSLLIB -lz -lws2_32 -lbcrypt"

echo "=== generating version.h + protobufs ===" | tee -a "$LOG"
# version.h is normally produced by the autotools build; generate a minimal one.
cat > src/include/version.h <<'EOF'
#ifndef MOSH_VERSION_H
#define MOSH_VERSION_H
#define BUILD_VERSION "1.4.0-windows"
#endif
EOF
( cd src/protobufs
  for p in userinput hostinput transportinstruction; do
    protoc --cpp_out=. -I. "$p.proto" || echo "protoc $p FAILED" | tee -a "../../$LOG"
  done )

SOURCES="
win/wcwidth.cc
src/protobufs/userinput.pb.cc
src/protobufs/hostinput.pb.cc
src/protobufs/transportinstruction.pb.cc
src/crypto/ocb_internal.cc
src/crypto/base64.cc
src/crypto/crypto.cc
src/statesync/completeterminal.cc
src/statesync/user.cc
src/terminal/parseraction.cc
src/terminal/parser.cc
src/terminal/parserstate.cc
src/terminal/terminal.cc
src/terminal/terminaldispatcher.cc
src/terminal/terminaldisplay.cc
src/terminal/terminaldisplayinit.cc
src/terminal/terminalframebuffer.cc
src/terminal/terminalfunctions.cc
src/terminal/terminaluserinput.cc
src/util/timestamp.cc
src/util/swrite.cc
src/util/locale_utils.cc
src/util/select.cc
src/network/network.cc
src/network/transportfragment.cc
src/network/compressor.cc
src/frontend/terminaloverlay.cc
src/frontend/stmclient.cc
src/frontend/mosh-client.cc
"

echo "=== compiling ===" | tee -a "$LOG"
ok=0; fail=0; failed=""; objs=""
for f in $SOURCES; do
  b="$(basename "$f" .cc)"
  o="win/obj/$b.o"
  objs="$objs $o"
  if g++ $CXXFLAGS -c "$f" -o "$o" 2> "win/obj/$b.err"; then
    ok=$((ok+1))
  else
    fail=$((fail+1)); failed="$failed $b"
  fi
done
echo "compile: $ok ok, $fail failed" | tee -a "$LOG"
echo "failed:$failed" | tee -a "$LOG"
for b in $failed; do
  echo "----- $b.err -----" >> "$LOG"
  head -30 "win/obj/$b.err" >> "$LOG"
done

if [ "$fail" -ne 0 ]; then
  echo "=== compile errors; skipping link ===" | tee -a "$LOG"
  exit 1
fi

echo "=== linking win/mosh.exe ===" | tee -a "$LOG"
if g++ -o win/mosh.exe $objs $LIBS 2> win/obj/link.err; then
  echo "LINK OK -> win/mosh.exe" | tee -a "$LOG"
else
  echo "LINK FAILED" | tee -a "$LOG"
  head -40 win/obj/link.err >> "$LOG"
  head -40 win/obj/link.err
  exit 1
fi
