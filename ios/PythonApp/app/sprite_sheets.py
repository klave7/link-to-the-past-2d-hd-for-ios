# Minimal ROM-only adapter for the upstream extractor. No PNG files or sprite
# palettes are bundled or needed. The supported USA font is read from the ROM.
import util

override_armor_palette = None

def encode_font_from_png(lang):
    if lang != 'us':
        raise ValueError("Select the supported original USA ROM.")
    return (bytearray(util.ROM.get_bytes(9338880, 256 * 16)),
            bytearray(util.ROM.get_bytes(9358047, 99)))