"""ROM-only extraction bridge, based on the existing MIT-licensed resource tools.
Inputs are the user's own local ROM. No ROM, extracted assets or music included.
Every generated intermediate is stored in an isolated temporary directory.
"""
import contextlib
import hashlib
import io
import os
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from threading import Lock

# Use only the exact supported original USA release. The hash is metadata.
USA_SHA256 = "66871d66be19ad2c34c927d6b14cd8eb6fc3181965b6e517cb361f7316009cfb"
_lock = Lock()

def extract(rom, cache_dir):
    raw = bytes(rom)
    if len(raw) == 1049088:
        raw = raw[512:]
    if len(raw) != 1048576 or hashlib.sha256(raw).hexdigest() != USA_SHA256:
        raise ValueError("Select the unmodified original USA ROM (.sfc or .smc).")
    with _lock:
        # Upstream helpers use relative file paths and module-global state.
        # Do not run them concurrently or leave their working directory active.
        old = os.getcwd()
        with TemporaryDirectory(prefix="ooc-rom-", dir=cache_dir) as tmp:
            scratch = Path(tmp) / "work"
            scratch.mkdir()
            try:
                os.chdir(scratch)
                # The input is verified above. Keep it in memory; never write
                # a copy of the ROM itself to internal/external storage.
                import util
                loaded = util.LoadedRom.__new__(util.LoadedRom)
                loaded.ROM = raw
                loaded.language = "us"
                util.ROM = loaded
                # Decode/convert only data supplied in the locally selected file.
                import extract_resources
                import extract_music
                import compile_resources
                # Suppress internal text output; never log game data or user paths.
                with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                    extract_resources.make_directories()
                    extract_resources.print_all_text_stuff()
                    extract_music.extract_sound_data(util.ROM)
                    compile_resources.ROM = util.ROM
                    compile_resources.assets.clear()
                    compile_resources.main(SimpleNamespace(
                        sprites_from_png=False, languages=None, print_assets_header=False))
                return (Path(tmp) / "zelda3_assets.dat").read_bytes()
            finally:
                os.chdir(old)