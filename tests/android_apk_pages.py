#!/usr/bin/env python3
"""tools/android-apk-pages.py: the GNU_RELRO rule.   python3 tests/android_apk_pages.py"""
import importlib.util
from pathlib import Path

spec = importlib.util.spec_from_file_location('pages', Path(__file__).resolve().parent.parent / 'tools/android-apk-pages.py')
pages = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pages)
P = pages.PAGE_SIZE

# ONNX Runtime 1.32 (arm64): RELRO is the whole second LOAD; its end rounded up to 16 KB is padding
# before the third LOAD's page, so protecting it touches nothing else
loads = [(0x0, 0x21d58d0), (0x21d98d0, 0xc4730), (0x22a1268, 0x1a800)]
assert pages.relro_seguro(loads, 0x21d98d0, 0xc4730)
# An aligned end is always fine
assert pages.relro_seguro(loads, 0x21d8000, 0x4000)
# The rounded end reaching into writable data of another LOAD: not safe
assert not pages.relro_seguro([(0x0, 0x8000), (0x8000, 0x3000), (0xb000, 0x5000)], 0x8000, 0x3000)
# ...or into the rest of its own LOAD (.data right after RELRO on the same page)
assert not pages.relro_seguro([(0x0, 0x8000), (0x8000, 0x6000)], 0x8000, 0x2000)
print('ok: android_apk_pages (4 checks)')
