#!/bin/sh
# Build the Unicorn test harness (freestanding 32-bit ELF) from kernel sources.
set -e
cd "$(dirname "$0")/.."
OUT=build/test
mkdir -p $OUT
CFLAGS="-Wno-cast-function-type -m32 -ffreestanding -fno-pic -fno-stack-protector -fno-builtin -O1 -Ikernel -Wno-unused -Wno-sign-compare -Wno-address-of-packed-member"
for f in video fs gui msg win32 win32w winapi_exports interp; do
  gcc $CFLAGS -c kernel/$f.c -o $OUT/$f.o
done
gcc $CFLAGS -c tools/test_harness.c -o $OUT/harness.o
ld -m elf_i386 -T tools/test_harness.ld -nostdlib -o $OUT/harness.elf $OUT/*.o
objcopy -O binary $OUT/harness.elf $OUT/harness.bin
echo "built $OUT/harness.bin ($(stat -c %s $OUT/harness.bin) bytes)"
