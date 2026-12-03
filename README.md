# p'lisp on TIC-80

[TIC-80](https://tic80.com) is a free, open fantasy computer for making and playing tiny games. This
repository is TIC-80 with one more cart language: **[p'lisp](https://playplisp.com)**, a Clojure for tiny places. Carts sit beside
TIC-80's Lua, Fennel and Janet carts and use the same editors, sprites, maps and sound.

**Play the demo in your browser:** https://playplisp.github.io/plisp-tic80/

Tap or click to start. The arrow keys (or the on-screen pad) move the ball, and Z (the A button) throws
sparks. Press Esc, then F1, to read and change the cart's code. Ctrl+R runs it again.

p'lisp also runs in Godot, Unity, Unreal, RetroArch and the browser: https://playplisp.com/engines

## A cart

```clojure
;; title:  hello
;; script: plisp

(def state (atom {:x 120 :y 68}))

(defn move [{:keys [x y] :as s}]
  (cond-> s
    (btn 0) (update :y dec)
    (btn 1) (update :y inc)
    (btn 2) (update :x dec)
    (btn 3) (update :x inc)))

(defn TIC []
  (let [{:keys [x y]} (swap! state move)]
    (cls 13)
    (circ x y 6 2)
    (tprint "HELLO FROM CLOJURE" 70 20)))
```

Type `new plisp` at the TIC-80 console to start from the demo cart.

TIC-80 calls `TIC` every frame (60 a second), and `BOOT`, `SCN`, `BDR` and `MENU` when the cart defines
them, as it does for Lua.

### TIC-80's functions

They keep TIC-80's names and argument order, with four exceptions: `print`, `map`, `key` and `time`
already mean something in Clojure, so here they are `tprint`, `tmap`, `tkey` and `ttime`.

`cls pix line rect rectb circ circb elli ellib tri trib spr btn btnp tprint tmap mget mset sfx music tkey
keyp ttime tstamp trace peek poke memcpy memset pmem mouse clip fget fset font exit vbank sync`

- Leave an argument out, or pass `nil`, to get TIC-80's default.
- `btn`, `btnp`, `tkey`, `keyp` and `fget` give `true` or `false`.
- `mouse` gives a vector: `[x y left middle right scroll-x scroll-y]`.
- `tprint`, `trace` and `font` print any value, as `str` would.
- p'lisp numbers are exact (integers, ratios and decimals; no floats yet). A ratio or a decimal passed
  to a TIC-80 function is cut to an integer.

### Limits

- A call that runs for more than about 64 million steps stops with an error, so an endless loop shows a
  message instead of freezing the page.
- No `sin` or `cos` yet.
- Error messages do not carry line numbers yet.

## Build

You need CMake, a C compiler and Rust (`rustup`). The p'lisp runtime is a Rust static library in
`vendor/plisp-tic/`. CMake builds it with cargo, from the open p'lisp sources at
https://github.com/playplisp/plisp.

Desktop:

```sh
git submodule update --init --recursive
cmake -B build-native -DBUILD_WITH_ALL=OFF -DBUILD_WITH_LUA=ON -DBUILD_WITH_PLISP=ON
cmake --build build-native --parallel
```

Web (Emscripten):

```sh
rustup target add wasm32-unknown-emscripten
emcmake cmake -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TOUCH_INPUT=ON \
  -DBUILD_WITH_ALL=OFF -DBUILD_WITH_LUA=ON -DBUILD_WITH_PLISP=ON -DTIC80_TARGET=tic80plisp
cmake --build build-web --parallel
```

`.github/workflows/pages.yml` is the web build that publishes the demo.

The demo cart's source is `demos/plispdemo.clj`. After changing it, run
`python3 web/mkcart.py demos/plispdemo.clj --dat build/assets/plispdemo.tic.dat`.

## What changed from TIC-80

The branch `plisp` holds only the language: `src/api/plisp.c`, `cmake/plisp.cmake`, `vendor/plisp-tic/`,
the demo cart, and a few lines in `src/script.c`, `CMakeLists.txt`, `cmake/core.cmake` and
`cmake/runtime_versions*`. It sits on TIC-80 at upstream commit `9ebada57`. `main` adds this README, the
web page, and the Pages build. TIC-80's own CI workflows are left out of this repository.

## License

MIT, like TIC-80. TIC-80's copyright and license are in `LICENSE`; the p'lisp parts are MIT too
(https://github.com/playplisp/plisp). Questions: hello@playplisp.com

## Support p'lisp

If p'lisp is useful to you, you can support it on Ko-fi: https://ko-fi.com/playplisp
