//! p'lisp as a TIC-80 cart language: a small C ABI over calc-core for `src/api/plisp.c`.
//!
//! TIC-80 calls `plisp_tic_open` when a cart starts, `plisp_tic_call` once a frame for `TIC` (and `BOOT`, `SCN`,
//! `BDR`, `MENU` when the cart defines them), and `plisp_tic_close` when it stops. The cart reaches TIC-80 through
//! `plisp.native/call :tic <op> 'name [args]`; the prelude below wraps each op as a plain function (`cls`, `spr`, …).
//! The host side of each op is `plisp_tic_api` in `plisp.c`, which calls TIC-80's own `tic_api_*`.
use calc_core::{env::Env, native, rep, value::Gc, Error, Value};
use std::cell::Cell;
use std::ffi::{c_char, c_void, CStr, CString};

/// Numbers out of the host: kinds (`plisp_tic_api`'s return value).
const K_NIL: i32 = 0;
const K_BOOL: i32 = 1;
const K_INT: i32 = 2;
const K_VEC: i32 = 3;
const K_ERR: i32 = -1;

unsafe extern "C" {
    /// Run TIC-80 op `op` with `n` numbers and at most one string. Writes up to 8 results to `out`, their count to
    /// `outn`, and returns their kind.
    fn plisp_tic_api(
        tic: *mut c_void,
        op: i32,
        nums: *const f64,
        has: *const u8,
        n: i32,
        s: *const c_char,
        out: *mut f64,
        outn: *mut i32,
    ) -> i32;
}

/// Ops in the order `plisp.c` numbers them. Each becomes `(defn name [& a] (plisp.native/call :tic i 'name (vec a)))`.
/// Names that `clojure.core` already uses (`print`, `map`, `key`, `time`) keep TIC-80's spelling with a `t` in
/// front, so they never shadow the core function a Clojure user expects.
const OPS: &[&str] = &[
    "cls", "pix", "line", "rect", "rectb", "circ", "circb", "elli", "ellib", "tri", "trib", "spr", "btn", "btnp",
    "tprint", "tmap", "mget", "mset", "sfx", "music", "tkey", "keyp", "ttime", "tstamp", "trace", "peek", "poke",
    "memcpy", "memset", "pmem", "mouse", "clip", "fget", "fset", "font", "exit", "vbank", "sync",
];

/// The ops whose first argument is text take any value and print it with `str`, as Lua's `print(42)` does.
const PRELUDE_TAIL: &str = r#"
(defn tprint [x & a] (plisp.native/call :tic 14 'tprint (into [(str x)] (map tic-arg a))))
(defn trace [x & a] (plisp.native/call :tic 24 'trace (into [(str x)] (map tic-arg a))))
(defn font [x & a] (plisp.native/call :tic 34 'font (into [(str x)] (map tic-arg a))))
"#;

pub struct State {
    env: Env,
    steps: Gc<Cell<u32>>,
    hit: Gc<Cell<bool>>,
    err: CString,
    has: [bool; 5],
}

/// Fixed names TIC-80 calls, in the order of `plisp_tic_call`'s `which`.
const ENTRY: [&str; 5] = ["TIC", "BOOT", "SCN", "BDR", "MENU"];

/// A per-call step budget: 64 Mi steps, polled every 256 (calc-core's cancel hook), so a runaway loop in a cart
/// stops with an error instead of freezing the page.
const POLLS: u32 = (64 << 20) / 256;

fn num(v: &Value) -> Option<f64> {
    match v {
        Value::Int(i) => Some(*i as f64),
        Value::Bool(b) => Some(if *b { 1.0 } else { 0.0 }),
        _ => {
            // Ratios and decimals print as text a float parser reads (1/2 → 0.5 is not one, so take it apart).
            let s = calc_core::print(v);
            if let Some((a, b)) = s.split_once('/') {
                let (a, b) = (a.parse::<f64>().ok()?, b.parse::<f64>().ok()?);
                return Some(a / b);
            }
            s.trim_end_matches('M').parse::<f64>().ok()
        }
    }
}

fn host(tic: usize) -> native::NativeHook {
    Gc::new(move |module: &str, op: u16, args: &[u8]| {
        if module != "tic" {
            return Err(native::NativeFail::Missing);
        }
        let argv = native::decode(args).map_err(|_| native::NativeFail::Reason("bad-arg".into()))?;
        let items: Vec<Value> = match &argv {
            Value::Vector(s) | Value::List(s) => s.items().to_vec(),
            _ => Vec::new(),
        };
        let mut nums = [0f64; 16];
        let mut has = [0u8; 16];
        let mut text: Option<CString> = None;
        let mut k = 0usize;
        for v in items.iter().take(16) {
            match v {
                Value::Str(s) if text.is_none() => {
                    text = Some(CString::new(s.replace('\0', "")).unwrap_or_default());
                    // The string takes no number slot.
                    continue;
                }
                Value::Nil => {}
                // A vector argument (spr's colour key list) passes its first number.
                Value::Vector(s) => {
                    if let Some(n) = s.items().first().and_then(num) {
                        nums[k] = n;
                        has[k] = 1;
                    }
                }
                other => {
                    if let Some(n) = num(other) {
                        nums[k] = n;
                        has[k] = 1;
                    } else {
                        return Err(native::NativeFail::Reason("bad-arg".into()));
                    }
                }
            }
            k += 1;
        }
        let mut out = [0f64; 8];
        let mut outn = 0i32;
        let kind = unsafe {
            plisp_tic_api(
                tic as *mut c_void,
                op as i32,
                nums.as_ptr(),
                has.as_ptr(),
                k as i32,
                text.as_ref().map_or(core::ptr::null(), |c| c.as_ptr()),
                out.as_mut_ptr(),
                &mut outn,
            )
        };
        let int = |f: f64| Value::Int(f as i64);
        let v = match kind {
            K_NIL => Value::Nil,
            K_BOOL => Value::Bool(out[0] != 0.0),
            K_INT => int(out[0]),
            K_VEC => Value::vector(out[..outn.clamp(0, 8) as usize].iter().map(|f| int(*f)).collect())
                .map_err(|_| native::NativeFail::Reason("oom".into()))?,
            K_ERR => return Err(native::NativeFail::Reason("bad-arg".into())),
            _ => Value::Nil,
        };
        let mut bytes = Vec::new();
        native::encode(&v, &mut bytes).map_err(|_| native::NativeFail::Reason("bad-result".into()))?;
        Ok(bytes)
    })
}

fn prelude() -> String {
    // Ratios and decimals do not cross the native codec, so a non-integer number is truncated first (TIC-80 takes
    // whole pixels anyway).
    let mut s = String::from(
        "(do\n(defn tic-arg [x] (if (and (number? x) (not (integer? x))) (int x) x))\n",
    );
    for (i, name) in OPS.iter().enumerate() {
        s.push_str(&format!("(defn {name} [& a] (plisp.native/call :tic {i} '{name} (mapv tic-arg a)))\n"));
    }
    s.push_str(PRELUDE_TAIL);
    s.push_str("nil)");
    s
}

impl State {
    fn run(&mut self, src: &str) -> Result<String, String> {
        self.steps.set(0);
        self.hit.set(false);
        match rep(src, &self.env) {
            Ok(s) => Ok(s),
            Err(e) => {
                if self.hit.get() {
                    return Err("p'lisp: the cart ran over its step budget (an endless loop?)".into());
                }
                Err(match e {
                    Error::Read(m) => format!("p'lisp read error: {m}"),
                    Error::Eval(m) => format!("p'lisp error: {m}"),
                    Error::OutOfMemory => "p'lisp: out of memory".into(),
                    Error::StackOverflow => "p'lisp: stack overflow".into(),
                })
            }
        }
    }

    fn fail(&mut self, msg: String) -> i32 {
        self.err = CString::new(msg.replace('\0', "")).unwrap_or_default();
        1
    }
}

/// Start an instance for one cart: the core library, TIC-80's functions, then the cart's code. Returns NULL only if
/// `code` is not UTF-8; on any other failure it returns the instance with its error set (`plisp_tic_error`) and
/// `*ok = 0`.
#[unsafe(no_mangle)]
pub extern "C" fn plisp_tic_open(tic: *mut c_void, code: *const c_char, ok: *mut i32) -> *mut State {
    let env = Env::with_prelude();
    let steps: Gc<Cell<u32>> = Gc::new(Cell::new(0));
    let hit: Gc<Cell<bool>> = Gc::new(Cell::new(false));
    let (s, h) = (steps.clone(), hit.clone());
    env.set_hooks(
        Gc::new(move || {
            s.set(s.get() + 1);
            if s.get() > POLLS {
                h.set(true);
                true
            } else {
                false
            }
        }),
        Gc::new(|| {}),
    );
    native::set_host(Some(host(tic as usize)));
    let mut st = Box::new(State { env, steps, hit, err: CString::default(), has: [false; 5] });
    let code = unsafe { CStr::from_ptr(code) }.to_string_lossy().into_owned();
    let mut good = match st.run(&prelude()) {
        Ok(_) => true,
        Err(m) => st.fail(format!("p'lisp TIC-80 prelude: {m}")) == 0,
    };
    if good {
        // The whole cart is one `do`, so its forms run in order like a file.
        if let Err(m) = st.run(&format!("(do\n{code}\nnil)")) {
            st.fail(m);
            good = false;
        }
    }
    if good {
        for (i, name) in ENTRY.iter().enumerate() {
            st.has[i] = st.run(&format!("(fn? {name})")).map(|r| r == "true").unwrap_or(false);
        }
    }
    unsafe { *ok = good as i32 };
    Box::into_raw(st)
}

/// Whether the cart defines entry `which` (0 TIC, 1 BOOT, 2 SCN, 3 BDR, 4 MENU).
#[unsafe(no_mangle)]
pub extern "C" fn plisp_tic_has(p: *const State, which: i32) -> i32 {
    let Some(p) = (unsafe { p.as_ref() }) else { return 0 };
    p.has.get(which as usize).copied().unwrap_or(false) as i32
}

/// Call entry `which`, with `arg` when it takes one (SCN, BDR, MENU). 0 = ok, 1 = error (`plisp_tic_error`).
#[unsafe(no_mangle)]
pub extern "C" fn plisp_tic_call(p: *mut State, which: i32, arg: i32) -> i32 {
    let Some(p) = (unsafe { p.as_mut() }) else { return 1 };
    let Some(name) = ENTRY.get(which as usize) else { return 1 };
    if !p.has[which as usize] {
        return 0;
    }
    let src = if which >= 2 { format!("({name} {arg})") } else { format!("({name})") };
    match p.run(&src) {
        Ok(_) => 0,
        Err(m) => p.fail(m),
    }
}

/// Evaluate text typed at TIC-80's console (`eval`); the printed result or error goes to `*out`.
#[unsafe(no_mangle)]
pub extern "C" fn plisp_tic_eval(p: *mut State, code: *const c_char) -> *const c_char {
    let Some(p) = (unsafe { p.as_mut() }) else { return core::ptr::null() };
    let code = unsafe { CStr::from_ptr(code) }.to_string_lossy().into_owned();
    let text = match p.run(&format!("(do\n{code}\n)")) {
        Ok(s) => s,
        Err(m) => m,
    };
    p.err = CString::new(text.replace('\0', "")).unwrap_or_default();
    p.err.as_ptr()
}

/// The last error, NUL-terminated; valid until the next call.
#[unsafe(no_mangle)]
pub extern "C" fn plisp_tic_error(p: *const State) -> *const c_char {
    match unsafe { p.as_ref() } {
        Some(p) => p.err.as_ptr(),
        None => c"p'lisp: no instance".as_ptr(),
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn plisp_tic_close(p: *mut State) {
    if !p.is_null() {
        native::set_host(None);
        drop(unsafe { Box::from_raw(p) });
    }
}
