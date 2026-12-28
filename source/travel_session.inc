static void reset_session(void) {
    aim_abort();
    cached_save = cached_map = 0;
    bridge_invalidate();
    unavailable_since = 0;
    availability_warned = 0;
    U old_task = list_task;
    list_task = 0;
    menu_kind = MENU_NONE;
    menu_seen = 0;
    if (old_task)release_task(old_task);
    unlock_player();
    interaction_land = interaction_save = interaction_map = 0;
    burial_sound_pending = 0;
    recovery_mode = 0;
    ++burial_epoch;
    fade_token = 0;
    burial_phase = B_IDLE;
    burial_screen = 0;
    manage_pending = rename_mode = 0;
    dest_count = 0;
    dest_save = 0;
    pending_marker = 0;
    cached_frame = 0;
    cached_land = 0;
    cached_collision = -1;
    cached_indoor = -1;
    pending_bury = 0;
    confirm_open = 0;
    list_task = 0;
    menu_kind = MENU_NONE;
    menu_seen = 0;
    dog = (DogState) {
        0
    };
    dog_popup = dog_id = dog_lua = dog_save = dog_parent = 0;
    anchor_scope = 0;
    deferred_toast = 0;
    critical_toast = 0;
    bury_last_press = 0;
}
/* 0.3.0 visible-button test established the affirmative callback
   466a70 is Home; negative callback 466f60 is Elsewhere. */
static void parent_cancel(U self, U ignored) {
    (void)ignored;
    if (live_dog() && q(self+8) == dog_popup && !dog.released && dog.decision == CH_NONE) {
        dog.decision = CH_CANCEL;
    }
}
static void enable_parent_cancel(U task) {
    if (!task || q(task+0x770)) return;
    init_vt(parent_cancel_vt, (U)(uintptr_t)parent_cancel);
    *(U*)(uintptr_t)(task+0x738) = (U)(uintptr_t)parent_cancel_vt;
    *(U*)(uintptr_t)(task+0x740) = task;
    *(U*)(uintptr_t)(task+0x770) = task+0x738;
}
static U popup(U t, U vec, U yes, U no, U ycb, U ncb, U a, U b) {
    if (!dog_ready) return next_popup(t, vec, yes, no, ycb, ncb, a, b);
    U begin = q(vec), end = q(vec+8);
    if (dog_ready && create_lua && same_save() && english_ui() && dest_count>0 && !dog.active && !list_task && !burial_phase && !confirm_open && !pending_bury && !manage_pending && begin && end == begin+0x28 && native_whistle_dialogue(q(begin+8))) {
        U msg[5];
        if (rd(begin, msg, 40)) {
            const char *prompt = ft_text(FT_TEXT_WHISTLE_PROMPT);
            msg[1] = (U)(uintptr_t)prompt;
            msg[2] = ft_text_length(prompt);
            msg[3] = 0;
            msg[4] = 2;
            U vv[3] = {(U)(uintptr_t)msg, (U)(uintptr_t)msg+40, (U)(uintptr_t)msg+40};
            U result = next_popup(t, (U)(uintptr_t)vv, (U)(uintptr_t)ft_text(FT_TEXT_HOME), (U)(uintptr_t)ft_text(FT_TEXT_ELSEWHERE), ycb, ncb, a, b);
            if (result) {
                enable_parent_cancel(result);
                dog_state_begin(&dog);
                dog_popup = result;
                dog_id = 0;
                dog_lua = create_lua;
                dog_save = saveptr();
                dog_parent = 0;
                dog_player = q(q(playerunit()+8)+0x28);
                dog_a = a;
                dog_b = b;
                dog_begin_frame = frame_no;
                anchor_scope = 0;
            }
            return result;
        }
    }
    return next_popup(t, vec, yes, no, ycb, ncb, a, b);
}
static void dog_second(U f) {
    if (!dog_ready) {
        next_second(f);
        return;
    }
    U t = q(f);
    if (live_dog() && t == dog_popup && b8(t+0x709) && !b8(t+0x708) && !dog.released && dog.decision == CH_NONE) {
        dog.decision = CH_HOME;
    }
    next_second(f);
}
static void dog_first(U f) {
    if (!dog_ready) {
        next_first(f);
        return;
    }
    U t = q(f);
    if (live_dog() && t == dog_popup && b8(t+0x709) && !b8(t+0x708) && !dog.released && dog.decision == CH_NONE) {
        dog.decision = CH_ELSE;
    }
    next_first(f);
}
static void dog_back(U f) {
    if (!dog_ready) {
        next_back(f);
        return;
    }
    U t = q(f);
    if (live_dog() && t == dog_popup && b8(t+0x709) && !dog.released && dog.decision == CH_NONE) {
        dog.decision = CH_CANCEL;
    }
    next_back(f);
}
static void set_native_choice(int yes) {
    if (!live_dog()) return;
    typedef void(*FlagFn)(U, I);
    ((FlagFn)(base+RVA_ClearGameFlag))(dog_save, 10);
    ((FlagFn)(base+RVA_ClearGameFlag))(dog_save, 11);
    ((FlagFn)(base+RVA_SetSaveFlag))(dog_save, yes ? 10:11);
}
static void wait_poll(U w) {
    if (!dog_ready) {
        next_wait(w);
        return;
    }
    if (!live_dog() || !dog_id || q(w+0x20) != dog_id || dog.released) {
        next_wait(w);
        return;
    }
    if (!dog.wait_seen)dog.wait_seen = 1;
    next_wait(w);
    if (!b8(w+0x18)) return;
    if (!dog.closed) {
        dog.closed = 1;
        dog_popup = 0;
        dog_state_menu_closed(&dog);
    }
    if (dog_state_can_release(&dog)) {
        if (dog.decision == CH_CUSTOM && !valid_selected()) {
            dog.decision = CH_CANCEL;
            deferred_toast = ft_text(FT_TEXT_DESTINATION_UNSAFE);
        }
        /* Custom selection does not authorize travel yet: the first
           real flag read validates in the native Lua context. */
        int yes = dog.decision == CH_HOME;
        set_native_choice(yes);
        dog.released = 1;
        return;
    }
    /* Suppress completion on this exact wait object only. Native popup
       teardown has completed; its affirmative flag must not release script. */
    *(unsigned char*)(uintptr_t)(w+0x18) = 0;
    if (flag(dog_save, 10))((void(*)(U, I))(base+RVA_ClearGameFlag))(dog_save, 10);
}
static I *anchor_resolve(I *out, U ctx, I area, U name) {
    I *ret = next_anchor(out, ctx, area, name);
    if (dog_ready && anchor_scope && live_dog() && dog.released && dog.decision == CH_CUSTOM && dog.arrival_approval && dog.reads >= 2 && area == WORLD && exact_text(name, "event_player_house_pos01") && ret) {
        ret[0] = dog_dest_xy[0];
        ret[1] = dog_dest_xy[1];
        dog.redirected = 1;
    }
    return ret;
}
static int open_parent(void) {
    if (!live_dog() || list_task || !string_vt) return 0;
    U owner = dog_owner();
    if (!owner) return 0;
    U task = ((Call3)(base+RVA_Allocate))(q(base+RVA_EngineHeap), 0x20, 0x780);
    if (!task) return 0;
    for (unsigned i = 0; i<0x780/8; i++)((U*)(uintptr_t)task)[i] = 0;
    const char *prompt = ft_text(FT_TEXT_WHISTLE_PROMPT);
    U msg[5] = {string_vt, (U)(uintptr_t)prompt, ft_text_length(prompt), 0, 2}, vv[3] = {(U)(uintptr_t)msg, (U)(uintptr_t)msg+40, (U)(uintptr_t)msg+40};
    U yes[8] = {0}, no[8] = {0};
    init_vt(noop_vt, (U)(uintptr_t)fun_noop);
    yes[0] = (U)(uintptr_t)noop_vt;
    yes[7] = (U)(uintptr_t)yes;
    no[0] = (U)(uintptr_t)noop_vt;
    no[7] = (U)(uintptr_t)no;
    U result = next_popup(task, (U)(uintptr_t)vv, (U)(uintptr_t)ft_text(FT_TEXT_HOME), (U)(uintptr_t)ft_text(FT_TEXT_ELSEWHERE), (U)(uintptr_t)yes, (U)(uintptr_t)no, dog_a, dog_b);
    if (!result) return 0;
    if (dog_layer[0] == 1) {
        for (int i = 0; i<4; i++)*(U*)(uintptr_t)(result+0x310+i*8) = dog_layer[i];
    }
    enable_parent_cancel(result);
    dog_popup = result;
    dog.decision = CH_NONE;
    if (!attach_task(result, owner, MENU_PARENT)) return 0;
    return 1;
}
static void dog_frame(void) {
    if (!live_dog()) return;
    if (dog.released) {
        if (api->PlayerInField() && !flag(dog_save, 201)) {
            dog.active = 0;
            dog_popup = dog_id = dog_lua = dog_parent = 0;
            anchor_scope = 0;
        }
        return;
    }
    if (api->PlayerInField() && !flag(dog_save, 201) && frame_no-dog_begin_frame>60) {
        warn("Fast Travel: dog session cancelled before release.");
        dog.active = 0;
        dog_popup = dog_id = dog_lua = dog_parent = 0;
        return;
    }
    if (!dog.closed || !dog.wait_seen) return;
    if (list_task) return;
    if (dog.screen == SC_LIST) {
        if (!open_list()) {
            warn("Fast Travel: destination list could not be opened; travel cancelled.");
            dog_state_validate(&dog, 0);
        }
    } else if (dog.screen == SC_REOPEN) {
        if (!open_parent()) {
            warn("Fast Travel: whistle menu could not be reopened; travel cancelled.");
            dog_state_validate(&dog, 0);
        }
    } else if (dog.screen == SC_VALIDATING) {
        int valid = valid_selected();
        dog_state_validate(&dog, valid);
        if (!valid) {
            warn("Fast Travel: destination validation failed.");
            deferred_toast = ft_text(FT_TEXT_DESTINATION_UNSAFE);
        }
    }
}
static void session_frame(void) {
    if (list_task) {
        I ref = i32(list_task+0x18);
        if (ref>1)menu_seen = 1;
        if (ref == 1) {
            U t = list_task;
            int kind = menu_kind, seen = menu_seen;
            list_task = 0;
            menu_kind = MENU_NONE;
            menu_seen = 0;
            release_task(t);
            if (kind == MENU_NAME) {
                if (pending_marker) {
                    pending_marker = 0;
                }
                if (burial_sound_pending) {
                    burial_sound_pending = 0;
                    start_confirmed_sound();
                } else return_fade();
            }
            if (kind == MENU_MANAGE) {
                manage_pending = seen ? list_selected+1:0;
            }
            if (kind == MENU_DEST && live_dog()) {
                if (!seen) {
                    warn("Fast Travel: destination menu attachment failed.");
                    dog_state_validate(&dog, 0);
                }
                else {
                    dog_state_list_closed(&dog, list_selected);
                }
            }
            if (kind == MENU_PARENT && live_dog()) {
                dog_popup = 0;
                if (!seen)dog_state_validate(&dog, 0);
                else dog_state_menu_closed(&dog);
            }
        }
    }
    aim_tick();
    burial_tick();
    dog_frame();
    if (!loaded || !api->PlayerInField() || dog.active) return;
    if (critical_toast) {
        if (api->ShowToast(mod, critical_toast)) {
            critical_toast = 0;
            deferred_toast = 0;
        }
    }
    else if (deferred_toast) {
        api->ShowToast(mod, deferred_toast);
        deferred_toast = 0;
    }
    if (burial_phase) return;
    if (interaction_land) {
        U land = interaction_land, sv = interaction_save, mp = interaction_map;
        interaction_land = interaction_save = interaction_map = 0;
        if (sv == saveptr() && mp == mapinfo() && same_save() && duplicate_land(land) && !flag(saveptr(), 201) && !list_task && !manage_pending && !aim_active && !confirm_open && !pending_bury) {
            manage_land = land;
            if (!open_list_kind(1))warn("Fast Travel: destination management menu unavailable.");
        }
        return;
    }
    if (manage_pending && !list_task) {
        int action = manage_pending;
        manage_pending = 0;
        int idx = land_index(manage_land);
        if (idx >= 0 && registry_ok && same_save() && !flag(saveptr(), 201)) {
            if (action == 1 && player_pos(burial_origin)) {
                requested_save = saveptr();
                burial_map = mapinfo();
                rename_mode = 1;
                pending_marker = 1;
                ++burial_epoch;
                burial_phase = B_QUEUED;
                phase_frame = frame_no;
            } else if (action == 2 && player_pos(burial_origin)) {
                requested_save = saveptr();
                burial_map = mapinfo();
                recovery_mode = 1;
                ++burial_epoch;
                burial_phase = B_QUEUED;
                phase_frame = frame_no;
            }
        }
        return;
    }
    if (!flag(saveptr(), 201) && pending_bury && !confirm_open) {
        pending_bury = 0;
        if (!same_save() || !english_ui() || !bridge_ready() || requested_save != saveptr() || request_map != mapinfo() || pending_reason || !selected_bone() || !terrain_ok(pending_xy) || !tile_free(requested_land, pending_xy)) {
            api->ShowToast(mod, ft_text(FT_TEXT_BURY_INVALID));
            return;
        }
        if (!owns_spade()) {
            api->ShowToast(mod, ft_text(FT_TEXT_SPADE_MISSING));
            return;
        }
        if (dest_count >= DEST_MAX || duplicate_land(requested_land)) {
            api->ShowToast(mod, dest_count >= DEST_MAX ? ft_text(FT_TEXT_DESTINATION_LIMIT):ft_text(FT_TEXT_DESTINATION_EXISTS));
            return;
        }
        confirm_open = 1;
        if (!api->ShowYesNo(mod, ft_text(FT_TEXT_BURY_CONFIRM), bury_answer, 0)) {
            confirm_open = 0;
            warn("Fast Travel: burial confirmation unavailable.");
        }
    }
}
/* Warn once per save when a relevant player action is unavailable.
   Do not warn during modal/event transitions or abort existing recovery. */
static void availability_tick(void) {
    if (frame_no%30) return;
    if (!same_save() || !api->PlayerInField() || !api->GameFocused() || flag(saveptr(), 201) ||
    dog.active || list_task || confirm_open || aim_active || burial_phase || manage_pending || pending_bury || pending_marker || critical_toast || deferred_toast) {
        unavailable_since = 0;
        return;
    }
    if (!dest_count && !selected_bone()) {
        unavailable_since = 0;
        return;
    }
    if (!english_ui()) {
        if (!(availability_warned&4)) {
            availability_warned |= 4;
            warn("Fast Travel: unsupported or unreadable game language; new burial and custom whistle travel disabled.");
        }
        if (!(availability_warned&1) && api->ShowToast(mod, ft_text(FT_TEXT_LANGUAGE_UNSUPPORTED)))availability_warned |= 1;
    }
    if (bridge_ready()) {
        unavailable_since = 0;
        return;
    }
    if (!unavailable_since)unavailable_since = frame_no;
    if (frame_no-unavailable_since >= 120) {
        if (!(availability_warned&8)) {
            availability_warned |= 8;
            warn("Fast Travel: compatible Lua heartbeat missing; new burial disabled.");
        }
        if (!(availability_warned&2) && api->ShowToast(mod, ft_text(FT_TEXT_LUA_UNAVAILABLE)))availability_warned |= 2;
    }
}
