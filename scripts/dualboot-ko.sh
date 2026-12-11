#!/bin/bash
# Builds one full flash image for an Xteink X4 with CrossPoint Korean and MicroSlate (dual boot).
usage() {
  cat <<'TXT'
usage: scripts/dualboot-ko.sh <crosspoint-build-dir> [out.bin]

  <crosspoint-build-dir>  CrossPoint's bootloader.bin, partitions.bin and firmware.bin
                          (for example crosspoint-reader-ko/.pio/build/gh_release); only read
  out.bin                 the image to write at 0x0 (default: dualboot-ko.bin)
  MS_BUILD=<dir>          MicroSlate's build folder (default: .pio/build/xteink_x4)
  ESPTOOL="<command>"     esptool to run (default: PlatformIO's penv python and esptool package)

The image holds:
  0x0       bootloader       CrossPoint's
  0x8000    partition table  CrossPoint's (must match MicroSlate's)
  0x9000    nvs              blank: settings and Bluetooth pairing start empty
  0xE000    otadata          blank: the device boots CrossPoint (app0) first
  0x10000   app0             CrossPoint firmware.bin (patched gh_release build)
  0x6B0000  app1             MicroSlate firmware.bin (patched xteink_x4 build)
TXT
  exit 1
}
set -euo pipefail

[ $# -ge 1 ] && [ $# -le 2 ] || usage
CP=$1
OUT=${2:-dualboot-ko.bin}
HERE="$(cd "$(dirname "$0")/.." && pwd)"
MS=${MS_BUILD:-$HERE/.pio/build/xteink_x4}
PIO_HOME="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
if [ -z "${ESPTOOL:-}" ]; then
  ESPTOOL="$PIO_HOME/penv/bin/python $PIO_HOME/packages/tool-esptoolpy/esptool.py"
fi

for f in "$CP/bootloader.bin" "$CP/partitions.bin" "$CP/firmware.bin" "$MS/partitions.bin" "$MS/firmware.bin"; do
  [ -f "$f" ] || { echo "missing: $f" >&2; exit 1; }
done
cmp -s "$CP/partitions.bin" "$MS/partitions.bin" \
  || { echo "CrossPoint's and MicroSlate's partition tables differ" >&2; exit 1; }

# Checks the layout and both apps, then prints the app1 offset.
APP1=$(python3 - "$CP/partitions.bin" "$CP/firmware.bin" "$MS/firmware.bin" <<'EOF'
import struct, sys
table = open(sys.argv[1], "rb").read()
parts = {}
for i in range(0, len(table), 32):
    e = table[i:i + 32]
    if e[:2] != b"\xaa\x50":
        break
    t, st, off, size = struct.unpack_from("<BBII", e, 2)
    parts[(t, st)] = (off, size)
want = {(1, 0x02): (0x9000, 0x5000), (1, 0x00): (0xE000, 0x2000),
        (0, 0x10): (0x10000, 0x6A0000), (0, 0x11): (0x6B0000, 0x6A0000)}
for key, val in want.items():
    if parts.get(key) != val:
        sys.exit(f"unexpected partition table: {key} is {parts.get(key)}, expected {val}")
names = []
for path in sys.argv[2:]:
    d = open(path, "rb").read()
    if len(d) > 0x6A0000:
        sys.exit(f"{path}: {len(d)} bytes does not fit the 0x6A0000 slot")
    if d[0] != 0xE9 or struct.unpack_from("<I", d, 32)[0] != 0xABCD5432:
        sys.exit(f"{path}: not an app image")
    if struct.unpack_from("<HH", d, 32 + 176) != (0, 0xFFFF):
        sys.exit(f"{path}: efuse blk rev range not patched (scripts/patch_firmware_image.py)")
    names.append(d[32 + 48:32 + 80].split(b"\0")[0])
if names[0] == names[1]:
    sys.exit(f"both apps are named {names[0]!r}: neither would list the other")
if names[1] != b"MicroSlate":
    sys.exit(f"MicroSlate's project name is {names[1]!r} (scripts/patch_firmware_image.py)")
print(hex(want[(0, 0x11)][0]))
EOF
)

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
head -c $((0x2000)) /dev/zero | tr '\0' '\377' > "$WORK/otadata.bin"

$ESPTOOL --chip esp32c3 merge-bin --flash-mode dio --flash-size 16MB -o "$OUT" \
  0x0 "$CP/bootloader.bin" \
  0x8000 "$CP/partitions.bin" \
  0xE000 "$WORK/otadata.bin" \
  0x10000 "$CP/firmware.bin" \
  "$APP1" "$MS/firmware.bin" >/dev/null

row() { printf '%-9s %-16s %9s  %s\n' "$1" "$2" "$3" "$4"; }
sum() { sha256sum "$1" | cut -d' ' -f1; }
size() { stat -c %s "$1"; }
row Offset Part Bytes SHA-256
row 0x0 bootloader "$(size "$CP/bootloader.bin")" "$(sum "$CP/bootloader.bin")"
row 0x8000 partitions "$(size "$CP/partitions.bin")" "$(sum "$CP/partitions.bin")"
row 0x9000 "nvs (blank)" $((0x5000)) "-"
row 0xE000 "otadata (blank)" $((0x2000)) "$(sum "$WORK/otadata.bin")"
row 0x10000 CrossPoint "$(size "$CP/firmware.bin")" "$(sum "$CP/firmware.bin")"
row "$APP1" MicroSlate "$(size "$MS/firmware.bin")" "$(sum "$MS/firmware.bin")"
row 0x0 "$(basename "$OUT")" "$(size "$OUT")" "$(sum "$OUT")"
echo
echo "Flash (erases the whole chip first, then writes from 0x0):"
echo "  esptool --chip esp32c3 --port <PORT> --baud 921600 write-flash --erase-all 0x0 $OUT"
