static int soft(I f) {
    return f == 1 || f == 3 || f == 9 || f == 10 || f == 32 || f == 34 || f == 37;
}
static U region_at(U ctx, const I *pos) {
    U table = q(ctx+0x548);
    return table ? ((Query64)(base+RVA_RegionAtPos))(table, pos):0;
}
static int terrain_available(U ctx, const I *pos) {
    U region = region_at(ctx, pos);
    if (!region) return 0;
    U resource = q(((Call2)(base+RVA_RegionLookup))(ctx, region)), data = q(resource+0x180);
    if (!data || !b8(data+0xdb9) || !q(data+0xd20)) return 0;
    I direction = 0;
    U entry = ((Call3)(base+RVA_TerrainEntry))(q(data+0xd20), (U)(uintptr_t)&direction, (U)(uintptr_t)pos);
    return entry != 0 && direction<4;
}
static int tile_free(U land, const I *pos) {
    U map = mapinfo(), ctx = q(map+0x30);
    U empty[8] = {0};
    if (!map || !ctx || !q(ctx+0x860) || !terrain_available(ctx, pos)) return 0;
    U occupant = ((Call3)(base+RVA_TileOccupant))(map, land, (U)(uintptr_t)empty);
    return !occupant;
}
static int terrain_ok(const I *pos) {
    U ctx = q(mapinfo()+0x30);
    if (!ctx || !fp_ok(pos[0]) || !fp_ok(pos[1]) || area_of(pos) != WORLD || !terrain_available(ctx, pos)) return 0;
    U flags = ((Query64)(base+RVA_GroundFlags))(ctx, pos);
    return soft(((Query32)(base+RVA_FootSurface))(ctx, pos)) && !(flags&GROUND_EXCLUDED);
}
static int destination_valid(const Destination *d) {
    U ctx = q(mapinfo()+0x30);
    return ctx && d->land && d->land%1000000 && ((LandFn)(base+RVA_LandFromPosition))(d->arrival) == d->land && d->land == d->arrival_land && fp_ok(d->arrival[0]) && fp_ok(d->arrival[1])
    && area_of(d->arrival) == WORLD && region_at(ctx, d->arrival) != 0;
}
static int arrival_ok(const Destination *d) {
    return destination_valid(d) && terrain_ok(d->arrival);
}
static int valid_selected(void) {
    return live_dog() && same_save() && dog.selected >= 0 && dog.selected<dest_count && destination_valid(&dests[dog.selected]);
}
static int interaction_allowed(U land, U id) {
    if (!same_save() || !api->PlayerInField() || !api->GameFocused() || !land || !id || dog.active || aim_active || list_task || confirm_open || pending_bury || pending_marker || burial_phase || manage_pending || interaction_land || flag(saveptr(), 201)) return 0;
    U unit = playerunit(), t = q(unit+0x4a0), mgr = q(base+RVA_PadManager);
    if (!unit || (t && t != id) || !mgr || !b8(mgr+0x39e) || b8(mgr+0x2f8) || q(mgr+0x310)) return 0;
    int i = land_index(land);
    I pos[4];
    if (i<0 || !player_pos(pos) || !terrain_available(q(mapinfo()+0x30), dests[i].mound) || area_of(pos) != WORLD) return 0;
    int64_t dx = milli(pos[0])-milli(dests[i].mound[0]), dy = milli(pos[1])-milli(dests[i].mound[1]);
    return dx >= -90000 && dx <= 90000 && dy >= -90000 && dy <= 90000 && dx*dx+dy*dy <= 8100000000LL;
}
/* Run the same collision query as MapIsCollisionArea, only in the
   matching native dog Lua call, where its script TLS context is live.
   Fail closed if the live player/collision prerequisites cannot be verified. */
static void set_native_choice(int yes);
static int native_arrival_check(void) {
    if (!valid_selected()) return -1;
    I from[4];
    U coverage = q(mapinfo()+0x30);
    Destination *d = &dests[dog.selected];
    if (!player_pos(from) || !coverage) return -1;
    U src = region_at(coverage, from), dst = region_at(coverage, d->arrival);
    if (!src || !dst) return -1;
    if (src != dst && !terrain_available(coverage, d->arrival)) {
        /* Registered, validated on burial. Remote collision still unverified. */
        return 2;
    }
    if (!arrival_ok(d) || !tile_free(d->arrival_land, d->arrival)) return -1;
    if (src != dst) {
        return 2;
    }
    U map = mapinfo(), ctx = q(map+0x30), ent = q(playerunit()+8);
    if (!map || !ctx || !q(ctx+0x860) || !ent || !dog_player || dog_player>0x7fffffff || q(ent+0x28) != dog_player) return -1;
    U comp = ((ComponentFn)(base+RVA_FindCollisionComponent))(ent);
    U begin = q(comp+0x248), end = q(comp+0x250);
    if (!begin || end <= begin || end-begin>0x800 || (end-begin)%8) return -1;
    U body = q(begin);
    if (!body || !q(body+0x328)) return -1;
    I pos[4] __attribute__((aligned(16)));
    for (int i = 0; i<4; i++)pos[i] = dests[dog.selected].arrival[i];
    U blocked = ((U(*)(U, const I*, I))(base+RVA_NativeCollisionQuery))(map, pos, (I)dog_player);
    return blocked == 0 ? 1:0;
}
