#!/bin/sh
# Tests src/sdcard/sd_fs_fatfs.c on the PC with Circle's own FatFs, patched
# as make_all.sh patches it, on FAT32 and exFAT disks (see test_sdfs.c).
set -e
cd "$(dirname "$0")"
root=$(cd ../.. && pwd)
circle=$root/third_party/circle-stdlib/libs/circle
if ! git -C "$circle" cat-file -e HEAD:addon/fatfs/ff.c 2>/dev/null; then
    echo "SKIP  sdfs (no third_party/circle-stdlib/libs/circle)"
    exit 0
fi
# FatFs as the submodule has it, whether or not make_all.sh has patched it.
rm -rf build
mkdir -p build
git -C "$circle" archive HEAD addon/fatfs | tar -x -C build
for p in circle_fatfs_exfat_patch.diff circle_fatfs_fastseek_patch.diff; do
    (cd build && patch -s -p1 < "$root/src/patches/$p")
done
# The kernels don't format disks; the test does.
fatfs=build/addon/fatfs
sed 's/^\(#define FF_USE_MKFS[[:space:]]*\)0/\11/' $fatfs/ffconf.h > build/ffconf.h
mv build/ffconf.h $fatfs/ffconf.h
cc -O1 -g -fsanitize=address -I$fatfs -c -o build/ff.o $fatfs/ff.c
cc -O1 -g -fsanitize=address -I$fatfs -c -o build/ffunicode.o $fatfs/ffunicode.c
cc -O1 -g -Wall -Wextra -fsanitize=address -I$fatfs -o build/test_sdfs \
    test_sdfs.c "$root/src/sdcard/sd_fs_fatfs.c" "$root/src/sdcard/sd_fs_file.c" \
    build/ff.o build/ffunicode.o
./build/test_sdfs build/disk.img
rm -f build/disk.img
