/* Village in the Shade 1.3.3, Canopy API 4. Fast Travel release. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define __declspec(x)
#include "api.h"
#include "game133.h"
#include "localization.h"
/* Fixed-width aliases used at the verified native ABI boundary. */
typedef uint64_t U;
typedef uint32_t I;
typedef int32_t S;
#define BUILD GAME_BUILD
extern int ReadProcessMemory(void *, const void *, void *, size_t, size_t *);
extern int MultiByteToWideChar(unsigned, unsigned, const char*, int, unsigned short*, int);
extern int CompareStringOrdinal(const unsigned short*, int, const unsigned short*, int, int);
extern unsigned GetModuleFileNameW(void*, unsigned short*, unsigned);
extern int CreateDirectoryW(const unsigned short*, void*);
extern void *CreateFileW(const unsigned short*, unsigned, unsigned, void*, unsigned, unsigned, void*);
extern int ReadFile(void*, void*, unsigned, unsigned*, void*);
extern int WriteFile(void*, const void*, unsigned, unsigned*, void*);
extern int FlushFileBuffers(void*);
extern int CloseHandle(void*);
extern int MoveFileExW(const unsigned short*, const unsigned short*, unsigned);
extern int DeleteFileW(const unsigned short*);
extern unsigned GetLastError(void);
extern unsigned GetCurrentProcessId(void);
static const CanopyApi *api;
static CanopyMod mod;
static U base, frame_no;
static int loaded, dog_ready;
static unsigned hooks_ok, hooks_failed;
static bool rd(U p, void *out, size_t n) {
    size_t r = 0;
    return p >= 0x10000 && p<0x7fffffffffffULL-n &&
    ReadProcessMemory((void*)(uintptr_t)~0ULL, (const void*)(uintptr_t)p, out, n, &r) && r == n;
}
static U q(U p) {
    U v = 0;
    rd(p, &v, 8);
    return v;
}
static I i32(U p) {
    I v = 0;
    rd(p, &v, 4);
    return v;
}
static unsigned b8(U p) {
    unsigned char v = 0;
    rd(p, &v, 1);
    return v;
}
/* Validate the loaded image and every audited RVA before installing any hook.
   Do not require pristine code bytes: other Canopy mods can share hooks. */
static bool preflight(void) {
    if (i32(base)%65536 != 0x5a4d) return false;
    I off = i32(base+60);
    if (off<0x40 || off>0x1000) return false;
    U pe = base+off, op = pe+24;
    if (i32(pe) != 0x4550 || (i32(pe+4)&65535) != 0x8664 || i32(pe+8) != GAME_BUILD ||
    (i32(op)&65535) != 0x20b || i32(op+56) != GAME_IMAGE_SIZE) return false;
    unsigned char v;
    U g;
#define CHECK_RVA(r,isdata) if((isdata)?((r)<GAME_DATA_START||(r)+8>GAME_DATA_END||!rd(base+(r),&g,8)):((r)<GAME_TEXT_START||(r)>=GAME_TEXT_END||!rd(base+(r),&v,1)))return false;
    GAME_RVAS(CHECK_RVA)
#undef CHECK_RVA
    return true;
}
static U manager(void) {
    return q(base+RVA_GameManager);
}
static U saveptr(void) {
    return q(manager()+0x208);
}
static U mapinfo(void) {
    return q(q(manager()+0x268)+0xd8);
}
static U playerunit(void) {
    return q(q(saveptr()+0x32b8)+0x418);
}
static U itemid(U item) {
    if (!item) return 0;
    U holder = q(item+0x240);
    if (!holder) return 0;
    U def = q(holder);
    return def ? q(def):0;
}
static U selection(U save, unsigned idx, unsigned max, unsigned off) {
    if (idx >= max) return 0;
    return itemid(q(save+off+8ULL*idx));
}
static int flag(U save, unsigned n) {
    return (q(save+0x90+(n/64)*8)>>(n%64))&1;
}
static char *cat(char *p, const char *s) {
    while (*s)*p++ = *s++;
    return p;
}
static char *num(char *p, U n) {
    char tmp[24];
    unsigned j = 0;
    do {
        tmp[j++] = (char)('0'+n%10);
        n /= 10;
    } while (n);
    while (j)*p++ = tmp[--j];
    return p;
}
static char *kv(char *p, const char *k, U v) {
    p = cat(p, k);
    return num(p, v);
}
/* IEEE float -> signed rounded millipixels; no floating-point register code in host compiler. */
static bool fp_ok(I f) {
    unsigned e = (f>>23)&255;
    return e<147;
}
static int64_t milli(I f) {
    int e = (int)((f>>23)&255)-127;
    if (e<-20) return 0;
    if (e>30) return 0;
    U m = ((f&0x7fffff) | 0x800000)*1000ULL;
    int s = e-23;
    U v = s >= 0 ? m<<s:m>>-s;
    return f>>31 ? -(int64_t)v:(int64_t)v;
}
typedef U (*Query64)(U, const I*);
typedef I (*Query32)(U, const I*);
typedef U (*LandFn)(const I*);
typedef U (*LandPosFn)(I*, U);
typedef U (*ComponentFn)(U);
/* Float angle argument occupies XMM1; the MS x64 leaf adapter preserves
   the three other argument slots and tail-calls the verified function. */
extern U front_call(const I*, I, U*, U);
__asm__(".text\n.globl front_call\nfront_call:\n movd %edx,%xmm1\n jmp *%r9\n");
typedef struct {
    U value;
    unsigned char tag;
    unsigned char unused[7];
} TV;
typedef I (*LuaFn)(U);
static int stackargs(U L, U *first, U *top) {
    U ci = q(L+0x20), func = q(ci);
    *top = q(L+0x10);
    *first = func+16;
    if (!func || *top<*first || *top-*first>16*512) return -1;
    return (int)((*top-*first)/16);
}
#include "travel.inc"
#include "hash_storage.inc"
#include "tutorial.inc"
/* Only the four Lua wrappers required by the live dog session remain. */
static LuaFn next_TaskCreate_GamePopupSelect, next_TaskSetNextState_Push, next_MapGetAnchorPos, next_ObjectSetPosXY;
static I hook_TaskCreate_GamePopupSelect(U l) {
    if (!dog_ready) return next_TaskCreate_GamePopupSelect(l);
    U previous = create_lua;
    create_lua = l;
    I r = next_TaskCreate_GamePopupSelect(l);
    create_lua = previous;
    if (live_dog() && dog_lua == l && !dog_id && dog_popup && r == 1) {
        U top = q(l+0x10), id = 0;
        if (top >= 16 && intarg(top-16, &id) && id && q(dog_popup+0x28) == id) {
            dog_id = id;
            rd(dog_popup+0x310, dog_layer, sizeof dog_layer);
        } else api->Log(mod, "Fast Travel: dog task identity mismatch; script guard remains active.");
    }
    return r;
}
static I hook_TaskSetNextState_Push(U l) {
    if (!dog_ready) return next_TaskSetNextState_Push(l);
    U first = 0, top = 0, parent = 0, child = 0;
    int n = stackargs(l, &first, &top);
    if (live_dog() && l == dog_lua && n == 2 && intarg(first, &parent) && intarg(first+16, &child) && child == dog_id) {
        dog_parent = parent;
    }
    return next_TaskSetNextState_Push(l);
}
static I hook_MapGetAnchorPos(U l) {
    if (!dog_ready) return next_MapGetAnchorPos(l);
    int use = live_dog() && dog.released && dog.decision == CH_CUSTOM && dog.arrival_approval && dog.reads >= 2 && l == dog_lua;
    if (use)anchor_scope++;
    I r = next_MapGetAnchorPos(l);
    if (use)anchor_scope--;
    return r;
}
static I hook_ObjectSetPosXY(U l) {
    if (!dog_ready) return next_ObjectSetPosXY(l);
    U first = 0, top = 0, id = 0;
    int n = stackargs(l, &first, &top);
    if (live_dog() && n >= 2 && intarg(first, &id) && id == dog_player) {
        if (!dog.released || dog.decision == CH_CANCEL || (dog.decision == CH_CUSTOM && (!dog.arrival_approval || !dog.redirected || l != dog_lua))) {
            api->Log(mod, "Fast Travel: unexpected player warp blocked.");
            return 0;
        }
        dog.warp_seen = 1;
    }
    return next_ObjectSetPosXY(l);
}
static bool install(const char *name, U rva, void *detour, void **original) {
    bool ok = api->CreateHook(mod, (void*)(base+rva), detour, original);
    if (ok)hooks_ok++;
    else {
        hooks_failed++;
        api->Log(mod, name);
    }
    return ok;
}
/* Native inventory HUD consumes custom help text and visibility separately.
   Refresh only at the selected-slot visibility update; native help wins. */
static void (*hud_next)(U, U);
static void (*hud_update_next)(U, U, U);
static U hud_owned_component;
static int hud_enabled;
static U hud_acquire(void) {
    U h = 0;
    U root = q(base+RVA_UiTaskRoot);
    if (root)((U(*)(U, U*))(base+0x102610))(root, &h);
    return h == ~15ULL ? 0:h;
}
static void hud_release(U h) {
    if (h && i32(h+24) && __atomic_fetch_sub((I*)(uintptr_t)(h+24), 1, __ATOMIC_SEQ_CST) == 1)((void(*)(U, I))q(q(h)))(h, 1);
}
static U hud_component(U h) {
    return h ? q(q(h+0x200)+0x30):0;
}
static void hud_hook(U a, U b) {
    hud_owned_component = 0;
    hud_next(a, b);
}
static int hud_is_bury(U c) {
    const char *label = ft_text(FT_TEXT_BURY);
    size_t length = ft_text_length(label);
    char bytes[128];
    if (!length || length>sizeof bytes || q(c+0xb8) != length || !rd(q(c+0xb0), bytes, length)) return 0;
    for (size_t i = 0; i<length; i++) if (bytes[i] != label[i]) return 0;
    return 1;
}
static void hud_write(const char *text) {
    U str[6] = {0};
    ((U(*)(U, const char*))(base+0x691960))((U)(uintptr_t)str, text);
    hud_next(0, (U)(uintptr_t)str);
}
static int hud_eligible(void) {
    U mgr = q(base+RVA_PadManager);
    return same_save() && english_ui() && bridge_ready() && api->PlayerInField() && api->GameFocused() && mgr && b8(mgr+0x39e) && !b8(mgr+0x2f8) && !q(mgr+0x310) && selected_bone() && !flag(saveptr(), 201) && !dog.active && !list_task && !confirm_open && !pending_bury && !pending_marker && !burial_phase && !manage_pending && !aim_active && dest_count<DEST_MAX && owns_spade();
}
static void hud_update(U c, U slot, U item) {
    if (hud_enabled && (hud_owned_component || itemid(q(item)) == BONE)) {
        U h = hud_acquire();
        if (c && c == hud_component(h)) {
            int ours = hud_owned_component == c && hud_is_bury(c);
            int eligible = itemid(q(item)) == BONE && hud_eligible();
            if (eligible && (ours || (!q(c+0xb8) && !b8(c+0xdc)))) {
                hud_write(ft_text(FT_TEXT_BURY));
                hud_owned_component = c;
            } else if (!eligible && ours) {
                hud_write("");
                *(unsigned char*)(uintptr_t)(c+0xdc) = 0;
                hud_owned_component = 0;
            } else if (!ours)hud_owned_component = 0;
        }
        hud_release(h);
    }
    hud_update_next(c, slot, item);
}
static void on_event(CanopyEvent e, void *user) {
    (void)user;
    if (!dog_ready) return;
    if (e == CANOPY_EVENT_SAVE_LOADED || e == CANOPY_EVENT_FIELD_ENTER)loaded = 1;
    if (e == CANOPY_EVENT_FIELD_LEAVE || e == CANOPY_EVENT_TITLE_SCREEN || e == CANOPY_EVENT_SAVE_LOADED) {
        hud_owned_component = 0;
    }
    if (e == CANOPY_EVENT_FIELD_LEAVE) {
        aim_abort();
        cached_save = cached_map = 0;
    }
    if (e == CANOPY_EVENT_TITLE_SCREEN || e == CANOPY_EVENT_SAVE_LOADED) {
        reset_session();
        registry_ok = registry_fault = 0;
        tutorial_seen = 0;
        tips_frames = 0;
        if (e == CANOPY_EVENT_TITLE_SCREEN) {
            loaded = 0;
            pending_valid = pending_seen = 0;
        } else restore_registry();
    }
}
static void on_frame(void *user) {
    (void)user;
    if (!dog_ready) return;
    ++frame_no;
    session_frame();
    availability_tick();
    tutorial_tick();
    if (!api->PlayerInField()) return;
    loaded = 1;
}
static void on_exit(void *user) {
    (void)user;
    if (!dog_ready) return;
    aim_abort();
}
CANOPY_MOD_MANIFEST("FastTravelDiagnostics", FT_EN_MOD_TITLE, "Andreas Machado", CANOPY_VERSION(1, 0, 1), 4, NULL, 0);
CANOPY_MOD_EXPORT bool CanopyModInit(const CanopyApi *a) {
    if (!a || a->version<4 || !CANOPY_HAS(a, GameBuild) || !CANOPY_HAS(a, Log) || !CANOPY_HAS(a, GameBase) || !CANOPY_HAS(a, RegisterMod) || !CANOPY_HAS(a, CreateHook) || !CANOPY_HAS(a, PlayerInField) || !CANOPY_HAS(a, GameFocused) || !CANOPY_HAS(a, Pressed) || !CANOPY_HAS(a, OnFrame) || !CANOPY_HAS(a, OnEvent) || !CANOPY_HAS(a, ShowYesNo) || !CANOPY_HAS(a, ShowToast)) return false;
    if (a->GameBuild() != BUILD) {
        a->Log(CANOPY_NO_MOD, "Fast Travel: game build mismatch; native hooks not installed.");
        return false;
    }
    api = a;
    base = a->GameBase();
    if (!base || !preflight()) {
        a->Log(CANOPY_NO_MOD, "Fast Travel: game image or native RVA preflight failed; no hooks installed.");
        return false;
    }
    static const CanopyText title = {.english = FT_EN_MOD_TITLE};
    mod = a->RegisterMod("FastTravelDiagnostics", &title);
    if (mod<0) return false;
    bool ok = true;
    /* Install all dependencies before enabling any feature. */
    ok = install("dog_popup", RVA_PopupSelectCtor, popup, (void**)&next_popup) && ok;
    ok = install("dog_home_callback", RVA_HomeCallback, dog_second, (void**)&next_second) && ok;
    ok = install("dog_elsewhere_callback", RVA_ElsewhereCallback, dog_first, (void**)&next_first) && ok;
    ok = install("dog_back", RVA_BackCallback, dog_back, (void**)&next_back) && ok;
    ok = install("flag_rpc", RVA_GameGetFlag, rpc, (void**)&next_rpc) && ok;
    ok = install("TaskCreate_GamePopupSelect", RVA_TaskCreate_GamePopupSelect, hook_TaskCreate_GamePopupSelect, (void**)&next_TaskCreate_GamePopupSelect) && ok;
    ok = install("TaskSetNextState_Push", RVA_TaskSetNextState_Push, hook_TaskSetNextState_Push, (void**)&next_TaskSetNextState_Push) && ok;
    ok = install("dog_wait_poll", RVA_WaitPoll, wait_poll, (void**)&next_wait) && ok;
    ok = install("MapGetAnchorPos", RVA_MapGetAnchorPos, hook_MapGetAnchorPos, (void**)&next_MapGetAnchorPos) && ok;
    ok = install("anchor_resolve", RVA_AnchorResolve, anchor_resolve, (void**)&next_anchor) && ok;
    ok = install("ObjectSetPosXY", RVA_ObjectSetPosXY, hook_ObjectSetPosXY, (void**)&next_ObjectSetPosXY) && ok;
    ok = install("walk", RVA_PlayerWalkUpdate, walk, (void**)&next_walk) && ok;
    ok = install("item_command", RVA_ItemCommand, cmd, (void**)&next_cmd) && ok;
    ok = install("item_help", RVA_ItemHelpText, item_help, (void**)&next_item_help) && ok;
    ok = install("burial_screen_fade", RVA_ScreenFade, fade_hook, (void**)&next_fade) && ok;
    if (!a->OnEvent(mod, on_event, NULL)) {
        ok = false;
        a->Log(mod, "EVENT_CALLBACK_FAILED");
    }
    if (CANOPY_HAS(a, OnExit))a->OnExit(mod, on_exit, NULL);
    if (!a->OnFrame(mod, on_frame, NULL)) {
        ok = false;
        a->Log(mod, "FRAME_CALLBACK_FAILED");
    }
    ok = install("hash_submit", 0x475fd0, hp_submit, (void**)&hp_submit_next) && ok;
    ok = install("hash_load", 0x47e190, hp_load, (void**)&hp_load_next) && ok;
    hud_enabled = ok && install("HUD_HELP", 0x0fe070, hud_hook, (void**)&hud_next) && install("HUD_UPDATE", 0x52ebe0, hud_update, (void**)&hud_update_next);
    dog_ready = ok;
    if (!ok)a->Log(mod, "FAST_TRAVEL_DISABLED: dependency failed; installed hooks pass through, Fast Travel gameplay actions disabled.");
    char l[240], *p = cat(l, "Fast Travel 1.0.1 started; native hooks installed=");
    p = num(p, hooks_ok);
    p = kv(p, " failed=", hooks_failed);
    p = kv(p, " travel_enabled=", dog_ready);
    *p = 0;
    api->Log(mod, l);
    return true;
}
