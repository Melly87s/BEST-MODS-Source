"""Reinsert the repaired shared UI font library in the supported Steam asset."""

import argparse
from pathlib import Path
import struct


IGGY_MAGIC = bytes.fromhex('49670aed')
PACKAGE_TAG = bytes.fromhex('c1832a9e')


def replace_library(stock, library):
    payload = stock.index(IGGY_MAGIC)
    if payload != 625 or not stock.endswith(PACKAGE_TAG) or not library.startswith(IGGY_MAGIC):
        raise ValueError('Unexpected common_art package layout')

    bulk_size, disk_size, bulk_offset = struct.unpack_from('<IIQ', stock, payload - 16)
    export_offset = struct.unpack_from('<I', stock, 497)[0]
    export_size = struct.unpack_from('<I', stock, 493)[0]
    bulk_start = struct.unpack_from('<Q', stock, 189)[0]
    if (bulk_size != disk_size or bulk_offset != payload
            or payload + disk_size != len(stock) - 4
            or export_offset + export_size != len(stock) - 4
            or bulk_start != len(stock) - 4):
        raise ValueError('Inconsistent package and bulk lengths')

    difference = len(library) - disk_size
    header = bytearray(stock[:payload])
    struct.pack_into('<Q', header, 189, bulk_start + difference)
    struct.pack_into('<I', header, 493, export_size + difference)
    struct.pack_into('<II', header, payload - 16, len(library), len(library))
    return bytes(header) + library + PACKAGE_TAG


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stock', type=Path)
    parser.add_argument('library', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    result = replace_library(args.stock.read_bytes(), args.library.read_bytes())
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(result)
