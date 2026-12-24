#!/bin/sh
set -eu
cd "$(dirname "$0")"
TARGET="--target=mipsel-linux-gnu -march=mips32r2 -mabi=32 -mfp64 -mnan=2008 -mabs=2008"
COMMON="$TARGET -mabicalls -fno-pic -G0 -O2 -fno-strict-aliasing -ffunction-sections -fdata-sections -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-math-errno"
rm -rf build/obj
mkdir -p build/obj
python3 build/platform/stubs.py build/stubs
for src in src/*.c build/platform/*.c; do
    clang $COMMON -nostdlibinc -isystem build/upstream/sysroot/include -Ibuild/platform -Isrc -Wall -Wextra -Wno-unused-parameter -Werror -c "$src" -o "build/obj/$(basename "$src" .c).o"
done
for src in build/upstream/rt/*.c; do
    clang $COMMON -nostdlibinc -isystem build/upstream/sysroot/include -w -c "$src" -o "build/obj/rt_$(basename "$src" .c).o"
done
ld.lld -m elf32ltsmip -e __start --dynamic-linker /lib/ld-linux-mipsn8.so.1 --image-base=0x400000 -z noexecstack --gc-sections --hash-style=sysv --build-id=none -s --export-dynamic-symbol=_IO_stdin_used build/obj/*.o build/stubs/libpthread.so.0 build/stubs/libasound.so.2 build/stubs/libc.so.6 -o build/q2-pego
rm -rf dist
mkdir -p dist/.pego
cp build/q2-pego dist/.pego/q2-pego
cp card/q2app card/README.txt build/upstream/LICENSE build/upstream/LICENSE-ChallengerDeep.txt dist/.pego/
python3 tools/icon.py dist/.pego
python3 tools/langpack.py check
mkdir dist/.pego/lang
cp lang/*.q2l dist/.pego/lang/
(cd dist && zip -qrD q2-pego.zip .pego)
