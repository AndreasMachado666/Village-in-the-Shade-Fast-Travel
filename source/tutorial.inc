/* Native tips index entry, retained for DLL lifetime. */
static U tips_record[0x158/8];
static char tips_body[512];
static unsigned tips_frames;
static int tips_failed;
static int tips_bone_owned(void) {
    U s = saveptr();
    for (unsigned i = 0; i<30; i++) if (selection(s, i, 30, 0x32c0) == BONE) return 1;
    return 0;
}
static void tutorial_tick(void) {
    /* Once shown (or permanently unavailable), do no inventory or UI work. */
    if (tutorial_seen || tips_failed || !same_save() || !english_ui() || !bridge_ready() ||
    !api->PlayerInField() || !api->GameFocused() || dog.active || list_task || confirm_open ||
    aim_active || burial_phase || manage_pending || pending_bury || pending_marker) {
        tips_frames = 0;
        return;
    }
    U s = saveptr();
    if (flag(s, 201)) {
        tips_frames = 0;
        return;
    }
    U status = q(s+0x32b8);
    if (!status || !q(status+0x428) || !q(status+0x430) || !tips_bone_owned() || !owns_spade()) {
        tips_frames = 0;
        return;
    }
    if (tips_frames<30)++tips_frames;
    if (tips_frames<30) return;
    U root = q(base+0x11291f0), ui = q(base+0x1129278);
    if (!root || !ui) {
        return;
    }
    U db = ((U(*)(U))(base+0x2e510))(root);
    U start = q(db+0x40), end = q(db+0x48), sent = q(db+0x60), count = q(db+0x68), buckets = q(db+0x70), mask = q(db+0x88), capacity = q(db+0x90);
    if (!db || !start || end <= start || (end-start)%0x158 || end-start>0x158*10000ULL || !sent || !buckets || !capacity || capacity>65536 || mask != capacity-1 || !count || count>10000) {
        tips_failed = 1;
        api->Log(mod, "TUTORIAL_DATABASE_INVALID");
        return;
    }
    U key = 0x6f740001, found = 0;
    ((U(*)(U, U*, U*))(base+0x42ea0))(db+0x58, &found, &key);
    if (found != sent && q(found+0x18) != (U)(uintptr_t)tips_record) {
        tips_failed = 1;
        api->Log(mod, "TUTORIAL_ID_COLLISION");
        return;
    }
    char name[129] = {0};
    U n = q(status+0x430), ptr = q(status+0x428);
    int valid = n && n <= 128 && rd(ptr, name, (size_t)n);
    if (valid) for (U i = 0; i<n; i++) if ((unsigned char)name[i]<32 || name[i] == '<' || name[i] == '>' || name[i] == '&')valid = 0;
    /* Native command-name lookup returns the address of the definition pointer. */
    U commands = ((U(*)(U))(base+0x6a42c0))(root), entry = 0, icon = 0;
    if (commands && q(commands+0x60) && q(commands+0xb8) && q(commands+0xc8)) {
        ((U(*)(U, U*, const char*))(base+0x46090))(commands, &entry, "CMD_UNIT_ITEM");
        if (entry && q(entry))icon = q(q(entry));
    }
    int use_glyph = icon == 1020;
    if (!ft_format_dog(tips_body, sizeof tips_body, use_glyph ? FT_TEXT_TUTORIAL_GLYPH:FT_TEXT_TUTORIAL_FALLBACK,
    valid ? name:ft_text(FT_TEXT_DOG_FALLBACK))) {
        tips_failed = 1;
        api->Log(mod, "TUTORIAL_TEXT_TOO_LONG");
        return;
    }
    if (found == sent) {
        tips_record[0] = key;
        for (unsigned j = 0; j<7; j++) {
            tips_record[0x30/8+j] = (U)(uintptr_t)ft_text(FT_TEXT_MOD_TITLE);
            tips_record[0x70/8+j] = (U)(uintptr_t)tips_body;
        }
        tips_record[0x68/8] = 1;
        tips_record[0x120/8] = 12;
        U result[2] = {0, 0};
        ((U(*)(U, U*, U*, I))(base+0xadde0))(db+0x58, result, &key, 0);
        if (!(result[1]&255) || !result[0] || q(result[0]+0x10) != key || q(result[0]+0x18)) {
            tips_failed = 1;
            api->Log(mod, "TUTORIAL_INSERT_FAILED");
            return;
        }
        *(U*)(uintptr_t)(result[0]+0x18) = (U)(uintptr_t)tips_record;
    }
    U parent = 0;
    ((void(*)(U, U, U*))(base+0xfc7f0))(s, key, &parent);
    tutorial_seen = 1;
    api->Log(mod, use_glyph ? "TUTORIAL_SHOWN glyph_verified=1":"TUTORIAL_SHOWN glyph_verified=0");
}
