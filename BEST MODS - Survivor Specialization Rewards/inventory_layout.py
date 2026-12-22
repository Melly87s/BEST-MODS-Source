"""Lay out a six-pocket grid inside the stock Steam character inventory."""
from hashlib import sha256


STOCK_CHARACTER_WIDGET = "941e57905b698214e7e962a613e486ef512eaa0a48ba09f40abbf1522f58cd70"

# The pocket grid uses one column count for sizing and another for placing icons.
# Replace both three-byte getlex operations with pushbyte 3 and a nop.
POCKET_COLUMN_OPERANDS = (2437867, 2437902)
STOCK_COLUMN_COUNT = bytes.fromhex("60 95 11")
POCKET_COLUMNS = bytes.fromhex("24 03 02")
# Controller navigation also uses the column count when moving to the bottom
# pocket row. Its qualified constant references occupy five bytes.
POCKET_NAVIGATION_OPERANDS = (2450485, 2450512, 2450532)
STOCK_NAVIGATION_COUNT = bytes.fromhex("60 31 66 95 11")
POCKET_NAVIGATION_COLUMNS = bytes.fromhex("24 03 02 02 02")

# The inventory constructor still holds the pockets list in local 6 when its
# trailing trace runs. Three cells scaled to 2/3 fill the two-column panel.
# The vertical scale uses double-pool entry 11 (0.75).
POCKETS_TRACE = 2436987
STOCK_TRACE = bytes.fromhex("5d af 13 2c e8 15 d0 66 be 02 66 6e a0 4f af 13 01")
COMPACT_POCKETS = bytes.fromhex("62 06 2a 24 02 24 03 a3 61 9a 1a 2f 0b 61 9b 1a 02")

# inventory_tab creates both empty and trade button pools from this count.
# Six pockets plus the stock eight-slot backpack need fourteen buttons.
ITEM_BUTTON_COUNT = 2457185
STOCK_ITEM_BUTTONS = bytes.fromhex("24 0c")
EXTENDED_ITEM_BUTTONS = bytes.fromhex("24 0e")


def patch_inventory_layout(original: bytes) -> bytes:
    if sha256(original).hexdigest() != STOCK_CHARACTER_WIDGET:
        raise ValueError("The pocket layout requires the verified stock Steam character widget")
    data = bytearray(original)
    changes = [(offset, STOCK_COLUMN_COUNT, POCKET_COLUMNS) for offset in POCKET_COLUMN_OPERANDS]
    changes.extend((offset, STOCK_NAVIGATION_COUNT, POCKET_NAVIGATION_COLUMNS)
                   for offset in POCKET_NAVIGATION_OPERANDS)
    changes.append((POCKETS_TRACE, STOCK_TRACE, COMPACT_POCKETS))
    changes.append((ITEM_BUTTON_COUNT, STOCK_ITEM_BUTTONS, EXTENDED_ITEM_BUTTONS))
    for offset, old, new in changes:
        end = offset + len(old)
        if data[offset:end] != old or len(old) != len(new):
            raise ValueError("Unexpected inventory layout bytecode")
        data[offset:end] = new
    return bytes(data)
