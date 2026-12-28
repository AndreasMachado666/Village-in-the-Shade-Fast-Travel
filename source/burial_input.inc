static void fallback_input(void);
static U walk(U t, U a) {
    if (!dog_ready) return next_walk(t, a);
    walking++;
    U r = next_walk(t, a);
    fallback_input();
    walking--;
    return r;
}
static void (*next_item_help)(U, U);
static void item_help(U capture, U out) {
    next_item_help(capture, out);
    if (!dog_ready || !capture || !out) return;
    U item = q(q(q(capture)+0x68));
    if (!item || q(item) != BONE || !english_ui()) return;
    U s = saveptr(), status = q(s+0x32b8), name = q(status+0x428), n = q(status+0x430);
    if (!s || !name || !n || n>128 || !q(out+8)) return;
    char dogname[129] = {0};
    if (!rd(name, dogname, (size_t)n)) return;
    for (U i = 0; i<n; i++) if ((unsigned char)dogname[i]<32 || dogname[i] == '<' || dogname[i] == '>' || dogname[i] == '&') return;
    char line[180];
    if (!ft_format_dog(line, sizeof line, FT_TEXT_ITEM_HELP, dogname)) return;
    U len = ft_text_length(line), old = q(out+0x10), cut = old;
    if (old>8192) return;
    U original = q(out+8);
    const char *needle = native_bone_help_marker();
    size_t needle_len = ft_text_length(needle);
    for (U i = 0; i+needle_len <= old; i++) {
        unsigned j = 0;
        while (j<needle_len) {
            unsigned char c = b8(original+i+j);
            if (c >= 'A' && c <= 'Z')c += 32;
            if (c != (unsigned char)needle[j]) break;
            j++;
        }
        if (j == needle_len) {
            cut = i;
            break;
        }
    }
    /* If the native English phrase has changed, replace its final nonempty
       <br>-delimited line, rather than adding a fourth line. */
    if (cut == old) {
        U last = 0;
        for (U i = 0; i+4<old; i++) if (b8(original+i) == '<' && b8(original+i+1) == 'b' && b8(original+i+2) == 'r' && b8(original+i+3) == '>')last = i+4;
        if (last)cut = last;
        else if (old >= 4 && b8(original+old-4) == '<')cut = old;
        else return;
    }
    if (cut+len+1>9000) return;
    ((Call3)(base+RVA_StringReserve))(out, cut+len+1, 1);
    U buf = q(out+8), capacity = q(out+0x18);
    if (!buf || capacity<cut+len+1) return;
    for (U i = 0; i <= len; i++)*(char*)(uintptr_t)(buf+cut+i) = line[i];
    *(U*)(uintptr_t)(out+0x10) = cut+len;
}
static int target(U *land, I *pos, I *arrival) {
    U m = mapinfo(), ctx = q(m+0x30), unit = playerunit(), body = q(unit+0x430), ent = q(unit+8);
    if (!ctx || !body || !ent || !rd(body+0xf0, arrival, 16) || !fp_ok(arrival[0]) || !fp_ok(arrival[1])) return 1;
    I face = i32(body+0x100);
    U scratch[8] = {0};
    if (!fp_ok(face)) return 1;
    *land = front_call(arrival, face, scratch, base+RVA_FrontLand);
    if (!*land) return 2;
    ((LandPosFn)(base+RVA_PositionFromLand))(pos, *land);
    if (!fp_ok(pos[0]) || !fp_ok(pos[1]) || area_of(pos) != WORLD) return 3;
    if (same_save() && duplicate_land(*land)) return 8;
    if (!terrain_available(ctx, pos)) return 9;
    I foot = ((Query32)(base+RVA_FootSurface))(ctx, pos);
    U flags = ((Query64)(base+RVA_GroundFlags))(ctx, pos);
    int reason = 0;
    if (!soft(foot))reason = 4;
    else if (flags&GROUND_EXCLUDED)reason = 5;
    else if (cached_save != saveptr() || cached_map != m || cached_frame+2<frame_no || cached_land != *land || cached_collision<0 || cached_indoor<0)reason = 6;
    else if (cached_indoor)reason = 3;
    else if (cached_collision)reason = 7;
    return reason;
}
static int duplicate_land(U land) {
    for (int i = 0; i<dest_count; i++) if (dests[i].land == land) return 1;
    return 0;
}
enum CmdGate {
    CG_INTERCEPT, CG_WALK, CG_LOAD, CG_CONFIRM, CG_PENDING,
    CG_MARKER, CG_BURIAL, CG_MANAGE, CG_LIST, CG_DOG, CG_FIELD, CG_BONE,
    CG_EVENT, CG_QUERY
};
static I cmd_gate(void) {
    if (!walking) return CG_WALK;
    if (!loaded || !registry_ok) return CG_LOAD;
    if (confirm_open) return CG_CONFIRM;
    if (pending_bury) return CG_PENDING;
    if (pending_marker) return CG_MARKER;
    if (burial_phase) return CG_BURIAL;
    if (manage_pending) return CG_MANAGE;
    if (list_task) return CG_LIST;
    if (dog.active) return CG_DOG;
    if (!api->PlayerInField()) return CG_FIELD;
    if (!selected_bone()) return CG_BONE;
    if (!same_owner() || !english_ui() || !bridge_ready()) return CG_LOAD;
    if (flag(saveptr(), 201)) return CG_EVENT;
    return CG_INTERCEPT;
}
/* Resolve the same controller bindings used by the accepted native command.
   Do not assume a particular physical button or treat a consumed press as ours. */
static U raw_pad(int slot) {
    return base+RVA_RawPadState+(U)slot*0x270;
}
static int pad_ok(int slot) {
    return slot >= 0 && slot<5 && b8(raw_pad(slot)+0x32) && !b8(raw_pad(slot)+0x3d);
}
static int arm_input(U mgr, U record, U query) {
    U def = q(q(record+0x10)), n = q(def+0x4a8);
    if (!def || q(def) != 0x3fc || !n || n>32) return 0;
    U reg = q(base+RVA_InputDataRoot);
    if (!reg) return 0;
    U table = ((U(*)(U))(base+RVA_InputDefinitionTable))(reg);
    if (!table) return 0;
    U mask = 0;
    int slot = -1;
    for (U i = 0; i<n; ++i) {
        U key = (U)(S)i32(def+0x4b0+i*16), node = 0;
        ((Call3)(base+RVA_TableFind))(table+0x58, (U)(uintptr_t)&node, (U)(uintptr_t)&key);
        if (!node || node == q(table+0x60)) continue;
        U ref = node+0x18;
        if (b8(query+0x21)) {
            U alias = 0, mapped = 0;
            ((Call3)(base+RVA_ResolveInputAlias))(mgr, (U)(uintptr_t)&alias, ref);
            if (!alias) continue;
            ((Call4)(base+RVA_RemapInput))(mgr, (U)(uintptr_t)&mapped, alias, 1);
            ref = mapped;
        }
        U leaf = q(ref);
        if (!leaf || i32(leaf+0x58) != 0 || i32(leaf+0x5c) != 0) continue;
        int idx = -1;
        U bit = ((Call3)(base+RVA_PadMask))(mgr, (U)(uintptr_t)&idx, q(leaf));
        if (!bit || !pad_ok(idx) || !(q(raw_pad(idx)+8)&bit)) continue;
        if (mask && (slot != idx || mask != bit)) return 0;
        mask = bit;
        slot = idx;
    }
    if (!mask) return 0;
    aim_mask = mask;
    aim_slot = slot;
    return 1;
}
static U cmd(U pad, U id, U query) {
    if (!dog_ready || id != 0x3fc) return next_cmd(pad, id, query);
    I gate = cmd_gate();
    if (gate) return next_cmd(pad, id, query);
    U r = next_cmd(pad, id, query);
    I active = r ? b8(r+0x80):0, count = active ? i32(r+0xbc):0xffffffff;
    if (active) {
        if (b8(query+0x28))*(I*)(uintptr_t)(r+0xbc) = ++count;
        if (!aim_active && (count<2 || b8(query+0x2a)) && frame_no != bury_last_press) {
            /* Native pad manager, not the command-owner input context. */
            U mgr = q(base+RVA_PadManager);
            if (mgr && api->GameFocused() && arm_input(mgr, r, query)) {
                bury_last_press = frame_no;
                aim_active = 1;
                aim_save = saveptr();
                aim_map = mapinfo();
                aim_owner = q(playerunit()+8);
            }
        }
    }
    return 0;
}
static void fallback_input(void) {
    if (cmd_gate() || aim_active || frame_no == bury_last_press || !api->GameFocused()) return;
    U mgr = q(base+RVA_PadManager);
    if (!mgr || !b8(mgr+0x39e) || b8(mgr+0x2f8) || q(mgr+0x310)) return;
    U b = q(mgr+0x248), e = q(mgr+0x250), record = 0;
    if (!b || e<b || (e-b)%0xc0 || e-b >= 0x18000) return;
    for (U r = b; r<e; r += 0xc0) {
        U def = q(q(r+0x10));
        if (!def) continue;
        if (q(def+0x30) == 0x416) return;
        if (q(def) == 0x3fc && b8(r+0x80) && i32(r+0xbc)<2) {
            if (record) return;
            record = r;
        }
    }
    unsigned char query[48] = {0};
    query[0x21] = 1;
    if (record && arm_input(mgr, record, (U)(uintptr_t)query)) {
        bury_last_press = frame_no;
        aim_active = 1;
        aim_save = saveptr();
        aim_map = mapinfo();
        aim_owner = q(playerunit()+8);
    }
}
static int spade(U id) {
    return id == 660081 || (id >= 660083 && id <= 660086);
}
static int owns_spade(void) {
    U s = saveptr();
    for (unsigned i = 0; i<11; i++) if (spade(selection(s, i, 11, 0x33b8))) return 1;
    for (unsigned i = 0; i<30; i++) if (spade(selection(s, i, 30, 0x32c0))) return 1;
    return 0;
}
static void aim_release_ref(U ref) {
    if (ref && ref != (U)-16 && i32(ref+0x18) && __sync_sub_and_fetch((I*)(uintptr_t)(ref+0x18), 1) == 0)
    ((Call2)(uintptr_t)q(q(ref)))(ref, 1);
}
static void aim_hide(void) {
    U v = aim_visual;
    aim_visual = 0;
    aim_land = 0;
    aim_color = -1;
    if (v) {
        U remove = q(q(v)+0xb8);
        if (remove)((Call2)(uintptr_t)remove)(v, 1);
        aim_release_ref(v);
    }
}
static void aim_abort(void) {
    aim_hide();
    aim_active = 0;
    aim_mask = 0;
    aim_save = aim_map = aim_owner = 0;
}
static int aim_display(U land, int valid) {
    if (aim_visual && aim_land == land && aim_color == valid) return 1;
    aim_hide();
    if (!land || !aim_owner) return 0;
    U marker = 0, tmp = 0;
    ((Call3)(base+RVA_TileOverlay))((U)(uintptr_t)&marker, land, valid ? 10:40);
    if (!marker || marker == (U)-16) return 0;
    ((Call3)(base+RVA_AttachVisual))(aim_owner, (U)(uintptr_t)&tmp, (U)(uintptr_t)&marker);
    aim_release_ref(tmp);
    aim_visual = marker;
    aim_land = land;
    aim_color = valid;
    return 1;
}
static int bury_eligibility(U *land, I *pos, I *arrival) {
    int reason = target(land, pos, arrival);
    if (reason) return reason;
    if (!owns_spade()) return 10;
    if (dest_count >= DEST_MAX) return 11;
    if (!terrain_ok(pos) || !tile_free(*land, pos)) return 12;
    return 0;
}
static void aim_tick(void) {
    if (!aim_active) return;
    U mgr = q(base+RVA_PadManager);
    if (!same_save() || !english_ui() || !bridge_ready() || !api->GameFocused() || !api->PlayerInField() || !mgr || !b8(mgr+0x39e) || b8(mgr+0x2f8) || q(mgr+0x310) ||
    aim_save != saveptr() || aim_map != mapinfo() || aim_owner != q(playerunit()+8) || !aim_owner ||
    !selected_bone() || flag(saveptr(), 201) || dog.active || list_task || confirm_open || burial_phase || manage_pending || !pad_ok(aim_slot)) {
        aim_abort();
        return;
    }
    U raw = raw_pad(aim_slot), land = 0;
    I pos[4] __attribute__((aligned(16))) = {0}, arr[4] __attribute__((aligned(16))) = {0};
    int held = (q(raw)&aim_mask) != 0, released = (q(raw+0x10)&aim_mask) != 0;
    int reason = bury_eligibility(&land, pos, arr);
    if (held) {
        aim_display(land, reason == 0);
        return;
    }
    /* A real up-edge and the still-current, displayed tile are required.
       Losing a controller, focus or the field cannot trigger a burial. */
    int shown = aim_visual && aim_land == land;
    int valid = shown && aim_color == 1 && reason == 0;
    aim_hide();
    aim_active = 0;
    aim_mask = 0;
    aim_save = aim_map = aim_owner = 0;
    if (!released || !valid) return;
    if (!player_pos(request_origin)) return;
    pending_bury = 1;
    pending_reason = reason;
    requested_land = land;
    requested_save = saveptr();
    request_map = mapinfo();
    for (int i = 0; i<4; i++) {
        pending_xy[i] = pos[i];
    }
}
static void bury_answer(bool yes, void *user) {
    (void)user;
    confirm_open = 0;
    if (!yes) return;
    if (!same_save() || !english_ui() || !bridge_session_matches() || requested_save != saveptr() || request_map != mapinfo() || flag(saveptr(), 201) || !selected_bone() || !terrain_ok(pending_xy) || !tile_free(requested_land, pending_xy)) {
        deferred_toast = ft_text(FT_TEXT_BURY_INVALID);
        return;
    }
    if (!owns_spade()) {
        deferred_toast = ft_text(FT_TEXT_SPADE_MISSING);
        return;
    }
    if (dest_count >= DEST_MAX || duplicate_land(requested_land)) {
        deferred_toast = dest_count >= DEST_MAX ? ft_text(FT_TEXT_DESTINATION_LIMIT):ft_text(FT_TEXT_DESTINATION_EXISTS);
        return;
    }
    if (!player_pos(burial_origin) || request_map != mapinfo() || burial_origin[0] != request_origin[0] || burial_origin[1] != request_origin[1]) {
        return;
    }
    burial_map = mapinfo();
    rename_mode = 0;
    pending_marker = 1;
    burial_phase = B_QUEUED;
    phase_frame = frame_no;
    ++burial_epoch;
}
/* Locate MSVC RTTI without assuming that same-named vtables have one address. */
