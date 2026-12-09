"""Sets project_name "MicroSlate" and efuse blk rev 0..65535 in firmware.bin, then fixes checksum and SHA-256."""

import hashlib
import os
import struct
import sys

ESP_IMAGE_MAGIC = 0xE9
APP_DESC_MAGIC = 0xABCD5432
CHECKSUM_SEED = 0xEF
SHA_LEN = 32
OFF_HASH_APPENDED = 23

APP_DESC = 24 + 8  # image header + first segment header
OFF_PROJECT_NAME = APP_DESC + 48
PROJECT_NAME_LEN = 32
OFF_MIN_EFUSE = APP_DESC + 176
OFF_MAX_EFUSE = APP_DESC + 178

PROJECT_NAME = b"MicroSlate"


def _body_end(data):
    """End of the checksummed body (16-byte aligned) and the XOR checksum of the segment data."""
    pos = 24
    checksum = CHECKSUM_SEED
    for i in range(data[1]):
        _, length = struct.unpack_from("<II", data, pos)
        pos += 8
        if pos + length > len(data):
            raise RuntimeError(f"segment {i} runs past the end of the image")
        for b in data[pos:pos + length]:
            checksum ^= b
        pos += length
    return (pos + 16) & ~15, checksum


def _verify(data):
    end, checksum = _body_end(data)
    if data[end - 1] != checksum:
        raise RuntimeError("checksum mismatch after patch")
    if data[OFF_HASH_APPENDED] and hashlib.sha256(data[:end]).digest() != data[end:end + SHA_LEN]:
        raise RuntimeError("SHA-256 mismatch after patch")


def patch(path):
    with open(path, "rb") as f:
        data = bytearray(f.read())
    if len(data) < OFF_MAX_EFUSE + 2 or data[0] != ESP_IMAGE_MAGIC:
        raise RuntimeError(f"{path}: not an ESP image")
    if struct.unpack_from("<I", data, APP_DESC)[0] != APP_DESC_MAGIC:
        raise RuntimeError(f"{path}: no app descriptor in the first segment")

    name = PROJECT_NAME.ljust(PROJECT_NAME_LEN, b"\0")
    if (data[OFF_PROJECT_NAME:OFF_PROJECT_NAME + PROJECT_NAME_LEN] == name
            and struct.unpack_from("<HH", data, OFF_MIN_EFUSE) == (0, 0xFFFF)):
        _verify(data)
        print(f"[IMAGE-PATCH] {os.path.basename(path)} already patched")
        return

    old_name = bytes(data[OFF_PROJECT_NAME:OFF_PROJECT_NAME + PROJECT_NAME_LEN]).split(b"\0")[0].decode(errors="replace")
    data[OFF_PROJECT_NAME:OFF_PROJECT_NAME + PROJECT_NAME_LEN] = name
    struct.pack_into("<HH", data, OFF_MIN_EFUSE, 0, 0xFFFF)

    end, checksum = _body_end(data)
    has_sha = bool(data[OFF_HASH_APPENDED])
    if end + (SHA_LEN if has_sha else 0) != len(data):
        raise RuntimeError(f"{path}: unexpected image size {len(data)}")
    data[end - 1] = checksum
    if has_sha:
        data[end:end + SHA_LEN] = hashlib.sha256(data[:end]).digest()
    _verify(data)

    with open(path, "wb") as f:
        f.write(data)
    print(f"[IMAGE-PATCH] {os.path.basename(path)}: project_name {old_name!r} -> {PROJECT_NAME.decode()!r}, "
          "efuse blk rev 0..65535, checksum and SHA-256 recomputed")


def _post_build(target, source, env):
    patch(str(target[0]))


if __name__ == "__main__":
    for arg in sys.argv[1:]:
        patch(arg)
else:
    try:
        Import("env")  # noqa: F821
        env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", _post_build)  # noqa: F821
    except NameError:
        pass
