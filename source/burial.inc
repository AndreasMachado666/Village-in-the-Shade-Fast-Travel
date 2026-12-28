/* Native sound/fade sequencing. Game thread only. No Lua TLS calls. */
typedef void (*FadeFn)(U, U, I, U, U, U);
static FadeFn next_fade;
static U screen_manager(void) {
    return q(q(base+RVA_UiTaskRoot)+0x2a0);
}
static void drop_native_ref(U ref) {
    if (ref && ref != (U)-16 && i32(ref+0x18) && __sync_sub_and_fetch((I*)(uintptr_t)(ref+0x18), 1) == 0)
    ((Call2)(uintptr_t)q(q(ref)))(ref, 1);
}
static int play_dig_sound(void) {
    U mgr = q(base+RVA_SoundManager), out = 0;
    if (!mgr || !q(mgr+0x1e0)) return 0;
    U desc[28] __attribute__((aligned(16))) = {0};
    U d = ((Call4)(base+RVA_SoundLookup))(mgr, (U)(uintptr_t)desc, 1500, 0);
    int ok = 0;
    if (d == (U)(uintptr_t)desc && q(d+0xc0)) {
        U params[4] = {0xfffffffe3f800000ULL, 0x3f800000, 0, 0};
        ((U(*)(U, U, U, U, U))(base+RVA_SoundPlay))(mgr, (U)(uintptr_t)&out, 0, d, (U)(uintptr_t)params);
        ok = out && out != (U)-16;
        drop_native_ref(out);
    }
    ((OneVoid)(base+RVA_SoundDestroy))((U)(uintptr_t)desc);
    if (!ok)warn("Fast Travel: digging sound unavailable.");
    return ok;
}
static int lock_player(void) {
    U pad = q(base+RVA_PadManager);
    unsigned char locked = 0, active = 0;
    U modal = 0;
    if (!pad || !rd(pad+0x2f8, &locked, 1) || locked || !rd(pad+0x39e, &active, 1) || !active || !rd(pad+0x310, &modal, 8) || modal) return 0;
    *(unsigned char*)(uintptr_t)(pad+0x2f8) = 1;
    owned_pad = pad;
    return 1;
}
static void unlock_player(void) {
    if (owned_pad && owned_pad == q(base+RVA_PadManager) && b8(owned_pad+0x2f8))
    *(unsigned char*)(uintptr_t)(owned_pad+0x2f8) = 0;
    owned_pad = 0;
}
static void fade_complete(U self, U ignored) {
    (void)ignored;
    if (q(self+8) == fade_token && fade_token && (burial_phase == B_BLACK || burial_phase == B_RETURN))fade_done = 1;
}
static void fade_request(I color, U duration, int callback) {
    if (!burial_screen || burial_screen != screen_manager()) return;
    U params[6] = {duration, 0, 0x1b, 0, 0x3ff0000000000000ULL, 0};
    U fn[8] = {0}, out = 0;
    if (callback) {
        init_vt(fade_vt, (U)(uintptr_t)fade_complete);
        fade_token = burial_epoch*4+(color ? 1:2);
        fn[0] = (U)(uintptr_t)fade_vt;
        fn[1] = fade_token;
        fn[7] = (U)(uintptr_t)fn;
    } else fade_token = 0;
    fade_done = 0;
    next_fade(burial_screen, 6, color, (U)(uintptr_t)params, (U)(uintptr_t)fn, (U)(uintptr_t)&out);
    drop_native_ref(out);
}
static void fade_hook(U mgr, U layer, I color, U params, U fn, U out) {
    U caller = (U)(uintptr_t)__builtin_return_address(0)-base;
    if (dog_ready && burial_phase == B_NAME && menu_kind == MENU_NAME && mgr == burial_screen && layer == 6 &&
    ((color == 0x80000000u && caller == 0x425abdu) ||
    (color == 0 && (caller == 0x428d33u || caller == 0x42c8e5u || caller == 0x42d73du || caller == 0x42e4adu)))) {
        color = 0xff000000u;
    }
    next_fade(mgr, layer, color, params, fn, out);
}
static void burial_finish(void) {
    unlock_player();
    recovery_mode = 0;
    burial_sound_pending = 0;
    pending_marker = 0;
    rename_mode = 0;
    fade_token = 0;
    burial_screen = 0;
    burial_phase = B_IDLE;
}
static void return_fade(void) {
    if (!burial_phase) return;
    pending_marker = 0;
    if (!burial_screen || burial_screen != screen_manager()) {
        burial_finish();
        return;
    }
    if (!owned_pad)lock_player();
    burial_phase = B_RETURN;
    phase_frame = frame_no;
    fade_request(0, 0x4034000000000000ULL, 1);
}
__attribute__((noinline)) static void start_confirmed_sound(void) {
    if (!burial_screen || burial_screen != screen_manager()) {
        return_fade();
        return;
    }
    int locked = lock_player();
    if (!play_dig_sound() || !locked) {
        return_fade();
        return;
    }
    burial_phase = B_SOUND;
    phase_frame = frame_no;
}
static void burial_tick(void) {
    if (!burial_phase) return;
    if (burial_phase == B_QUEUED) {
        if (!burial_same() || frame_no-phase_frame>180) {
            warn("Fast Travel: burial request expired or changed.");
            burial_finish();
            return;
        }
        if (!api->PlayerInField() || list_task || confirm_open) return;
        /* Modal input may pause the Lua frame callback. Wait for live
           communication again before starting a new burial fade. */
        if (!recovery_mode && !rename_mode && (!english_ui() || !bridge_ready())) return;
        burial_screen = screen_manager();
        if (!burial_screen || !lock_player()) {
            warn("Fast Travel: player lock unavailable.");
            burial_finish();
            return;
        }
        burial_phase = B_BLACK;
        phase_frame = frame_no;
        fade_request(0xff000000u, 0x4034000000000000ULL, 1);
        return;
    }
    if (burial_screen != screen_manager() || requested_save != saveptr()) {
        warn("Fast Travel: burial session changed.");
        burial_finish();
        return;
    }
    if (burial_phase == B_RETURN) {
        if (fade_done) {
            burial_finish();
            return;
        }
        if (frame_no-phase_frame>180) {
            warn("Fast Travel: return fade timed out.");
            fade_request(0, 0x3ff0000000000000ULL, 0);
            burial_finish();
        }
        return;
    }
    if (burial_phase == B_SOUND) {
        if (frame_no-phase_frame >= 30)return_fade();
        return;
    }
    if (burial_phase == B_NAME) return;
    /* user owns native modal, including unlimited typing time */
    if (!burial_same()) {
        warn("Fast Travel: field changed during burial.");
        return_fade();
        return;
    }
    if (burial_phase == B_BLACK) {
        if (!fade_done) {
            if (frame_no-phase_frame>180) {
                warn("Fast Travel: burial fade timed out.");
                return_fade();
            }
            return;
        }
        if (recovery_mode) {
            if (complete_recovery()) {
                play_dig_sound();
                burial_phase = B_SOUND;
                phase_frame = frame_no;
            } else return_fade();
            return;
        }
        /* Native naming owns modal inputs; relinquish the field lock immediately before attach. */
        unlock_player();
        burial_phase = B_NAME;
        if (!open_name()) {
            warn("Fast Travel: name entry unavailable.");
            deferred_toast = ft_text(FT_TEXT_NAME_ENTRY_FAILED);
            return_fade();
        }
    }
}
