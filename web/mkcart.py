"""Make a code-only TIC-80 cart from a p'lisp source file.

    python3 web/mkcart.py demos/plispdemo.clj --tic site/cart.tic --dat build/assets/plispdemo.tic.dat

The cart is a default chunk (TIC-80's default palette, waveforms and font) and one code chunk. --dat writes
it zlib-compressed as a C byte list, the shape `bin2txt -z` gives for the demo carts in build/assets/.
"""
import argparse
import zlib

ap = argparse.ArgumentParser()
ap.add_argument("source")
ap.add_argument("--tic")
ap.add_argument("--dat")
a = ap.parse_args()

code = open(a.source, "rb").read()
if len(code) > 0xFFFF:
    raise SystemExit("mkcart: code over 64 KB needs more than one bank")
CHUNK_DEFAULT, CHUNK_CODE = 17, 5
cart = bytes([CHUNK_DEFAULT, 0, 0, 0]) + bytes([CHUNK_CODE, len(code) & 255, len(code) >> 8, 0]) + code
if a.tic:
    open(a.tic, "wb").write(cart)
if a.dat:
    open(a.dat, "w").write(", ".join("0x%02x" % b for b in zlib.compress(cart, 9)) + "\n")
