static int eq(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int rtti(const char *name, U *out, const I *offsets, int count) {
    U pe = base+i32(base+60);
    if (i32(pe) != 0x4550) return 0;
    U sec = pe+24+(i32(pe+20)&65535);
    unsigned ns = (i32(pe+4)>>16)&65535;
    U dat = 0, ro = 0;
    I ds = 0, rs = 0;
    if (ns>32) return 0;
    for (unsigned j = 0; j<ns; j++, sec += 40) {
        char nm[9] = {0};
        if (!rd(sec, nm, 8)) return 0;
        I size = i32(sec+8), rva = i32(sec+12);
        if (eq(nm, ".data")) {
            dat = base+rva;
            ds = size;
        }
        if (eq(nm, ".rdata")) {
            ro = base+rva;
            rs = size;
        }
    }
    if (!dat || !ro || ds>0x8000000 || rs>0x3000000) return 0;
    U td = 0;
    unsigned len = 0;
    while (name[len])len++;
    for (U i = 0; i+len+1<ds; i++) {
        const char *p = (const char*)(uintptr_t)(dat+i);
        if (*p == '.' && eq(p, name)) {
            td = dat+i-16;
            break;
        }
    }
    if (!td) return 0;
    for (U i = 0; i+24<rs; i += 4) {
        I *c = (I*)(uintptr_t)(ro+i);
        if (c[0] != 1 || c[3] != (I)(td-base) || c[5] != (I)(ro+i-base)) continue;
        for (int k = 0; k<count; k++) if (c[1] == offsets[k]) {
            U col = ro+i;
            for (U j = 0; j+16<rs; j += 8) {
                U *v = (U*)(uintptr_t)(ro+j);
                if (v[0] == col && v[1] >= base+GAME_TEXT_START && v[1]<base+GAME_TEXT_END) {
                    out[k] = ro+j+8;
                    break;
                }
            }
        }
    }
    for (int j = 0; j<count; j++) if (!out[j]) return 0;
    return 1;
}
static U root(void) {
    U known = q(base+RVA_UiTaskRoot);
    if (known && q(known)) return known;
    if (!CANOPY_HAS(api, FindPattern)) return 0;
    U p = api->FindPattern("48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 90 48 8B 5C 24 28 48 85 DB 0F 84 ?? ?? ?? ??");
    if (!p)p = api->FindPattern("48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 90 48 8B 5C 24 68 48 85 DB 0F 84 ?? ?? ?? ??");
    if (!p)p = api->FindPattern("48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 44 24 30 48 85 C0 74 07 C6 80 49 02 00 00 01");
    return p ? q(p+7+(S)i32(p+3)):0;
}
static void release_task(U t) {
    I *r = (I*)(uintptr_t)(t+0x18);
    if (*r && !--*r)((Call2)(uintptr_t)q(q(t)))(t, 1);
}
static U fun_vt[6], name_vt[6], cancel_vt[6], noop_vt[6], fade_vt[6], parent_cancel_vt[6];
static U fun_copy(U self, U dest) {
    *(U*)(uintptr_t)dest = q(self);
    *(U*)(uintptr_t)(dest+8) = q(self+8);
    return dest;
}
static U fun_type(U self) {
    (void)self;
    return 0;
}
static void fun_destroy(U self, U del) {
    (void)self;
    (void)del;
}
static void fun_noop(U self, U ignored) {
    (void)self;
    (void)ignored;
}
static void init_vt(U *v, U invoke) {
    v[0] = (U)(uintptr_t)fun_copy;
    v[1] = (U)(uintptr_t)fun_copy;
    v[2] = invoke;
    v[3] = (U)(uintptr_t)fun_type;
    v[4] = (U)(uintptr_t)fun_destroy;
    v[5] = (U)(uintptr_t)fun_type;
}
static void fun_call(U self, U ignored) {
    (void)ignored;
    U idx = q(self+8);
    if (menu_kind == MENU_MANAGE && idx<3 && same_save()) {
        list_selected = (int)idx;
        return;
    }
    if (!live_dog() || menu_kind != MENU_DEST || dog.screen != SC_LIST || idx >= (U)dest_count) return;
    list_selected = (int)idx;
}
static U dog_owner(void) {
    if (dog_parent) {
        U registry = q(base+RVA_TaskRegistry);
        if (registry) {
            U owner = ((Call2)(base+RVA_TaskRegistryLookup))(registry, dog_parent);
            if (owner && q(owner)) return owner;
        }
    }
    return 0;
}
static int attach_task(U task, U owner, int kind) {
    if (!task || !owner || !q(task) || list_task) return 0;
    *(I*)(uintptr_t)(task+0x18) += 2;
    U ref = task;
    list_task = task;
    menu_kind = kind;
    menu_seen = 0;
    ((Call3)(base+RVA_AttachTask))(owner, (U)(uintptr_t)&ref, 2);
    release_task(task);
    if (i32(task+0x18)>1)menu_seen = 1;
    return 1;
}
static int open_list_kind(int management) {
    if (list_task || (!management && !live_dog()) || !same_save() || dest_count<1 || dest_count>DEST_MAX) return 0;
    U owner = management ? root():dog_owner();
    if (!owner || !q(owner)) {
        warn("Fast Travel: destination menu owner unavailable.");
        return 0;
    }
    I offs[4] = {0, 16, 32, 512}, zero = 0;
    if (!list_vt[0] && !rtti(".?AVCTask_List_Popup_Select@@", list_vt, offs, 4)) {
        warn("Fast Travel: destination menu type unavailable.");
        return 0;
    }
    if (!string_vt && !rtti(".?AVCString@Ngf@@", &string_vt, &zero, 1)) {
        warn("Fast Travel: destination menu string type unavailable.");
        return 0;
    }
    if (!list_vt[1] || !list_vt[2] || !list_vt[3]) return 0;
    int n = management ? 3:dest_count;
    U task = ((Call3)(base+RVA_Allocate))(q(base+RVA_EngineHeap), 0x20, 0x240);
    if (!task) return 0;
    U rows = ((U(*)(U))(base+RVA_VectorAllocate))((U)n*0xd0);
    if (!rows) {
        ((Call2)(base+RVA_FreeAllocation))(q(base+RVA_EngineHeap), task);
        return 0;
    }
    for (unsigned i = 0; i<0x240/8; i++)((U*)(uintptr_t)task)[i] = 0;
    ((U(*)(U))(base+RVA_ListBaseCtor))(task);
    for (int i = 0; i<4; i++)*(U*)(uintptr_t)(task+offs[i]) = list_vt[i];
    init_vt(fun_vt, (U)(uintptr_t)fun_call);
    for (int i = 0; i<n; i++) {
        const char *name = management ? (i == 0 ? ft_text(FT_TEXT_RENAME):i == 1 ? ft_text(FT_TEXT_DIG_UP):ft_text(FT_TEXT_CANCEL)):dests[i].name;
        U st[5] = {string_vt, (U)(uintptr_t)name, 0, 0, 2}, f1[8] = {0}, f2[8] = {0};
        while (name[st[2]])st[2]++;
        f2[0] = (U)(uintptr_t)fun_vt;
        f2[1] = (U)i;
        f2[7] = (U)(uintptr_t)f2;
        ((Call6)(base+RVA_NativeListRowCtor))(rows+(U)i*0xd0, i, 0x1045, (U)(uintptr_t)st, (U)(uintptr_t)f1, (U)(uintptr_t)f2);
    }
    *(U*)(uintptr_t)(task+0x218) = rows;
    *(U*)(uintptr_t)(task+0x220) = rows+n*0xd0;
    *(U*)(uintptr_t)(task+0x228) = rows+n*0xd0;
    *(unsigned char*)(uintptr_t)(task+0x230) = 1;
    list_selected = -1;
    if (!attach_task(task, owner, management ? MENU_MANAGE:MENU_DEST)) return 0;
    return 1;
}
static int open_list(void) {
    return open_list_kind(0);
}
static int burial_same(void) {
    I pos[4];
    return loaded && requested_save == saveptr() && burial_map == mapinfo() && !flag(saveptr(), 201)
    && player_pos(pos) && pos[0] == burial_origin[0] && pos[1] == burial_origin[1];
}
static void name_accept(U self, U str) {
    (void)self;
    if (!pending_marker || q(self+8) != burial_epoch || burial_phase != B_NAME) return;
    pending_marker = 0;
    U ptr = q(str+8), len = q(str+16);
    if (rename_mode) {
        int idx = land_index(manage_land);
        char name[129] = {0};
        if (idx >= 0 && len && len <= 128 && burial_same() && rd(ptr, name, (size_t)len)) {
            if (duplicate_name(name, idx)) {
                deferred_toast = ft_text(FT_TEXT_NAME_DUPLICATE);
                return;
            }
            Destination old = dests[idx];
            for (int j = 0; j<129; j++)dests[idx].name[j] = name[j];
            if (!persist()) {
                dests[idx] = old;
                deferred_toast = ft_text(FT_TEXT_SAVE_DESTINATION_FAILED);
            }
        } else warn("Fast Travel: rename rejected: invalid or stale input.");
        return;
    }
    if (!same_save() || !english_ui() || !bridge_session_matches() || !len || len>128 || !burial_same() || dest_count >= DEST_MAX || duplicate_land(requested_land) || !terrain_ok(pending_xy) || !tile_free(requested_land, pending_xy) || !selected_bone() || !owns_spade()) {
        warn("Fast Travel: burial name rejected: invalid or stale input.");
        deferred_toast = ft_text(FT_TEXT_BURY_INVALID);
        return;
    }
    Destination d = {0};
    if (!rd(ptr, d.name, (size_t)len)) {
        warn("Fast Travel: burial name read failed.");
        return;
    }
    d.name[len] = 0;
    if (duplicate_name(d.name, -1)) {
        deferred_toast = ft_text(FT_TEXT_NAME_DUPLICATE);
        return;
    }
    d.land = requested_land;
    for (int j = 0; j<4; j++) {
        d.mound[j] = pending_xy[j];
        d.arrival[j] = pending_xy[j];
    }
    d.arrival_land = d.land;
    if (!arrival_ok(&d)) {
        warn("Fast Travel: burial destination revalidation failed.");
        deferred_toast = ft_text(FT_TEXT_BURY_INVALID);
        return;
    }
    dests[dest_count++] = d;
    dest_save = saveptr();
    if (!persist()) {
        --dest_count;
        deferred_toast = ft_text(FT_TEXT_SAVE_DESTINATION_FAILED);
        return;
    }
    if (!consume_bone()) {
        --dest_count;
        if (!persist_rollback())transaction_lock();
        deferred_toast = ft_text(FT_TEXT_BONE_CONSUME_FAILED);
        return;
    }
    burial_sound_pending = 1;
}
static void name_cancel(U self, U unused) {
    (void)unused;
    if (q(self+8) == burial_epoch && burial_phase == B_NAME) {
        pending_marker = 0;
    }
}
typedef U (*NameCtor)(U, U, U, U, U, U, U, U, U, U, U);
static int open_name(void) {
    U owner = root();
    I zero = 0;
    if (!owner || (!string_vt && !rtti(".?AVCString@Ngf@@", &string_vt, &zero, 1))) {
        warn("Fast Travel: name entry dependencies unavailable.");
        return 0;
    }
    U task = ((Call3)(base+RVA_Allocate))(q(base+RVA_EngineHeap), 0x20, 0x570);
    if (!task) {
        warn("Fast Travel: name entry allocation failed.");
        return 0;
    }
    for (unsigned i = 0; i<0x570/8; i++)((U*)(uintptr_t)task)[i] = 0;
    U layers[95] = {0}, yes[8] = {0}, no[8] = {0};
    const char *prompt = ft_text(FT_TEXT_NAME_PROMPT);
    U title[5] = {string_vt, (U)(uintptr_t)prompt, ft_text_length(prompt), 0, 2};
    U sub[5] = {string_vt, (U)(uintptr_t)"", 0, 0, 2};
    ((Call3)(base+RVA_MakeLayerPath))((U)(uintptr_t)layers, 3, 0);
    init_vt(name_vt, (U)(uintptr_t)name_accept);
    init_vt(cancel_vt, (U)(uintptr_t)name_cancel);
    yes[0] = (U)(uintptr_t)name_vt;
    yes[1] = burial_epoch;
    no[1] = burial_epoch;
    yes[7] = (U)(uintptr_t)yes;
    no[0] = (U)(uintptr_t)cancel_vt;
    no[7] = (U)(uintptr_t)no;
    U result = ((NameCtor)(base+RVA_StringInputCtor))(task, 0, (U)(uintptr_t)title, 0, (U)(uintptr_t)yes, (U)(uintptr_t)no, 1, 0, 1, (U)(uintptr_t)layers, (U)(uintptr_t)sub);
    if (!result || !q(result)) {
        warn("Fast Travel: name entry construction failed.");
        return 0;
    }
    if (!attach_task(result, owner, MENU_NAME)) return 0;
    return 1;
}
static int complete_recovery(void) {
    int idx = land_index(manage_land);
    if (idx<0 || !same_save()) return 0;
    Destination old = dests[idx];
    for (int j = idx+1; j<dest_count; j++)dests[j-1] = dests[j];
    --dest_count;
    if (!persist()) {
        for (int j = dest_count; j>idx; j--)dests[j] = dests[j-1];
        dests[idx] = old;
        ++dest_count;
        deferred_toast = ft_text(FT_TEXT_SAVE_DESTINATION_FAILED);
        return 0;
    }
    else if (!recover_bone()) {
        for (int j = dest_count; j>idx; j--)dests[j] = dests[j-1];
        dests[idx] = old;
        ++dest_count;
        if (!persist_rollback())transaction_lock();
        deferred_toast = ft_text(FT_TEXT_INVENTORY_FULL);
        return 0;
    }
    return 1;
}
