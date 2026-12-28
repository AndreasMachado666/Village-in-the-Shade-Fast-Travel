/* One versioned per-save record. Fixed-width tile IDs and byte lengths,
   followed by original UTF-8 names. No pointers or transient map state. */
static const char hexchars[] = "0123456789abcdef";
static char *puthex(char *p, U v, int n) {
    for (int i = n-1; i >= 0; i--)*p++ = hexchars[(v>>(4*i))&15];
    return p;
}
static int gethex(const char **p, int n, U *v) {
    *v = 0;
    while (n--) {
        unsigned c = (unsigned char)**p;
        unsigned x = c >= '0' && c <= '9' ? c-'0':c >= 'a' && c <= 'f' ? c-'a'+10:99;
        if (x>15) return 0;
        (*p)++;
        *v = (*v<<4) | x;
    }
    return 1;
}
static int equal_string(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static void transaction_lock(void) {
    registry_ok = 0;
    registry_fault = 1;
    critical_toast = ft_text(FT_TEXT_INVENTORY_ERROR);
    api->Log(mod, "Fast Travel: transaction reconciliation failed; changes disabled until reload.");
}
static int duplicate_name(const char *name, int skip) {
    unsigned short a[129], b[129];
    int n = MultiByteToWideChar(65001, 8, name, -1, a, 129);
    if (!n) return 1;
    for (int i = 0; i<dest_count; i++) if (i != skip) {
        int m = MultiByteToWideChar(65001, 8, dests[i].name, -1, b, 129);
        if (!m || CompareStringOrdinal(a, n-1, b, m-1, 1) == 2) return 1;
    }
    return 0;
}
static int encode_registry(char *buf) {
    char *p = buf;
    if (dest_count<0 || dest_count>5) return 0;
    *p++ = '1';
    *p++ = '0'+dest_count;
    for (int i = 0; i<dest_count; i++) {
        Destination *d = &dests[i];
        unsigned n = 0;
        while (n<129 && d->name[n]) {
            if ((unsigned char)d->name[n]<32 || d->name[n] == 127) return 0;
            n++;
        }
        if (!n || n>128) return 0;
        p = puthex(p, d->land, 16);
        p = puthex(p, n, 2);
        for (unsigned j = 0; j<n; j++)*p++ = d->name[j];
    }
    *p = 0;
    return ft_text_length(buf) == (size_t)(p - buf);
}
static int snapshot_preflight(void);
static int persist_impl(int rollback) {
    char buf[1025];
    return (registry_ok || rollback) && saveptr() && saveptr() == dest_save && encode_registry(buf);
}
static int persist(void) {
    if (!snapshot_preflight()) {
        deferred_toast = ft_text(FT_TEXT_STORAGE_UNAVAILABLE);
        return 0;
    }
    return persist_impl(0);
}
static int persist_rollback(void) {
    return persist_impl(1);
}
static char pending_hash[65];
static int pending_valid, pending_seen;
static int tutorial_seen;
static int tutorial_read(const char *hash);
static int snapshot_read(const char *hash, char *buf);
static void restore_registry(void) {
    char buf[1025] = {0};
    const char *p = buf;
    U land, n;
    registry_ok = registry_fault = 0;
    dest_count = 0;
    dest_save = saveptr();
    int seen = pending_seen, valid = pending_valid;
    pending_seen = pending_valid = 0;
    if (!dest_save) return;
    if (!valid) {
        /* No observed native load may be a fresh game or an unsupported in-memory
       lifecycle. Preserve the previous session-only refusal. Do not poison
       the first ordinary disk save merely because no load buffer existed. */
        registry_fault = seen;
        critical_toast = ft_text(FT_TEXT_LOAD_IDENTITY_UNAVAILABLE);
        api->Log(mod, seen ? "Fast Travel: observed load identity failure; disabled.":"Fast Travel: no native load identity; disabled until a disk reload.");
        return;
    }
    tutorial_seen = tutorial_read(pending_hash);
    api->Log(mod, tutorial_seen ? "TUTORIAL_MARKER_LOADED":"TUTORIAL_MARKER_ABSENT");
    int status = snapshot_read(pending_hash, buf);
    if (status == 0) {
        registry_ok = 1;
        return;
    }
    if (status<0)goto bad;
    if (*p++ != '1' || *p<'0' || *p>'5')goto bad;
    int count = *p++-'0';
    for (int i = 0; i<count; i++) {
        Destination d = {0};
        if (!gethex(&p, 16, &land) || !land || land>10000000000ULL || !gethex(&p, 2, &n) || !n || n>128 || duplicate_land(land))goto bad;
        for (U j = 0; j<n; j++) {
            unsigned c = (unsigned char)*p;
            if (c<32 || c == 127)goto bad;
            d.name[j] = *p++;
        }
        if (duplicate_name(d.name, -1))goto bad;
        d.land = d.arrival_land = land;
        ((LandPosFn)(base+RVA_PositionFromLand))(d.mound, land);
        for (int j = 0; j<4; j++)d.arrival[j] = d.mound[j];
        if (!fp_ok(d.mound[0]) || !fp_ok(d.mound[1]) || land%1000000 == 0 || ((LandFn)(base+RVA_LandFromPosition))(d.mound) != land)goto bad;
        dests[dest_count++] = d;
    }
    if (*p)goto bad;
    registry_ok = 1;
    return;
    bad:dest_count = 0;
    registry_fault = 1;
    critical_toast = ft_text(FT_TEXT_SNAPSHOT_INVALID);
    api->Log(mod, "Fast Travel: invalid destination data; changes disabled.");
}
typedef struct {
    U id;
    I qty;
} InventorySlot;
static int snapshot_inventory(U s, InventorySlot *a) {
    if (!s || s != saveptr()) return 0;
    for (int i = 0; i<30; i++) {
        U item;
        if (!rd(s+0x32c0+8ULL*i, &item, 8)) return 0;
        a[i].id = item ? itemid(item):0;
        a[i].qty = 0;
        if (item && (!a[i].id || !rd(item+0x260, &a[i].qty, 4))) return 0;
    }
    return 1;
}
static int inventory_delta(const InventorySlot *a, const InventorySlot *b, int *slot) {
    int delta = 0;
    *slot = -1;
    for (int i = 0; i<30; i++) {
        if (a[i].id == b[i].id && a[i].qty == b[i].qty) continue;
        if ((a[i].id && a[i].id != BONE) || (b[i].id && b[i].id != BONE) || *slot != -1) return 99;
        *slot = i;
        delta = (int)b[i].qty-(int)a[i].qty;
    }
    return delta;
}
static int insert_bone(U s) {
    if ((S)((Call3)(base+RVA_Addable))(s, BONE, 0)<1) return 0;
    U item = ((Call3)(base+RVA_Allocate))(q(base+RVA_EngineHeap), 0x20, 0x2c0);
    if (!item) return 0;
    for (int i = 0; i<0x2c0; i++)((unsigned char*)(uintptr_t)item)[i] = 0;
    item = ((Call3)(base+RVA_ItemCtor))(item, s, BONE);
    if (!item) return 0;
    __sync_add_and_fetch((I*)(uintptr_t)(item+8), 1);
    *(I*)(uintptr_t)(item+0x260) = 1;
    int slot = -1;
    ((Call4)(base+RVA_InsertInventory))(s, (U)(uintptr_t)&item, (U)(uintptr_t)&slot, 0);
    if (item && __sync_sub_and_fetch((I*)(uintptr_t)(item+8), 1) == 0)((Call2)(uintptr_t)q(q(item)))(item, 1);
    return 1;
}
static int bone_transaction(int add) {
    U s = saveptr();
    InventorySlot before[30], after[30];
    int changed = -1;
    I selected = 0;
    if (!registry_ok || !snapshot_inventory(s, before) || (!add && !rd(s+0x33b0, &selected, 4))) return 0;
    if (add) {
        if (!insert_bone(s)) return 0;
    } else {
        if (selected >= 30 || before[selected].id != BONE || !before[selected].qty) return 0;
        ((Call3)(base+RVA_SubInventory))(s, selected, 1);
    }
    if (!snapshot_inventory(s, after)) {
        transaction_lock();
        return 0;
    }
    int delta = inventory_delta(before, after, &changed);
    if (delta == (add ? 1:-1) && (add || changed == (int)selected)) return 1;
    if (delta == 0) return 0;
    if (delta == 1)((Call3)(base+RVA_SubInventory))(s, changed, 1);
    else if (delta == -1)insert_bone(s);
    else {
        transaction_lock();
        return 0;
    }
    if (!snapshot_inventory(s, after) || inventory_delta(before, after, &changed) != 0)transaction_lock();
    return 0;
}
static int consume_bone(void) {
    return bone_transaction(0);
}
static int recover_bone(void) {
    return bone_transaction(1);
}
