// MIT License
//
// p'lisp (a Clojure for tiny places) as a TIC-80 cart language.
// The language lives in a Rust static library (plisp-tic); this file is the binding:
// TIC-80's script hooks call into it, and every TIC-80 function a cart calls lands in
// plisp_tic_api() below, which calls TIC-80's own api table.

#include "core/core.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

typedef struct PlispTic PlispTic;

PlispTic* plisp_tic_open(void* tic, const char* code, s32* ok);
s32 plisp_tic_has(const PlispTic* p, s32 which);
s32 plisp_tic_call(PlispTic* p, s32 which, s32 arg);
const char* plisp_tic_eval(PlispTic* p, const char* code);
const char* plisp_tic_error(const PlispTic* p);
void plisp_tic_close(PlispTic* p);

enum { EntryTic, EntryBoot, EntryScn, EntryBdr, EntryMenu };

enum { KindErr = -1, KindNil = 0, KindBool = 1, KindInt = 2, KindVec = 3 };

// The ops, in the order plisp-tic's OPS list names them.
enum
{
    OpCls, OpPix, OpLine, OpRect, OpRectb, OpCirc, OpCircb, OpElli, OpEllib, OpTri, OpTrib, OpSpr, OpBtn, OpBtnp,
    OpPrint, OpMap, OpMget, OpMset, OpSfx, OpMusic, OpKey, OpKeyp, OpTime, OpTstamp, OpTrace, OpPeek, OpPoke,
    OpMemcpy, OpMemset, OpPmem, OpMouse, OpClip, OpFget, OpFset, OpFont, OpExit, OpVbank, OpSync,
};

// Argument i, or def when the cart left it out (or passed nil).
#define ARG(i, def) ((i) < n && has[i] ? nums[i] : (def))
#define I(i, def) ((s32)ARG(i, def))

s32 plisp_tic_api(void* data, s32 op, const double* nums, const u8* has, s32 n, const char* str, double* out, s32* outn)
{
    tic_core* core = (tic_core*)data;
    tic_mem* tic = (tic_mem*)core;
    *outn = 0;

#define RET_INT(v) do { out[0] = (double)(v); return KindInt; } while(0)
#define RET_BOOL(v) do { out[0] = (v) ? 1 : 0; return KindBool; } while(0)

    switch(op)
    {
    case OpCls: core->api.cls(tic, I(0, 0)); return KindNil;
    case OpPix:
        if(n >= 3 && has[2]) { core->api.pix(tic, I(0, 0), I(1, 0), I(2, 0), false); return KindNil; }
        RET_INT(core->api.pix(tic, I(0, 0), I(1, 0), 0, true));
    case OpLine: core->api.line(tic, ARG(0, 0), ARG(1, 0), ARG(2, 0), ARG(3, 0), I(4, 0)); return KindNil;
    case OpRect: core->api.rect(tic, I(0, 0), I(1, 0), I(2, 0), I(3, 0), I(4, 0)); return KindNil;
    case OpRectb: core->api.rectb(tic, I(0, 0), I(1, 0), I(2, 0), I(3, 0), I(4, 0)); return KindNil;
    case OpCirc: core->api.circ(tic, I(0, 0), I(1, 0), I(2, 0), I(3, 0)); return KindNil;
    case OpCircb: core->api.circb(tic, I(0, 0), I(1, 0), I(2, 0), I(3, 0)); return KindNil;
    case OpElli: core->api.elli(tic, I(0, 0), I(1, 0), I(2, 0), I(3, 0), I(4, 0)); return KindNil;
    case OpEllib: core->api.ellib(tic, I(0, 0), I(1, 0), I(2, 0), I(3, 0), I(4, 0)); return KindNil;
    case OpTri: core->api.tri(tic, ARG(0, 0), ARG(1, 0), ARG(2, 0), ARG(3, 0), ARG(4, 0), ARG(5, 0), I(6, 0)); return KindNil;
    case OpTrib: core->api.trib(tic, ARG(0, 0), ARG(1, 0), ARG(2, 0), ARG(3, 0), ARG(4, 0), ARG(5, 0), I(6, 0)); return KindNil;
    case OpSpr:
    {
        // (spr id x y colorkey scale flip rotate w h)
        s32 key = I(3, -1);
        u8 colors[1] = {(u8)key};
        s32 scale = I(4, 1);
        core->api.spr(tic, I(0, 0), I(1, 0), I(2, 0), I(7, 1), I(8, 1), colors, key >= 0 ? 1 : 0, scale ? scale : 1,
            (tic_flip)I(5, 0), (tic_rotate)I(6, 0));
        return KindNil;
    }
    case OpBtn:
        if(n == 0) RET_INT(core->api.btn(tic, -1));
        RET_BOOL(core->api.btn(tic, I(0, 0) & 0x1f));
    case OpBtnp:
        if(n == 0) RET_INT(core->api.btnp(tic, -1, -1, -1));
        RET_BOOL(core->api.btnp(tic, I(0, 0) & 0x1f, I(1, -1), I(2, -1)));
    case OpPrint:
    {
        // (tprint text x y color fixed scale smallfont): the text takes no number slot.
        s32 scale = I(4, 1);
        RET_INT(core->api.print(tic, str ? str : "nil", I(0, 0), I(1, 0), I(2, 15), I(3, 0) != 0, scale ? scale : 1,
            I(5, 0) != 0));
    }
    case OpMap:
    {
        // (tmap x y w h sx sy colorkey scale)
        s32 key = I(6, -1);
        u8 colors[1] = {(u8)key};
        s32 scale = I(7, 1);
        core->api.map(tic, I(0, 0), I(1, 0), I(2, 30), I(3, 17), I(4, 0), I(5, 0), colors, key >= 0 ? 1 : 0,
            scale ? scale : 1, NULL, NULL);
        return KindNil;
    }
    case OpMget: RET_INT(core->api.mget(tic, I(0, 0), I(1, 0)));
    case OpMset: core->api.mset(tic, I(0, 0), I(1, 0), I(2, 0)); return KindNil;
    case OpSfx:
    {
        // (sfx id note duration channel volume speed); note is a number, as in Lua: octave * 12 + note.
        s32 index = I(0, -1);
        if(index >= SFX_COUNT) return KindErr;
        s32 note = -1, octave = -1, speed = SFX_DEF_SPEED;
        if(index >= 0)
        {
            tic_sample* effect = tic->ram->sfx.samples.data + index;
            note = effect->note;
            octave = effect->octave;
            speed = effect->speed;
        }
        if(n >= 2 && has[1]) { note = I(1, 0) % NOTES; octave = I(1, 0) / NOTES; }
        s32 channel = I(3, 0);
        if(channel < 0 || channel >= TIC_SOUND_CHANNELS) return KindErr;
        s32 vol = I(4, MAX_VOLUME);
        core->api.sfx(tic, index, note, octave, I(2, -1), channel, vol & 0xf, vol & 0xf, I(5, speed));
        return KindNil;
    }
    case OpMusic:
        core->api.music(tic, -1, 0, 0, false, false, -1, -1);
        if(n >= 1 && has[0] && I(0, -1) >= 0)
            core->api.music(tic, I(0, -1), I(1, -1), I(2, -1), I(3, 1) != 0, I(4, 0) != 0, I(5, -1), I(6, -1));
        return KindNil;
    case OpKey:
        if(n == 0) RET_BOOL(core->api.key(tic, tic_key_unknown));
        if(I(0, 0) <= 0 || I(0, 0) >= tic_keys_count) return KindErr;
        RET_BOOL(core->api.key(tic, I(0, 0)));
    case OpKeyp:
        if(n == 0) RET_BOOL(core->api.keyp(tic, tic_key_unknown, -1, -1));
        if(I(0, 0) <= 0 || I(0, 0) >= tic_keys_count) return KindErr;
        RET_BOOL(core->api.keyp(tic, I(0, 0), I(1, -1), I(2, -1)));
    case OpTime: RET_INT(core->api.time(tic));
    case OpTstamp: RET_INT(core->api.tstamp(tic));
    case OpTrace: core->api.trace(tic, str ? str : "nil", I(0, 15)); return KindNil;
    case OpPeek: RET_INT(core->api.peek(tic, I(0, 0), I(1, 8)));
    case OpPoke: core->api.poke(tic, I(0, 0), I(1, 0), I(2, 8)); return KindNil;
    case OpMemcpy: core->api.memcpy(tic, I(0, 0), I(1, 0), I(2, 0)); return KindNil;
    case OpMemset: core->api.memset(tic, I(0, 0), I(1, 0), I(2, 0)); return KindNil;
    case OpPmem:
        if(I(0, 0) < 0 || I(0, 0) >= (s32)TIC_PERSISTENT_SIZE) return KindErr;
        if(n >= 2 && has[1]) RET_INT(core->api.pmem(tic, I(0, 0), (u32)ARG(1, 0), true));
        RET_INT(core->api.pmem(tic, I(0, 0), 0, false));
    case OpMouse:
    {
        tic_point pos = core->api.mouse(tic);
        const tic80_mouse* mouse = &core->memory.ram->input.mouse;
        out[0] = pos.x; out[1] = pos.y;
        out[2] = mouse->left; out[3] = mouse->middle; out[4] = mouse->right;
        out[5] = mouse->scrollx; out[6] = mouse->scrolly;
        *outn = 7;
        return KindVec;
    }
    case OpClip:
        if(n == 0) core->api.clip(tic, 0, 0, TIC80_WIDTH, TIC80_HEIGHT);
        else core->api.clip(tic, I(0, 0), I(1, 0), I(2, TIC80_WIDTH), I(3, TIC80_HEIGHT));
        return KindNil;
    case OpFget: RET_BOOL(core->api.fget(tic, I(0, 0), I(1, 0)));
    case OpFset: core->api.fset(tic, I(0, 0), I(1, 0), I(2, 0) != 0); return KindNil;
    case OpFont:
    {
        // (font text x y colorkey w h fixed scale alt)
        s32 key = I(2, -1);
        u8 colors[1] = {(u8)key};
        s32 scale = I(6, 1);
        RET_INT(core->api.font(tic, str ? str : "nil", I(0, 0), I(1, 0), colors, key >= 0 ? 1 : 0, I(3, TIC_SPRITESIZE),
            I(4, TIC_SPRITESIZE), I(5, 0) != 0, scale ? scale : 1, I(7, 0) != 0));
    }
    case OpExit: core->api.exit(tic); return KindNil;
    case OpVbank: RET_INT(core->api.vbank(tic, I(0, 0)));
    case OpSync: core->api.sync(tic, (u32)ARG(0, 0), I(1, 0), I(2, 0) != 0); return KindNil;
    }
    return KindErr;
#undef RET_INT
#undef RET_BOOL
}

static void closePlisp(tic_mem* tic)
{
    tic_core* core = (tic_core*)tic;
    if(core->currentVM)
    {
        plisp_tic_close(core->currentVM);
        core->currentVM = NULL;
    }
}

static bool initPlisp(tic_mem* tic, const char* code)
{
    tic_core* core = (tic_core*)tic;
    closePlisp(tic);

    s32 ok = 0;
    PlispTic* p = plisp_tic_open(core, code, &ok);
    if(!p)
    {
        core->data->error(core->data->data, "p'lisp: the cart's code is not UTF-8");
        return false;
    }
    core->currentVM = p;
    if(!ok)
    {
        core->data->error(core->data->data, plisp_tic_error(p));
        return false;
    }
    return true;
}

static void callEntry(tic_mem* tic, s32 which, s32 arg)
{
    tic_core* core = (tic_core*)tic;
    PlispTic* p = core->currentVM;
    if(!p) return;
    if(plisp_tic_call(p, which, arg) != 0)
        core->data->error(core->data->data, plisp_tic_error(p));
}

static void callPlispTick(tic_mem* tic)
{
    tic_core* core = (tic_core*)tic;
    PlispTic* p = core->currentVM;
    if(!p) return;
    if(!plisp_tic_has(p, EntryTic))
    {
        core->data->error(core->data->data, "'(defn TIC [] ...)' isn't found :(");
        return;
    }
    callEntry(tic, EntryTic, 0);
}

static void callPlispBoot(tic_mem* tic)
{
#if defined(BUILD_RENDER_CACHE)
    tic_core* core = (tic_core*)tic;
    PlispTic* p = core->currentVM;
    core->state.has_scn = p && plisp_tic_has(p, EntryScn);
    core->state.has_bdr = p && plisp_tic_has(p, EntryBdr);
#endif
    callEntry(tic, EntryBoot, 0);
}

static void callPlispScanline(tic_mem* tic, s32 row, void* data)
{
    (void)data;
    callEntry(tic, EntryScn, row);
}

static void callPlispBorder(tic_mem* tic, s32 row, void* data)
{
    (void)data;
    callEntry(tic, EntryBdr, row);
}

static void callPlispMenu(tic_mem* tic, s32 index, void* data)
{
    (void)data;
    callEntry(tic, EntryMenu, index);
}

static void evalPlisp(tic_mem* tic, const char* code)
{
    tic_core* core = (tic_core*)tic;
    PlispTic* p = core->currentVM;
    if(!p) return;
    const char* out = plisp_tic_eval(p, code);
    if(out) core->api.trace(tic, out, 15);
}

static const char* const PlispKeywords[] =
    {
        "def", "defn", "defn-", "defmacro", "fn", "let", "letfn", "loop", "recur", "if", "if-let", "when", "when-let",
        "when-not", "if-not", "cond", "condp", "case", "do", "doseq", "dotimes", "for", "and", "or", "not", "quote",
        "try", "catch", "finally", "throw", "ns", "->", "->>", "as->", "some->", "atom", "swap!", "reset!", "deref",
        "true", "false", "nil"};

static inline bool plisp_isalnum(char c)
{
    // clang-format off
    return isalnum((u8)c) || c == '_' || c == '-' || c == '#' || c == '!'
        || c == '+' || c == '=' || c == '&' || c == '^' || c == '%' || c == '?'
        || c == '$' || c == '>' || c == '<' || c == '*' || c == '/' || c == '.' || c == '\'';
    // clang-format on
}

static const tic_outline_item* getPlispOutline(const char* code, s32* size)
{
    *size = 0;
    static tic_outline_item* items = NULL;
    if(items)
    {
        free(items);
        items = NULL;
    }

    const char* ptr = code;
    while((ptr = strstr(ptr, "(defn ")))
    {
        ptr += sizeof "(defn " - 1;
        const char* start = ptr;
        while(*ptr && !isspace((u8)*ptr) && *ptr != '[' && *ptr != '(') ptr++;
        if(ptr > start)
        {
            items = realloc(items, (*size + 1) * sizeof(tic_outline_item));
            items[*size].pos = start;
            items[*size].size = (s32)(ptr - start);
            (*size)++;
        }
    }
    return items;
}

static const char* PlispAPIKeywords[] = {
    "TIC", "BOOT", "SCN", "BDR", "MENU", "cls", "pix", "line", "rect", "rectb", "circ", "circb", "elli", "ellib",
    "tri", "trib", "spr", "btn", "btnp", "tprint", "tmap", "mget", "mset", "sfx", "music", "tkey", "keyp", "ttime",
    "tstamp", "trace", "peek", "poke", "memcpy", "memset", "pmem", "mouse", "clip", "fget", "fset", "font", "exit",
    "vbank", "sync"};

static const u8 DemoRom[] =
    {
#include "../build/assets/plispdemo.tic.dat"
};

TIC_EXPORT const tic_script EXPORT_SCRIPT(Plisp) =
    {
        .id = 23,
        .name = "plisp",
        .fileExtension = ".clj",
        .projectComment = ";;",
        {
            .init = initPlisp,
            .close = closePlisp,
            .tick = callPlispTick,
            .boot = callPlispBoot,

            .callback =
                {
                    .scanline = callPlispScanline,
                    .border = callPlispBorder,
                    .menu = callPlispMenu,
                },
        },

        .getOutline = getPlispOutline,
        .eval = evalPlisp,

        .blockCommentStart = NULL,
        .blockCommentEnd = NULL,
        .blockCommentStart2 = NULL,
        .blockCommentEnd2 = NULL,
        .blockStringStart = NULL,
        .blockStringEnd = NULL,
        .stdStringStartEnd = "\"",
        .singleComment = ";",
        .lang_isalnum = plisp_isalnum,
        .blockEnd = NULL,

        .keywords = PlispKeywords,
        .keywordsCount = COUNT_OF(PlispKeywords),

        .useStructuredEdition = true,

        .api_keywordsCount = COUNT_OF(PlispAPIKeywords),
        .api_keywords = PlispAPIKeywords,

        .demo = {DemoRom, sizeof DemoRom, NULL},
};

#if !defined(TIC_RUNTIME_STATIC)
TIC_EXPORT const char* SCRIPT_RUNTIME_VERSION = "0.1";
#endif
