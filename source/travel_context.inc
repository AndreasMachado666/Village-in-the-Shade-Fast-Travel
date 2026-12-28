/* Custom destinations; native dog script remains owner
   of its animation, map refresh, camera and event cleanup. */
#include "travel_state.h"
#define BONE 150030ULL
#define MAGIC 0x465434ULL
#define BRIDGE_PROTOCOL 2ULL
#define BRIDGE_MAX_AGE 12ULL
#define WORLD 100000001ULL
#define DEST_MAX 5
#define GROUND_EXCLUDED (0x400000000ULL|0x20ULL|0x47000000000ULL|0x47ULL)
typedef U (*Call2)(U, U);
typedef U (*Call3)(U, U, U);
typedef U (*Call4)(U, U, U, U);
typedef U (*Call6)(U, U, U, U, U, U);
typedef void (*OneVoid)(U);
typedef U (*PopupCtor)(U, U, U, U, U, U, U, U);
typedef I *(*AnchorFn)(I*, U, I, U);
typedef struct {
    U land, arrival_land;
    I mound[4], arrival[4];
    char name[129];
} Destination;
static Destination dests[DEST_MAX];
static int dest_count;
static U dest_save, requested_land, requested_save, cached_land, cached_frame;
static I pending_xy[4];
static U cached_save, cached_map;
static int cached_collision = -1, cached_indoor = -1, walking, pending_bury, confirm_open, pending_marker;
static int pending_reason;
static U bridge_save, bridge_map, bridge_frame, unavailable_since;
static unsigned availability_warned;
static U interaction_land, interaction_save, interaction_map;
static int burial_sound_pending, recovery_mode;
static const char *deferred_toast, *critical_toast;
static U list_task;
enum MenuKind {
    MENU_NONE, MENU_NAME, MENU_DEST, MENU_PARENT, MENU_MANAGE
};
static int menu_kind, menu_seen, list_selected = -1;
enum BurialPhase {
    B_IDLE, B_QUEUED, B_BLACK, B_SOUND, B_NAME, B_RETURN
};
static int burial_phase, fade_done, rename_mode, manage_pending;
static U burial_epoch, fade_token, phase_frame, burial_map, burial_screen, owned_pad, manage_land;
static I burial_origin[4], request_origin[4];
static U request_map;
static int duplicate_land(U land);
static int land_index(U land) {
    for (int i = 0; i<dest_count; i++) if (dests[i].land == land) return i;
    return -1;
}
static U list_vt[4], string_vt;
static U dog_popup, dog_id, dog_lua, create_lua, dog_save, dog_player, dog_parent;
static U dog_layer[4], dog_a, dog_b, dog_begin_frame;
static int anchor_scope;
static U bury_last_press;
static U aim_save, aim_map, aim_owner, aim_mask, aim_visual, aim_land;
static int aim_slot, aim_active, aim_color = -1;
static DogState dog;
static I dog_dest_xy[4];
static LuaFn next_rpc;
static Call2 next_walk;
static Call3 next_cmd;
static PopupCtor next_popup;
static OneVoid next_second, next_first, next_back, next_wait;
static AnchorFn next_anchor;
static void warn(const char *s) {
    api->Log(mod, s);
}
static int intarg(U a, U *out) {
    TV v = {0};
    if (!rd(a, &v, 16) || v.tag != 3) return 0;
    *out = v.value;
    return 1;
}
static int exact_text(U ptr, const char *want) {
    if (!ptr) return 0;
    for (unsigned i = 0; i<128; i++) {
        unsigned char c = b8(ptr+i);
        if (c != (unsigned char)want[i]) return 0;
        if (!c) return 1;
    }
    return 0;
}
static int registry_ok, registry_fault;
static int same_owner(void) {
    return loaded && dest_save && dest_save == saveptr();
}
static int same_save(void) {
    return registry_ok && same_owner();
}
#include "native_language.inc"
static void bridge_invalidate(void) {
    bridge_save = bridge_map = bridge_frame = 0;
    cached_save = cached_map = 0;
}
static int bridge_session_matches(void) {
    return bridge_save && bridge_map && bridge_save == saveptr() && bridge_map == mapinfo();
}
static int bridge_ready(void) {
    return bridge_session_matches() && frame_no >= bridge_frame && frame_no-bridge_frame <= BRIDGE_MAX_AGE;
}
static int live_dog(void) {
    return dog.active && loaded && dog_save && dog_save == saveptr();
}
static U area_of(const I *pos) {
    U ctx = q(mapinfo()+0x30), table = q(ctx+0x568);
    return table ? ((Query64)(base+RVA_AreaQuery))(table, pos):0;
}
static int player_pos(I *pos) {
    U ent = q(playerunit()+8);
    return ent && rd(ent+0x230, pos, 16) && fp_ok(pos[0]) && fp_ok(pos[1]);
}
static int selected_bone(void) {
    U s = saveptr();
    return s && selection(s, i32(s+0x33b0), 30, 0x32c0) == BONE;
}
#include "persistence.inc"
