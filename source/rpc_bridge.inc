static void rpc_return(U l, U top, U result) {
    *(U*)(uintptr_t)top = result;
    *(unsigned char*)(uintptr_t)(top+8) = 3;
    *(U*)(uintptr_t)(l+0x10) = top+16;
}
static I rpc(U l) {
    if (!dog_ready) return next_rpc(l);
    U first = 0, top = 0, a = 0, b = 0, op = 0, v[4];
    int n = stackargs(l, &first, &top);
    if (n >= 3 && intarg(first, &a) && a == 201 && intarg(first+16, &b) && b == MAGIC && intarg(first+32, &op)) {
        U result = 0;
        /* Old Lua/DLL pairs do not negotiate this protocol. A live Lua
           frame must confirm it completed successfully before burial is enabled. */
        if (op == 0 && n == 4 && intarg(first+48, &v[0]) && v[0] == BRIDGE_PROTOCOL)result = MAGIC;
        if ((op == 8 || op == 9) && n == 4 && intarg(first+48, &v[0]) && v[0] == BRIDGE_PROTOCOL) {
            if (op == 9) {
                bridge_invalidate();
                result = 1;
            }
            else if (loaded) {
                U s = saveptr(), m = mapinfo();
                if (s && m) {
                    bridge_save = s;
                    bridge_map = m;
                    bridge_frame = frame_no;
                    result = 1;
                }
            }
        }
        if (op == 1 && n == 3 && same_save() && english_ui() && bridge_ready() && api->PlayerInField() && selected_bone() && !flag(saveptr(), 201))result = aim_active ? 2:1;
        if (op == 2 && n == 6 && bridge_ready() && intarg(first+48, &v[0]) && intarg(first+64, &v[1]) && intarg(first+80, &v[2]) && v[1] <= 1 && v[2] <= 1 && v[0]) {
            cached_save = saveptr();
            cached_map = mapinfo();
            cached_land = v[0];
            cached_collision = (int)v[1];
            cached_indoor = (int)v[2];
            cached_frame = frame_no;
            result = 1;
        }
        /* World visuals: registry is read-only except a queued native interaction. */
        if (op == 3 && n == 3)result = (dest_count>0 && same_save() && api->PlayerInField() && !dog.active && !flag(saveptr(), 201)) ? 1:0;
        if (op == 4 && n == 4 && intarg(first+48, &v[0]) && same_save() && v[0]<(U)dest_count)result = dests[v[0]].land;
        if (op == 5 && n == 4 && intarg(first+48, &v[0]) && same_save()) {
            int i = land_index(v[0]);
            I pos[4];
            U ctx = q(mapinfo()+0x30);
            if (i >= 0 && ctx && player_pos(pos) && area_of(pos) == WORLD) {
                int64_t dx = milli(pos[0])-milli(dests[i].mound[0]), dy = milli(pos[1])-milli(dests[i].mound[1]);
                if (dx >= -1800000 && dx <= 1800000 && dy >= -1800000 && dy <= 1800000 && terrain_available(ctx, dests[i].mound))result = 1;
            }
        }
        if ((op == 6 || op == 7) && n == 5 && bridge_ready() && intarg(first+48, &v[0]) && intarg(first+64, &v[1]) && interaction_allowed(v[0], v[1])) {
            result = 1;
            if (op == 7) {
                interaction_land = v[0];
                interaction_save = saveptr();
                interaction_map = mapinfo();
            }
        }
        rpc_return(l, top, result);
        return 1;
    }
    I r = next_rpc(l);
    /* Guard against an early native result, even if a wait is not observed.
       Preserve native Lua bookkeeping; replace only this script's boolean. */
    if (n == 1 && intarg(first, &a) && a == 10 && live_dog() && l == dog_lua && r == 1) {
        if (dog.released && dog.decision == CH_CUSTOM && dog.reads<2) {
            int pass = native_arrival_check();
            if (pass == 1 || pass == 2) {
                dog.arrival_approval = pass;
                set_native_choice(1);
                if (!dog.reads) {
                    for (int i = 0; i<4; i++)dog_dest_xy[i] = dests[dog.selected].arrival[i];
                }
            } else {
                dog.arrival_approval = 0;
                dog.decision = CH_CANCEL;
                set_native_choice(0);
                warn(pass == 0 ? "Fast Travel: destination collision blocked travel.":"Fast Travel: destination validation unavailable.");
                deferred_toast = pass == 0 ? ft_text(FT_TEXT_DESTINATION_UNSAFE):ft_text(FT_TEXT_DESTINATION_CHECK_FAILED);
            }
        }
        int allow = dog.released && (dog.decision == CH_HOME || (dog.decision == CH_CUSTOM && dog.arrival_approval && valid_selected()));
        U after = q(l+0x10);
        if (after >= 16) {
            *(unsigned char*)(uintptr_t)(after-8) = allow ? 17:1;
        }
        ++dog.reads;
        if (!dog.released) {
            dog.decision = CH_CANCEL;
            dog.screen = SC_FINAL;
            if (dog.reads == 1)warn("Fast Travel: early dog script read; travel cancelled.");
        }
    }
    return r;
}
