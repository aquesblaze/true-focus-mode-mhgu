// Focus Mode (merged) for MHGU Recomp - source reconstructed from focus_mode_merged6_ini.nro
//
// Behaviour (all decoded from the shipped binary, addresses in comments are offsets in that NRO):
//   * Two ways to turn the focus facing on:
//       - "timed"  : press a selected button (L or ZL) -> focus stays on for DurationMs
//       - "hold"   : use a selected button (ZL, ZR, L or R) in Hold or Toggle mode (+ crosshair)
//   * Hold mode behaviour:
//       - "Hold"   : focus is on while the button is held
//       - "Toggle" : press once to turn focus on, press again to turn it off
//   * While focus is on, the local player's facing (+0xFEC) is turned toward the camera yaw with a
//     limited turn rate, only when the player is in a hunt and not busy with another action.
//   * Mod Options (purplelib): separate On/Off + button selection rows for timed and hold focus.
//     Timed and hold cannot use the same button at the same time.
//   * Settings file savedata:/focus_mode_merged.ini (TimedEnabled, TimedButton, HoldEnabled,
//     HoldButton, HoldMode, CrosshairStyle, CrosshairSize, CrosshairColor, CrosshairOpacity, DurationMs), created on first start and rewritten whenever a setting changes.
//
// Not carried over (dead code in the binary): the custom R3 lock-on hook (0x3388 body), the
// "lock hint" icon drawing and the 0x3e6c ZL/R3 remap leftovers.
#include <stdbool.h>
#include <stdint.h>

#define EXPORT __attribute__((visibility("default")))
#define WEAK   __attribute__((weak))

// ---- Forge / ImGui imports
typedef struct { uint32_t w[6]; } Hook;
typedef struct { float x, y; } ImVec2;

Hook  forge_hook_create(void *target, void *detour, void **original);
void *forge_hook_getContext(void);
uint32_t forge_mem_getMainTextAddr(void);
void  forge_log(int level, const char *fmt, ...);

bool  forge_fs_openFile(const char *path, uint32_t mode, uint32_t *handle);
bool  forge_fs_getFileSize(uint32_t handle, int64_t *size);
bool  forge_fs_readFile(uint32_t handle, int64_t offset, void *buffer, uint32_t size);
void  forge_fs_closeFile(uint32_t handle);
bool  forge_fs_mountSaveData(void);
void  forge_fs_unmountSaveData(void);
const char *forge_fs_getSaveDataMountPoint(void);

// Horizon nn::fs save write imports. Weak: some Recomp builds do not export them; then the
// settings file simply cannot be written and the mod keeps working with its defaults.
extern WEAK uint32_t _ZN2nn2fs10DeleteFileEPKc(const char *path);
extern WEAK uint32_t _ZN2nn2fs10CreateFileEPKcx(const char *path, int64_t size);
extern WEAK uint32_t _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(uint32_t *out_handle, const char *path, int mode);
extern WEAK uint32_t _ZN2nn2fs9WriteFileENS0_10FileHandleExPKvjRKNS0_11WriteOptionE(uint32_t handle, int64_t offset, const void *buf, uint32_t size, const uint32_t *opt);
extern WEAK uint32_t _ZN2nn2fs9FlushFileENS0_10FileHandleE(uint32_t handle);
extern WEAK void     _ZN2nn2fs9CloseFileENS0_10FileHandleE(uint32_t handle);
extern WEAK uint32_t _ZN2nn2fs14CommitSaveDataEPKc(const char *mount);

void *igGetIO_Nil(void);
void *igGetForegroundDrawList_Nil(void);
void  ImDrawList_AddRectFilled(void *list, ImVec2 min, ImVec2 max, uint32_t colour, float rounding, int flags);
void  ImDrawList_AddCircle(void *list, ImVec2 centre, float radius, uint32_t colour, int segments, float thickness);
void  ImDrawList_AddCircleFilled(void *list, ImVec2 centre, float radius, uint32_t colour, int segments);
void  ImDrawList_AddTriangleFilled(void *list, ImVec2 a, ImVec2 b, ImVec2 c, uint32_t colour);

// ---- game memory access (addresses are 32-bit guest addresses)
#define P(a)    ((uintptr_t)(uint32_t)(a))
#define LD8(a)  (*(volatile uint8_t  *)P(a))
#define LD16(a) (*(volatile uint16_t *)P(a))
#define LD32(a) (*(volatile uint32_t *)P(a))
#define ST32(a, x) (*(volatile uint32_t *)P(a) = (uint32_t)(x))

// offsets from the main text base
#define OFF_SINGLETON   0x1885B58u   // non-zero when the "who is the local player" getter must be used
#define FN_GET_LOCAL    0x276278u    // returns the local player object
#define OFF_PADCTX      0x2126888u   // pointer to the controller context
#define HK_FRAME        0x3DE064u    // per-frame function (frame counter)
#define HK_UPDATE_A     0x23D80u     // hook 1: camera/player prepare, decides focus per frame
#define HK_UPDATE_B     0x2807A0u    // hook 2: applies the facing to the player
#define HK_PADMAP       0x1FEC4u     // hook 3: pad bit mapping (kept as in the binary)
#define HK_LOCKON       0x657338u    // hook 4: pass-through in the binary (R3 lock-on removed), not installed here

// player object fields
#define PL_FACING       0x0FECu      // u16 facing (written as u32 by hook 2)
#define PL_AIM_YAW      0x14A0u      // u16
#define PL_INDEX        0x1054u      // u8
#define PL_LOCAL_FLAGS  0x13CCu      // bit0: belongs to the local player
#define PL_HP           (5056u + 22u)// s16, > 0 while alive
#define PL_SPEED        0x1Cu        // float, turn speed factor
#define PL_HUNT         (0x1000u + 0x3D6u) // s16 > 0 while in a hunt
#define PL_STATE_FLAG   (0x2000u + 1865u)  // u8 bit0
#define PL_PAD_BITS     (0x2000u + 1300u)  // u32 buttons seen by the player
#define PL_ACT_ST       0x2506u      // u16
#define PL_ACT_NO       0x250Au      // u16
#define PL_CAM_PLAYER   2140u        // camera object -> player
#define PL_CAM_YAW      2524u        // camera object -> yaw (u32)

#define PAD_Y   0x010u
#define PAD_L   0x100u
#define PAD_R   0x200u
#define PAD_ZL  0x400u
#define PAD_ZR  0x800u
#define TICKS_PER_MS    19200u       // 19.2 MHz counter

// ---- shared state ---------------------------------------------------------------------
static struct {
    uint32_t base;       // +0   main text base
    uint32_t orig_lock;  // +4
    uint32_t orig_pad;   // +8
    uint32_t p16;        // +16  last player aimed
    uint32_t v20;        // +20  its index
    uint32_t frame24;    // +24  frame counter at last turn
    uint32_t facing28;   // +28  facing we produced last
    uint32_t v32;        // +32
    uint32_t cur36;      // +36  player seen by hook 1
    uint32_t idx40;      // +40
    uint32_t frame44;    // +44  frame counter
    uint32_t cam48;      // +48  camera yaw + 0x8000
    uint32_t orig_b;     // +52
    uint32_t installed;  // +56
    uint32_t orig_a;     // +60
} G;

static struct {
    uint8_t  prev;       // timed button was down last time
    uint8_t  timed_on;   // timed focus running
    uint8_t  off_timed;  // 1 = timed focus disabled
    uint8_t  off_hold;   // 1 = hold focus disabled
    uint8_t  state;      // 0 none, 1 timed, 2 hold
    uint8_t  timed_btn;  // index into TIMED_BTNS
    uint8_t  hold_btn;   // index into HOLD_BTNS (default 0 = ZL)
    uint8_t  crosshair;  // 0 = plus, 1 = circle
    uint8_t  ch_size;    // index into SIZE_VALS
    uint8_t  hold_mode;  // 0 = hold, 1 = toggle
    uint8_t  hold_prev;  // hold button was down last time (toggle mode)
    uint8_t  hold_toggle_on; // toggle state for hold-mode toggle
    uint32_t t0;         // counter at press
    uint32_t ticks;      // duration in counter ticks
    uint32_t ms;         // duration in ms
    uint8_t  ch_color;   // index into COLOR_VALS
    uint8_t  ch_opacity; // index into OPACITY_VALS
} S = { 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 1000u * TICKS_PER_MS, 1000, 0, 7 };

static const uint16_t TIMED_BTNS[] = { PAD_L, PAD_ZL };
static const char *const TIMED_BTN_NAMES[] = { "L", "ZL" };
#define TIMED_BTN_COUNT 2u

static const uint16_t HOLD_BTNS[] = { PAD_ZL, PAD_ZR, PAD_L, PAD_R };
static const char *const HOLD_BTN_NAMES[] = { "ZL", "ZR", "L", "R" };
#define HOLD_BTN_COUNT 4u

static const char *const HOLD_MODE_NAMES[] = { "Hold", "Toggle" };
#define HOLD_MODE_COUNT 2u

static const char *const CROSSHAIR_NAMES[] = { "Plus", "Circle" };
#define CROSSHAIR_COUNT 2u

static const uint8_t SIZE_VALS[] = { 50, 75, 100, 125, 150, 175, 200 };
static const char *const SIZE_NAMES[] = { "50%", "75%", "100%", "125%", "150%", "175%", "200%" };
#define SIZE_COUNT 7u

// ImGui colour order is 0xAABBGGRR; only BBGGRR is stored here
static const uint32_t COLOR_VALS[] = { 0xCBEEF5u, 0x3030FFu, 0x008CFFu, 0x00E6FFu, 0x40E640u, 0xFFE600u, 0xFF7828u, 0xF050B4u };
static const char *const COLOR_NAMES[] = { "Cream", "Red", "Orange", "Yellow", "Green", "Cyan", "Blue", "Purple" };
#define COLOR_COUNT 8u

static const uint8_t OPACITY_VALS[] = { 10, 25, 40, 50, 60, 75, 90, 100 };
static const char *const OPACITY_NAMES[] = { "10%", "25%", "40%", "50%", "60%", "75%", "90%", "100%" };
#define OPACITY_COUNT 8u

static uint32_t opacity_pct(void) { return OPACITY_VALS[S.ch_opacity < OPACITY_COUNT ? S.ch_opacity : 7]; }
// 100% keeps the original alpha
static uint32_t with_alpha(uint32_t bgr, uint32_t base_alpha) { return ((base_alpha * opacity_pct() / 100u) << 24) | bgr; }

static uint32_t timed_bit(void) { uint8_t i = S.timed_btn < TIMED_BTN_COUNT ? S.timed_btn : 0; return TIMED_BTNS[i]; }
static uint32_t hold_bit(void)  { uint8_t i = S.hold_btn  < HOLD_BTN_COUNT  ? S.hold_btn  : 0; return HOLD_BTNS[i]; }

static volatile uint32_t g_hud;   // set by hook 1: focus active this frame

typedef uint32_t (*Fn4)(uint32_t, uint32_t, uint32_t, uint32_t);
typedef uint32_t (*Fn1)(uint32_t);
static Fn1 orig_frame;

// ---- diagnostics (a few log lines only; remove when everything works) ------------------
static uint32_t n_a, n_b, n_pad, n_aim, n_summary;
#define DBG(...) forge_log(1, __VA_ARGS__)

// ---- helpers --------------------------------------------------------------------------
static uint32_t counter_low(void) {
#if defined(__arm__)
    uint32_t lo, hi;
    __asm__ volatile("mrrc p15, 0, %0, %1, c14" : "=r"(lo), "=r"(hi));
    return lo;
#else
    extern uint32_t host_counter(void);
    return host_counter();
#endif
}

// The getter takes the singleton as its argument (it is still in r0 when the binary calls it).
static uint32_t local_player_raw(void) {                       // part of 0x3318 / 0x34a0
    uint32_t single = LD32(G.base + OFF_SINGLETON);
    if (!single) return 0;
    return ((uint32_t (*)(uint32_t))P(G.base + FN_GET_LOCAL))(single);
}

// 0x3318: is x the local player (and flagged)?
static bool is_local(uint32_t x) {
    if (!x) return false;
    uint32_t single = LD32(G.base + OFF_SINGLETON);
    if (single) {
        uint32_t cur = ((uint32_t (*)(uint32_t))P(G.base + FN_GET_LOCAL))(single);
        if (x != cur && cur != 0) return false;
    }
    return (LD32(x + 0x1000u + 972u) & 1u) != 0;
}

static uint32_t padctx(void) { return LD32(G.base + OFF_PADCTX); }

// 0x35dc: current button word of the active controller slot
static uint32_t get_pad_bits(void) {
    uint32_t pc = padctx();
    if (!pc || (pc & 3u)) return 0;
    uint32_t idx = LD32(pc + 0x6000u + 2912u);
    if (idx > 8) return 0;
    return LD32(pc + idx * 2896u + 464u);
}

// 0x3ba0: "timed" focus - rising edge of the timed button starts a DurationMs window
static bool timed_focus(uint32_t pad) {
    uint32_t cur = (!S.off_timed && (pad & timed_bit())) ? 1u : 0u;
    uint32_t edge = cur & ~(uint32_t)S.prev;
    S.prev = (uint8_t)cur;
    uint32_t now = counter_low();
    if (edge) { S.t0 = now; S.timed_on = (uint8_t)edge; }
    uint32_t on = S.timed_on;
    if (now - S.t0 >= S.ticks) on = 0;
    S.timed_on = (uint8_t)on;
    return (on & 1u) != 0;
}

// 0x3e40: 0 = off, 1 = timed, 2 = hold
static uint32_t focus_state(uint32_t pad) {
    uint32_t r = timed_focus(pad) ? 1u : 0u;
    uint32_t hb = hold_bit();
    bool hold_pressed = (!S.off_hold && (pad & hb) && hb != timed_bit());
    if (S.hold_mode == 1) {
        uint32_t cur = hold_pressed ? 1u : 0u;
        uint32_t edge = cur & ~(uint32_t)S.hold_prev;
        S.hold_prev = (uint8_t)cur;
        if (S.off_hold) {
            S.hold_toggle_on = 0;
        } else if (edge) {
            S.hold_toggle_on = (uint8_t)!S.hold_toggle_on;
        }
        if (!S.off_hold && S.hold_toggle_on && hb != timed_bit()) r = 2;
    } else {
        S.hold_prev = 0;
        S.hold_toggle_on = 0;
        if (hold_pressed) r = 2;
    }
    S.state = (uint8_t)r;
    return r;
}

// 0x3630: decides whether the player should be turned and computes the new facing into *out.
// Returns 1 when focus is active for this player. Written with gotos to mirror the binary.
static uint32_t aim_core(uint32_t pl, uint32_t *out) {
    uint32_t pad = get_pad_bits();
    uint32_t idx, frame, facing, lr, r1, r2;
    if (!focus_state(pad)) goto cleanup;
    if (G.cur36 != pl) goto cleanup;
    if (G.idx40 != LD8(pl + PL_INDEX)) goto cleanup;
    if (!is_local(pl)) goto cleanup;
    if ((int16_t)LD16(pl + PL_HP) <= 0) goto cleanup;

    idx = LD8(pl + PL_INDEX);
    r2 = G.p16;
    frame = G.frame44;
    if (LD8(pl + PL_STATE_FLAG) & 1u) {
        if (LD16(pl + PL_ACT_ST) > 2) goto L36cc;
        if (LD16(pl + PL_ACT_NO) > 5) goto L36cc;
        if (r2 == pl) goto L37dc;
        lr = 1; goto L36d8;
    }
L36cc:
    if (r2 == pl) goto L37a8;
L36d4:
    lr = 0;
L36d8:
    facing = LD16(pl + PL_FACING);
    G.v20 = idx; G.v32 = lr; G.p16 = pl; G.facing28 = facing;
    goto L36f8;
L37a8:
    if (idx != G.v20) goto L36d4;
    r2 = G.frame24; facing = G.facing28; r1 = 0;
    goto L37c4;
L37dc:
    if (idx != G.v20) goto L37a0;
    if (G.v32 == 0) goto L37a0;
    r2 = G.frame24; facing = G.facing28; r1 = 1;
L37c4:
    G.v32 = r1;
    if (r2 == frame) goto L3770;
    goto L36f8;
L37a0:
    lr = 1; goto L36d8;
L36f8: {
        float speed = *(volatile float *)P(pl + PL_SPEED);
        G.frame24 = frame;
        if (!(speed > 0.0f)) goto L3770;
        float m = speed <= 2.0f ? speed : 2.0f;
        int32_t lim = (int32_t)(m * 1456.3555908203125f);           // 65536 / 45
        int32_t d = (int16_t)(uint16_t)(G.cam48 - facing);  // shortest turn
        int32_t step = d < lim ? d : lim;
        if (-lim >= step) facing += (uint32_t)(-lim); else facing += (uint32_t)step;
        facing = (uint16_t)facing;
        G.facing28 = facing;
    }
L3770:
    *out = facing;
    if (++n_aim <= 3) DBG("[focus-mode] focus active: state=%u facing=%04x cam=%04x", S.state, facing, G.cam48);
    return 1;
cleanup:
    if (G.p16 == pl) G.p16 = 0;
    return 0;
}

// ---- hooks ------------------------------------------------------------------------------
// hook 1 (0x3934): every frame for the camera object
static uint32_t hook_a(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    ((Fn4)P(G.orig_a))(a, b, c, d);
    if (++n_a == 1) DBG("[focus-mode] hook A running (camera=%08x)", a);
    uint32_t pl = LD32(a + PL_CAM_PLAYER);
    if (!is_local(pl)) return 0;
    G.cur36 = pl;
    G.cam48 = (uint16_t)(LD32(a + PL_CAM_YAW) + 0x8000u);
    G.idx40 = LD8(pl + PL_INDEX);
    uint32_t r = 0;
    if ((int16_t)LD16(pl + PL_HUNT) > 0 && (LD8(pl + PL_STATE_FLAG) & 1u)) {
        if (!(LD32(pl + PL_PAD_BITS) & 0x800u)) {
            uint32_t tmp;
            r = aim_core(pl, &tmp);
        }
    }
    g_hud = r;                                                // ml_focus_hud(r)
    return r;
}

// hook 2 (0x382c): writes the facing into the player
static uint32_t hook_b(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    uint32_t ret = ((Fn4)P(G.orig_b))(a, b, c, d);
    if (++n_b == 1) DBG("[focus-mode] hook B running (obj=%08x)", a);
    if (!G.installed) return ret;
    if (!is_local(a)) return ret;
    if ((int16_t)LD16(a + PL_HUNT) <= 0) return ret;
    if (!(LD8(a + PL_STATE_FLAG) & 1u)) return ret;
    if (LD32(a + PL_PAD_BITS) & 0xC00u) return ret;
    uint32_t tmp;
    if (!aim_core(a, &tmp)) return ret;
    uint32_t v   = (uint32_t)(int32_t)(int16_t)LD16(a + 0x1000u + 1040u);
    uint32_t st  = LD16(a + PL_ACT_ST);
    uint32_t no  = LD16(a + PL_ACT_NO);
    bool write_new = false;
    if (st == 16) write_new = true;
    else if ((st - 1u) <= 1u && no <= 5u) {
        // Analog kiri didorong: biarkan game yang memutar hunter (smooth seperti tanpa focus).
        // facing28 disamakan agar putaran ke arah kamera mulai dari arah hunter saat analog dilepas.
        if ((int32_t)v > 49) { G.facing28 = LD16(a + PL_FACING); return ret; }
        write_new = true;
    } else return ret;
    if (write_new) { ST32(a + PL_FACING, tmp); ST32(a + 0x1000u + 1184u, tmp); }
    return ret;
}

// hook 3 (0x34a0): pad bit mapping. The binary saves 16 bytes of the pad block, ANDs them with
// 0xFFFFFFFF (no-op, a former button mask) and restores them after the original returns.
static uint32_t hook_pad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    if (++n_pad == 1) DBG("[focus-mode] pad hook running");
    uint32_t cur = local_player_raw();
    uint32_t pc = padctx();
    if (!pc || !is_local(cur) || (int16_t)LD16(cur + PL_HP) <= 0)
        return ((Fn4)P(G.orig_pad))(a, b, c, d);
    uint32_t blk = pc + 0x6B9Cu, saved[4];
    for (int i = 0; i < 4; i++) { saved[i] = LD32(blk + 4u * i); ST32(blk + 4u * i, saved[i] & 0xFFFFFFFFu); }
    uint32_t r = ((Fn4)P(G.orig_pad))(a, b, c, d);
    for (int i = 0; i < 4; i++) ST32(blk + 4u * i, saved[i]);
    return r;
}

// hook 4 (0x3388): in this build only forwards to the original, so it is not installed.

// frame hook (0xc0)
static uint32_t frame_hook(uint32_t a) {
    forge_hook_getContext();
    uint32_t r = orig_frame(a);
    if (G.base) G.frame44++;
    if (G.frame44 % 300u == 0 && n_summary < 8) {
        n_summary++;
        DBG("[focus-mode] frames=%u A=%u B=%u pad=%u aim=%u off_timed=%u off_hold=%u state=%u padbits=%08x local=%08x ms=%u",
            G.frame44, n_a, n_b, n_pad, n_aim, S.off_timed, S.off_hold, S.state, get_pad_bits(), local_player_raw(), S.ms);
    }
    return r;
}

static bool install(uint32_t base) {                          // 0x39f4
    if (G.installed) return true;
    G.base = base;
    if (!base || (base & 0xFFFu)) return false;
    forge_hook_create((void *)P(base + HK_UPDATE_A), (void *)hook_a,   (void **)&G.orig_a);
    forge_hook_create((void *)P(base + HK_UPDATE_B), (void *)hook_b,   (void **)&G.orig_b);
    forge_hook_create((void *)P(base + HK_PADMAP),   (void *)hook_pad, (void **)&G.orig_pad);
    // hook 4 (HK_LOCKON, 0x3388) only forwards to the original in the binary, so it is left out.
    G.installed = G.orig_a && G.orig_b && G.orig_pad;
    DBG("[focus-mode] base=%08x origA=%08x origB=%08x origPad=%08x installed=%u", base, G.orig_a, G.orig_b, G.orig_pad, G.installed);
    return G.installed;
}

// ---- crosshair (hold mode only) -------------------------------------------------------
EXPORT void forge_onImGuiFreeRender(void) {                   // 0x170 + 0x778
    uint32_t hud = __atomic_exchange_n(&g_hud, 0u, __ATOMIC_SEQ_CST);
    if (!hud || S.state != 2) return;
    float *io = (float *)igGetIO_Nil();
    float w = io[2], h = io[3];
    float u = w / 640.0f, v = h / 360.0f;
    if (v < u) u = v;
    uint32_t size_pct = SIZE_VALS[S.ch_size < SIZE_COUNT ? S.ch_size : 2];
    u = u * (float)size_pct / 100.0f;
    float cx = w * 0.5f, cy = h * 0.5f;
    void *dl = igGetForegroundDrawList_Nil();
    const uint32_t col = with_alpha(COLOR_VALS[S.ch_color < COLOR_COUNT ? S.ch_color : 0], 0xEBu);
    const uint32_t dark = with_alpha(0x101010u, 0x8Cu);

    if (S.crosshair == 1) {
        ImVec2 c = { cx, cy };
        ImDrawList_AddCircle(dl, c, 7.0f * u, dark, 48, 3.0f * u);
        ImDrawList_AddCircle(dl, c, 7.0f * u, col, 48, 1.5f * u);
        ImDrawList_AddCircleFilled(dl, c, 2.6f * u, dark, 24);
        ImDrawList_AddCircleFilled(dl, c, 1.8f * u, col, 24);
        static const float dir[3][2] = { { -0.866f, -0.5f }, { 0.866f, -0.5f }, { 0.0f, 1.0f } };
        for (int i = 0; i < 3; i++) {
            float dx = dir[i][0], dy = dir[i][1];
            ImVec2 tip = { c.x + dx * 9.5f * u, c.y + dy * 9.5f * u };
            ImVec2 left = { c.x + dx * 7.0f * u - dy * 1.5f * u, c.y + dy * 7.0f * u + dx * 1.5f * u };
            ImVec2 right = { c.x + dx * 7.0f * u + dy * 1.5f * u, c.y + dy * 7.0f * u - dx * 1.5f * u };
            ImDrawList_AddTriangleFilled(dl, tip, left, right, col);
        }
        return;
    }

    ImDrawList_AddRectFilled(dl, (ImVec2){ cx - 8 * u, cy - 0.5f * u }, (ImVec2){ cx - 3 * u, cy + 0.5f * u }, col, 0.0f, 0);
    ImDrawList_AddRectFilled(dl, (ImVec2){ cx + 3 * u, cy - 0.5f * u }, (ImVec2){ cx + 8 * u, cy + 0.5f * u }, col, 0.0f, 0);
    ImDrawList_AddRectFilled(dl, (ImVec2){ cx - 0.5f * u, cy - 8 * u }, (ImVec2){ cx + 0.5f * u, cy - 3 * u }, col, 0.0f, 0);
    ImDrawList_AddRectFilled(dl, (ImVec2){ cx - 0.5f * u, cy + 3 * u }, (ImVec2){ cx + 0.5f * u, cy + 8 * u }, col, 0.0f, 0);
}

// =========================================================================================
// settings file: savedata:/focus_mode_merged.ini
// =========================================================================================
static const char INI_HEAD[] =
    "; Focus Mode settings (created automatically). Edit, then restart the game.\n"
    "; TimedEnabled: true or false - turn timed focus on or off.\n"
    "TimedEnabled = ";
static const char INI_MID1[] =
    "\n; TimedButton: L, ZL or Y - button used for timed focus.\n"
    "TimedButton = ";
static const char INI_MID2[] =
    "\n; HoldEnabled: true or false - turn hold focus on or off.\n"
    "HoldEnabled = ";
static const char INI_MID3[] =
    "\n; HoldButton: ZL, ZR, L or R - button used for hold focus.\n"
    "HoldButton = ";
static const char INI_MID4[] =
    "\n; HoldMode: Hold or Toggle - Hold = aktif saat ditahan, Toggle = tekan sekali on/off.\n"
    "HoldMode = ";
static const char INI_MID5[] =
    "\n; CrosshairStyle: 1 = Plus, 2 = Circle.\n"
    "CrosshairStyle = ";
static const char INI_MID6[] =
    "\n; CrosshairSize: 50, 75, 100, 125, 150, 175, 200 (percent).\n"
    "CrosshairSize = ";
static const char INI_COLOR[] =
    "\n; CrosshairColor: Cream, Red, Orange, Yellow, Green, Cyan, Blue or Purple.\n"
    "CrosshairColor = ";
static const char INI_OPACITY[] =
    "\n; CrosshairOpacity: 10, 25, 40, 50, 60, 75, 90, 100 (percent).\n"
    "CrosshairOpacity = ";
static const char INI_MID7[] =
    "\n; DurationMs: how long one press of the timed focus button keeps focus on (100-60000).\n"
    "DurationMs = ";

static char *scat(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *utoa(char *d, uint32_t v) {
    char t[12]; int n = 0;
    if (!v) t[n++] = '0';
    while (v) { t[n++] = (char)('0' + v % 10u); v /= 10u; }
    while (n) *d++ = t[--n];
    *d = 0; return d;
}
// line-start key lookup, case-insensitive; returns pointer just after the key
static const char *find_key(const char *buf, const char *key) {
    const char *p = buf;
    for (;;) {
        const char *q = p;
        while (*q == ' ') q++;
        int i = 0;
        while (key[i] && ((key[i] | 32) == (q[i] | 32))) i++;
        if (!key[i]) return q + i;
        while (*p && *p != '\n') p++;
        if (!*p) return 0;
        p++;
    }
}
static const char *skip_value_prefix(const char *v) { while (*v == ' ' || *v == '\t' || *v == '=') v++; return v; }
static uint32_t parse_u(const char *v) {
    uint32_t acc = 0;
    while ((uint8_t)(*v - '0') < 10u) { acc = acc * 10u + (uint32_t)(*v++ - '0'); if (acc > 100000u) acc = 100000u; }
    return acc;
}
static bool parse_bool(const char *v, bool *out) {
    char c = *v, lc = (char)(c | 32), l1 = (char)(v[1] | 32);
    bool on  = lc == 't' || lc == 'y' || c == '1' || (lc == 'o' && l1 == 'n');
    bool off = lc == 'f' || lc == 'n' || c == '0' || (lc == 'o' && l1 == 'f');
    if (on) { *out = true; return true; }
    if (off) { *out = false; return true; }
    return false;
}
static bool token_eq(const char *v, const char *name) {
    // match name at start of v, case-insensitive, next char must not be alnum
    int i = 0;
    while (name[i]) {
        char a = v[i], b = name[i];
        if ((a | 32) != (b | 32)) return false;
        i++;
    }
    char c = v[i];
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) return false;
    return true;
}
static bool parse_timed_btn(const char *v, uint8_t *out) {
    for (uint8_t i = 0; i < TIMED_BTN_COUNT; i++) {
        if (token_eq(v, TIMED_BTN_NAMES[i])) { *out = i; return true; }
    }
    return false;
}
static bool parse_hold_btn(const char *v, uint8_t *out) {
    for (uint8_t i = 0; i < HOLD_BTN_COUNT; i++) {
        if (token_eq(v, HOLD_BTN_NAMES[i])) { *out = i; return true; }
    }
    return false;
}
static void fix_btn_conflict(void) {
    if (timed_bit() != hold_bit()) return;
    // Keep timed button, move hold to next non-conflicting option.
    for (uint32_t i = 1; i <= HOLD_BTN_COUNT; i++) {
        uint8_t ni = (uint8_t)((S.hold_btn + i) % HOLD_BTN_COUNT);
        if (HOLD_BTNS[ni] != timed_bit()) { S.hold_btn = ni; return; }
    }
}
static void apply_ini(const char *buf) {
    // Backward compat: old "Enabled" applies to both modes unless overridden below.
    const char *p = find_key(buf, "Enabled");
    if (p) {
        bool on = false;
        if (parse_bool(skip_value_prefix(p), &on)) { S.off_timed = !on; S.off_hold = !on; }
    }
    p = find_key(buf, "TimedEnabled");
    if (p) {
        bool on = false;
        if (parse_bool(skip_value_prefix(p), &on)) S.off_timed = !on;
    }
    p = find_key(buf, "TimedButton");
    if (p) {
        uint8_t b = 0;
        if (parse_timed_btn(skip_value_prefix(p), &b)) S.timed_btn = b;
    }
    p = find_key(buf, "HoldEnabled");
    if (p) {
        bool on = false;
        if (parse_bool(skip_value_prefix(p), &on)) S.off_hold = !on;
    }
    p = find_key(buf, "HoldButton");
    if (p) {
        uint8_t b = 0;
        if (parse_hold_btn(skip_value_prefix(p), &b)) S.hold_btn = b;
    }
    p = find_key(buf, "HoldMode");
    if (p) {
        const char *v = skip_value_prefix(p);
        if (token_eq(v, "Toggle") || token_eq(v, "1")) S.hold_mode = 1;
        else if (token_eq(v, "Hold") || token_eq(v, "0")) S.hold_mode = 0;
    }
    p = find_key(buf, "CrosshairStyle");
    if (p) {
        const char *v = skip_value_prefix(p);
        if (token_eq(v, "Circle") || token_eq(v, "2")) S.crosshair = 1;
        else if (token_eq(v, "Plus") || token_eq(v, "1") || token_eq(v, "0")) S.crosshair = 0;
    }
    p = find_key(buf, "CrosshairSize");
    if (p) {
        uint32_t n = parse_u(skip_value_prefix(p));
        for (uint8_t i = 0; i < SIZE_COUNT; i++) if (SIZE_VALS[i] == n) { S.ch_size = i; break; }
    }
    p = find_key(buf, "CrosshairColor");
    if (p) {
        const char *v = skip_value_prefix(p);
        for (uint8_t i = 0; i < COLOR_COUNT; i++) if (token_eq(v, COLOR_NAMES[i])) { S.ch_color = i; break; }
    }
    p = find_key(buf, "CrosshairOpacity");
    if (p) {
        uint32_t n = parse_u(skip_value_prefix(p));
        for (uint8_t i = 0; i < OPACITY_COUNT; i++) if (OPACITY_VALS[i] == n) { S.ch_opacity = i; break; }
    }
    p = find_key(buf, "DurationMs");
    if (p) {
        uint32_t ms = parse_u(skip_value_prefix(p));
        if (ms) {
            if (ms < 100) ms = 100;
            if (ms > 60000) ms = 60000;
            S.ms = ms; S.ticks = ms * TICKS_PER_MS;
        }
    }
    fix_btn_conflict();
    S.hold_prev = 0;
    S.hold_toggle_on = 0;
}
static bool fs_write_ok(void) {
    return _ZN2nn2fs10DeleteFileEPKc && _ZN2nn2fs10CreateFileEPKcx && _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci &&
           _ZN2nn2fs9WriteFileENS0_10FileHandleExPKvjRKNS0_11WriteOptionE && _ZN2nn2fs9FlushFileENS0_10FileHandleE &&
           _ZN2nn2fs9CloseFileENS0_10FileHandleE && _ZN2nn2fs14CommitSaveDataEPKc;
}
static void write_ini(const char *mp, const char *path) {
    if (!fs_write_ok()) return;
    char buf[1536];
    char *e = scat(buf, INI_HEAD);
    e = scat(e, S.off_timed ? "false" : "true");
    e = scat(e, INI_MID1);
    e = scat(e, TIMED_BTN_NAMES[S.timed_btn < TIMED_BTN_COUNT ? S.timed_btn : 0]);
    e = scat(e, INI_MID2);
    e = scat(e, S.off_hold ? "false" : "true");
    e = scat(e, INI_MID3);
    e = scat(e, HOLD_BTN_NAMES[S.hold_btn < HOLD_BTN_COUNT ? S.hold_btn : 0]);
    e = scat(e, INI_MID4);
    e = scat(e, HOLD_MODE_NAMES[S.hold_mode < HOLD_MODE_COUNT ? S.hold_mode : 0]);
    e = scat(e, INI_MID5);
    e = utoa(e, (uint32_t)(S.crosshair < CROSSHAIR_COUNT ? S.crosshair : 0) + 1u);
    e = scat(e, INI_MID6);
    e = utoa(e, SIZE_VALS[S.ch_size < SIZE_COUNT ? S.ch_size : 2]);
    e = scat(e, INI_COLOR);
    e = scat(e, COLOR_NAMES[S.ch_color < COLOR_COUNT ? S.ch_color : 0]);
    e = scat(e, INI_OPACITY);
    e = utoa(e, opacity_pct());
    e = scat(e, INI_MID7);
    e = utoa(e, S.ms);
    e = scat(e, "\n");
    uint32_t len = (uint32_t)(e - buf), fh = 0;
    static const uint32_t opt = 1;                       // flush on write
    _ZN2nn2fs10DeleteFileEPKc(path);
    if (_ZN2nn2fs10CreateFileEPKcx(path, (int64_t)len) == 0 &&
        _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci(&fh, path, 2) == 0) {
        if (_ZN2nn2fs9WriteFileENS0_10FileHandleExPKvjRKNS0_11WriteOptionE(fh, 0, buf, len, &opt) == 0)
            _ZN2nn2fs9FlushFileENS0_10FileHandleE(fh);
        _ZN2nn2fs9CloseFileENS0_10FileHandleE(fh);
    }
    _ZN2nn2fs14CommitSaveDataEPKc(mp);
}
static const char *save_path(char *path) {
    const char *mp = forge_fs_getSaveDataMountPoint();
    if (!mp || !*mp) mp = "savedata";
    scat(scat(path, mp), ":/focus_mode_merged.ini");
    return mp;
}
void ini_load(void) {
    if (!forge_fs_mountSaveData()) return;
    char path[96]; const char *mp = save_path(path);
    uint32_t h = 0;
    if (forge_fs_openFile(path, 1, &h)) {
        int64_t sz = 0; char buf[1536];
        forge_fs_getFileSize(h, &sz);
        uint32_t n = sz > 1535 ? 1535u : (uint32_t)sz;
        if (!forge_fs_readFile(h, 0, buf, n)) n = 0;
        buf[n] = 0;
        forge_fs_closeFile(h);
        apply_ini(buf);
    } else {
        write_ini(mp, path);
    }
    forge_fs_unmountSaveData();
}
void ini_save(void) {
    if (!forge_fs_mountSaveData()) return;
    char path[96]; const char *mp = save_path(path);
    write_ini(mp, path);
    forge_fs_unmountSaveData();
}

// =========================================================================================
// Purple-lib "Mod Options" row
// =========================================================================================
#define PURPLELIB_ROW_DISABLED 4u  /* API v5+: row is grayed out and cannot be activated */

static uint32_t g_purple_api = 0;

typedef struct {
    const char *label; const char *desc; const char *const *choices; uint32_t choice_count;
    uint32_t kind; int32_t min_val, max_val, step; const char *unit; uint32_t flags;
} PurpleRow;
typedef struct {
    uint32_t size; void *user_data;
    const char *(*get_title)(void *ud);
    uint32_t row_count;
    int (*describe_row)(void *ud, uint32_t lang, uint32_t row, PurpleRow *out);
    uint32_t (*get_value)(void *ud, uint32_t row);
    void (*set_value)(void *ud, uint32_t row, uint32_t val);
    void (*on_close)(void *ud);
    const char *(*format_value)(void *ud, uint32_t lang, uint32_t row, uint32_t val);
    void (*on_activate)(void *ud, uint32_t row);
    uint32_t reserved[3];                                      // api >= 5 has 52 bytes
} PurpleOptionsSet;
typedef struct { uint32_t api_version; int (*add_options)(const PurpleOptionsSet *set); } PurpleLibReg;

static const char *pl_title(void *ud) { (void)ud; return "Focus Mode"; }
static int pl_describe(void *ud, uint32_t lang, uint32_t row, PurpleRow *out) {
    (void)ud; (void)lang;
    if (row == 0) {
        out->label = "Instant Focus";
        out->desc  = "Turn instant focus on or off.";
        out->kind = 2; out->min_val = 2;
        return 1;
    }
    if (row == 1) {
        out->label = "Instant Focus Button";
        out->desc  = S.off_timed ? "Enable Instant Focus to change this." : "Button used for Instant Focus (L or ZL). Must match the in-game native Focus Lock button (L or ZL).";
        out->kind = 0;
        out->choices = TIMED_BTN_NAMES;
        out->choice_count = TIMED_BTN_COUNT;
        if (S.off_timed && g_purple_api >= 5) out->flags |= PURPLELIB_ROW_DISABLED;
        return 1;
    }
    if (row == 2) {
        out->label = "Manual Focus";
        out->desc  = "Turn manual focus on or off.";
        out->kind = 2; out->min_val = 2;
        return 1;
    }
    if (row == 3) {
        out->label = "Manual Focus Button";
        out->desc  = S.off_hold ? "Enable Manual Focus to change this." : "Button used for manual focus (ZL, ZR, L or R; cannot be same as Instant Button).";
        out->kind = 0;
        out->choices = HOLD_BTN_NAMES;
        out->choice_count = HOLD_BTN_COUNT;
        if (S.off_hold && g_purple_api >= 5) out->flags |= PURPLELIB_ROW_DISABLED;
        return 1;
    }
    if (row == 4) {
        out->label = "Manual Focus Mode";
        out->desc  = S.off_hold ? "Enable Manual Focus to change this." : "Hold = active while button is held. Toggle = press once to turn on/off.";
        out->kind = 0;
        out->choices = HOLD_MODE_NAMES;
        out->choice_count = HOLD_MODE_COUNT;
        if (S.off_hold && g_purple_api >= 5) out->flags |= PURPLELIB_ROW_DISABLED;
        return 1;
    }
    if (row == 5) {
        out->label = "Crosshair";
        out->desc  = S.off_hold ? "Enable Manual Focus to change this." : "Crosshair style shown while hold focus is active.";
        out->kind = 0;
        out->choices = CROSSHAIR_NAMES;
        out->choice_count = CROSSHAIR_COUNT;
        if (S.off_hold && g_purple_api >= 5) out->flags |= PURPLELIB_ROW_DISABLED;
        return 1;
    }
    if (row == 6) {
        out->label = "Crosshair Size";
        out->desc  = S.off_hold ? "Enable Manual Focus to change this." : "Change crosshair size.";
        out->kind = 0;
        out->choices = SIZE_NAMES;
        out->choice_count = SIZE_COUNT;
        if (S.off_hold && g_purple_api >= 5) out->flags |= PURPLELIB_ROW_DISABLED;
        return 1;
    }
    if (row == 7 || row == 8) {
        out->label = row == 7 ? "Crosshair Color" : "Crosshair Opacity";
        out->desc  = S.off_hold ? "Enable Manual Focus to change this." : (row == 7 ? "Change crosshair color." : "Change crosshair opacity.");
        out->kind = 0;
        out->choices = row == 7 ? COLOR_NAMES : OPACITY_NAMES;
        out->choice_count = row == 7 ? COLOR_COUNT : OPACITY_COUNT;
        if (S.off_hold && g_purple_api >= 5) out->flags |= PURPLELIB_ROW_DISABLED;
        return 1;
    }
    return 0;
}
static uint32_t pl_get(void *ud, uint32_t row) {
    (void)ud;
    if (row == 0) return S.off_timed;
    if (row == 1) return S.timed_btn;
    if (row == 2) return S.off_hold;
    if (row == 3) return S.hold_btn;
    if (row == 4) return S.hold_mode;
    if (row == 5) return S.crosshair;
    if (row == 6) return S.ch_size;
    if (row == 7) return S.ch_color;
    if (row == 8) return S.ch_opacity;
    return 0;
}
static void pl_set(void *ud, uint32_t row, uint32_t val) {
    (void)ud;
    if (row == 0) {
        S.off_timed = (uint8_t)(val & 1u);
        if (S.off_timed) { S.prev = 0; S.timed_on = 0; }
    } else if (row == 1) {
        if (S.off_timed) return;
        if (val < TIMED_BTN_COUNT) S.timed_btn = (uint8_t)val;
        S.prev = 0; S.timed_on = 0;
        if (timed_bit() == hold_bit()) {
            // Keep timed choice; move hold to a different button.
            for (uint32_t i = 1; i <= HOLD_BTN_COUNT; i++) {
                uint8_t ni = (uint8_t)((S.hold_btn + i) % HOLD_BTN_COUNT);
                if (HOLD_BTNS[ni] != timed_bit()) { S.hold_btn = ni; break; }
            }
            S.hold_prev = 0; S.hold_toggle_on = 0;
        }
    } else if (row == 2) {
        S.off_hold = (uint8_t)(val & 1u);
        if (S.off_hold) { S.hold_prev = 0; S.hold_toggle_on = 0; }
    } else if (row == 3) {
        if (S.off_hold) return;
        if (val < HOLD_BTN_COUNT) S.hold_btn = (uint8_t)val;
        S.hold_prev = 0; S.hold_toggle_on = 0;
        if (hold_bit() == timed_bit()) {
            // Keep hold choice; move timed to the other option.
            S.timed_btn = (uint8_t)((S.timed_btn + 1) % TIMED_BTN_COUNT);
            S.prev = 0; S.timed_on = 0;
        }
    } else if (row == 4) {
        if (S.off_hold) return;
        if (val < HOLD_MODE_COUNT) S.hold_mode = (uint8_t)val;
        S.hold_prev = 0; S.hold_toggle_on = 0;
    } else if (row == 5) {
        if (S.off_hold) return;
        if (val < CROSSHAIR_COUNT) S.crosshair = (uint8_t)val;
    } else if (row == 6) {
        if (S.off_hold) return;
        if (val < SIZE_COUNT) S.ch_size = (uint8_t)val;
    } else if (row == 7) {
        if (S.off_hold) return;
        if (val < COLOR_COUNT) S.ch_color = (uint8_t)val;
    } else if (row == 8) {
        if (S.off_hold) return;
        if (val < OPACITY_COUNT) S.ch_opacity = (uint8_t)val;
    }
    ini_save();
}
static const char *pl_format(void *ud, uint32_t lang, uint32_t row, uint32_t val) {
    (void)ud; (void)lang;
    if (row == 0 || row == 2) return val ? "Off" : "On";
    if (row == 1) return (val < TIMED_BTN_COUNT) ? TIMED_BTN_NAMES[val] : "?";
    if (row == 3) return (val < HOLD_BTN_COUNT) ? HOLD_BTN_NAMES[val] : "?";
    if (row == 4) return (val < HOLD_MODE_COUNT) ? HOLD_MODE_NAMES[val] : "?";
    if (row == 5) return (val < CROSSHAIR_COUNT) ? CROSSHAIR_NAMES[val] : "?";
    if (row == 6) return (val < SIZE_COUNT) ? SIZE_NAMES[val] : "?";
    if (row == 7) return (val < COLOR_COUNT) ? COLOR_NAMES[val] : "?";
    if (row == 8) return (val < OPACITY_COUNT) ? OPACITY_NAMES[val] : "?";
    return "?";
}

EXPORT void purplelib_on_register(const PurpleLibReg *reg) {   // 0x3d0c
    if (!reg || reg->api_version < 3 || !reg->add_options) return;
    g_purple_api = reg->api_version;
    PurpleOptionsSet set = { reg->api_version >= 5 ? 52u : 40u, &S, pl_title, 9, pl_describe,
                             pl_get, pl_set, 0, pl_format, 0, { 0, 0, 0 } };
    reg->add_options(&set);
}

// =========================================================================================
// Forge entry points
// =========================================================================================
typedef struct { uint16_t major, minor, patch; char name[64]; } InitParam;

EXPORT void forge_onLoad(InitParam *p) {                       // 0xa0c: Forge API 1.5.0
    p->major = 1; p->minor = 5; p->patch = 0;
}

EXPORT void forge_onInit(void) {                               // 0x890
    uint32_t base = forge_mem_getMainTextAddr();
    if (install(base)) {
        forge_hook_create((void *)P(base + HK_FRAME), (void *)frame_hook, (void **)&orig_frame);
        forge_log(1, "[focus-mode] installed");
    } else {
        forge_log(3, "[focus-mode] install failed");
    }
    ini_load();                                                // new in merged6
    DBG("[focus-mode] settings: off_timed=%u off_hold=%u durationMs=%u", S.off_timed, S.off_hold, S.ms);
}
