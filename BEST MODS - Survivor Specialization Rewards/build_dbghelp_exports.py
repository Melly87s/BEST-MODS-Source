"""Forward the verified game's dbghelp.dll exports to its retained original."""

import argparse
from pathlib import Path

import pefile


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with pefile.PE(str(args.original), fast_load=True) as library:
        if library.FILE_HEADER.Machine != 0x8664 or library.FILE_HEADER.TimeDateStamp != 1414199230:
            raise ValueError("Expected the stock Steam x64 dbghelp.dll")
        library.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"]])
        exports = library.DIRECTORY_ENTRY_EXPORT.symbols
    if len(exports) != 229 or any(not symbol.name or symbol.forwarder for symbol in exports):
        raise ValueError("Unexpected stock dbghelp.dll export layout")
    lines = ["LIBRARY dbghelp", "EXPORTS"]
    for symbol in exports:
        name = symbol.name.decode("ascii")
        lines.append(f"    {name}=BESTModsOriginalDbgHelp.{name} @{symbol.ordinal}")
    args.output.write_text("\n".join(lines) + "\n", encoding="ascii")


if __name__ == "__main__":
    main()
