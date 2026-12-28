static const I sha_k[64] = {0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
static I rr(I x, int n) {
    return (x>>n) | (x<<(32-n));
}
static void sha_block(I *h, const unsigned char *p) {
    I w[64];
    for (int i = 0; i<16; i++)w[i] = ((I)p[4*i]<<24) | ((I)p[4*i+1]<<16) | ((I)p[4*i+2]<<8) | p[4*i+3];
    for (int i = 16; i<64; i++) {
        I x = w[i-15], y = w[i-2];
        w[i] = w[i-16]+(rr(x, 7) ^ rr(x, 18) ^ (x>>3))+w[i-7]+(rr(y, 17) ^ rr(y, 19) ^ (y>>10));
    }
    I a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], z = h[7];
    for (int i = 0; i<64; i++) {
        I t = z+(rr(e, 6) ^ rr(e, 11) ^ rr(e, 25))+((e&f) ^ (~e&g))+sha_k[i]+w[i], u = (rr(a, 2) ^ rr(a, 13) ^ rr(a, 22))+((a&b) ^ (a&c) ^ (b&c));
        z = g;
        g = f;
        f = e;
        e = d+t;
        d = c;
        c = b;
        b = a;
        a = t+u;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += z;
}
static void sha_init(I *h) {
    I init[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    for (int i = 0; i<8; i++)h[i] = init[i];
}
static void sha_finish(I *h, U n) {
    unsigned char p[64] = {0};
    p[0] = 128;
    for (int i = 0; i<8; i++)p[63-i] = (unsigned char)((n*8)>>(8*i));
    sha_block(h, p);
}
/* Never use a partial or noncanonical identity as a filename. */
static int valid_snapshot_hash(const char *hash) {
    if (!hash) return 0;
    for (unsigned i = 0; i < 64; ++i) {
        unsigned c = (unsigned char)hash[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return 0;
    }
    return hash[64] == 0;
}
static int hash_buffer(U ptr, U n, char *out) {
    char *start = out;
    I h[8];
    unsigned char buf[1024];
    if (n != 0x300000) return 0;
    sha_init(h);
    for (U i = 0; i<n; i += sizeof (buf)) {
        if (!rd(ptr+i, buf, sizeof (buf))) return 0;
        for (int j = 0; j<1024; j += 64)sha_block(h, buf+j);
    }
    sha_finish(h, n);
    for (int i = 0; i<8; i++)out = puthex(out, h[i], 8);
    *out = 0;
    return valid_snapshot_hash(start);
}
typedef unsigned short W;
static W *wcat(W *p, const char *s) {
    while (*s)*p++ = (unsigned char)*s++;
    *p = 0;
    return p;
}
static int snapshot_path_impl(const char *hash, W *path) {
    unsigned n = GetModuleFileNameW(0, path, 1024);
    if (!n || n >= 900) return 0;
    while (n && path[n-1] != 92 && path[n-1] != 47)n--;
    if (!n) return 0;
    W *p = wcat(path+n, "mods\\FastTravelSnapshots");
    if (!CreateDirectoryW(path, 0) && GetLastError() != 183) return 0;
    *p++ = 92;
    p = wcat(p, hash);
    wcat(p, ".ft");
    return 1;
}
static int snapshot_path(const char *hash, W *path) {
    return valid_snapshot_hash(hash) && snapshot_path_impl(hash, path);
}
static int read_raw(const W *path, char *buf, unsigned *n) {
    void *h = CreateFileW(path, 0x80000000u, 1, 0, 3, 128, 0);
    if (h == (void*)(uintptr_t)~0ULL) return GetLastError() == 2 ? 0:-1;
    int ok = ReadFile(h, buf, 1024, n, 0);
    CloseHandle(h);
    return ok ? 1:-1;
}
static int atomic_write(const W *path, const char *buf) {
    W tmp[1024];
    unsigned i = 0, n = 0, w = 0;
    while (path[i]) {
        tmp[i] = path[i];
        i++;
    }
    char suffix[40], *p = cat(suffix, ".tmp.");
    p = num(p, GetCurrentProcessId());
    *p = 0;
    wcat(tmp+i, suffix);
    void *h = CreateFileW(tmp, 0x40000000u, 0, 0, 2, 128, 0);
    if (h == (void*)(uintptr_t)~0ULL) return 0;
    while (buf[n])n++;
    int ok = WriteFile(h, buf, n, &w, 0) && w == n && FlushFileBuffers(h);
    CloseHandle(h);
    if (ok)ok = MoveFileExW(tmp, path, 8);
    if (!ok)DeleteFileW(tmp);
    return ok;
}
static I checksum(const char *p, unsigned n) {
    I c = ~0u;
    while (n--) {
        c^=(unsigned char)*p++;
        for (int j = 0; j<8; j++)c = (c>>1) ^ (0xedb88320u & (0u-(c&1)));
    }
    return ~c;
}
static void marker_path(W *p) {
    while (*p)p++;
    wcat(p, ".ambiguous");
}
static int snapshot_read(const char *hash, char *buf) {
    W path[1024];
    char marker[1025];
    unsigned n = 0;
    if (!snapshot_path(hash, path)) return -1;
    marker_path(path);
    if (read_raw(path, marker, &n) != 0) return -1;
    if (!snapshot_path(hash, path)) return -1;
    int status = read_raw(path, buf, &n);
    if (status != 1) return status;
    if (n<2 || n>741) return -1;
    for (unsigned i = 0; i<n; i++) if (!buf[i]) return -1;
    buf[n] = 0;
    if (buf[0] == '2') {
        if (n<11 || buf[n-9] != ':') return -1;
        const char *p = buf+n-8;
        U c;
        if (!gethex(&p, 8, &c) || c != checksum(buf, n-9)) return -1;
        buf[n-9] = 0;
        buf[0] = '1';
    } else if (n>732) return -1;
    return 1;
}
static int snapshot_preflight(void) {
    W path[1024];
    char id[40], *p = cat(id, "preflight-");
    p = num(p, GetCurrentProcessId());
    *p = 0;
    if (!snapshot_path_impl(id, path)) return 0;
    int ok = atomic_write(path, "probe");
    if (ok)ok = DeleteFileW(path);
    return ok;
}
/* A locked registry must not turn into a silently empty registry under a
   later save identity. Never replace or delete an existing snapshot.
   A marker takes precedence over a record even on a content-hash collision. */
static int snapshot_mark_failed(const char *hash) {
    W path[1024];
    char marker[1025];
    unsigned n = 0;
    for (int attempt = 0; attempt<3; attempt++) {
        if (!snapshot_path(hash, path)) continue;
        marker_path(path);
        if (read_raw(path, marker, &n) == 1) return 1;
        if (atomic_write(path, "ambiguous")) return 1;
    }
    return 0;
}
static int snapshot_write(const char *hash, const char *buf) {
    char old[1025], record[1025];
    W path[1024];
    for (int attempt = 0; attempt<3; attempt++) {
        int status = snapshot_read(hash, old);
        if (status == 1) return equal_string(old, buf);
        if (status<0 || !snapshot_path(hash, path)) continue;
        char *p = cat(record, buf);
        record[0] = '2';
        I c = checksum(record, (unsigned)(p-record));
        *p++ = ':';
        p = puthex(p, c, 8);
        *p = 0;
        if (ft_text_length(record) != (size_t)(p - record)) return 0;
        if (atomic_write(path, record)) return 1;
    }
    return 0;
}
/* Tutorial metadata is separate from the destination registry. */
static int tutorial_path(const char *hash, W *path) {
    if (!snapshot_path(hash, path)) return 0;
    W *p = path;
    while (*p)p++;
    wcat(p, ".tutorial");
    return 1;
}
static int tutorial_read(const char *hash) {
    W path[1024];
    char buf[1025];
    unsigned n = 0;
    return tutorial_path(hash, path) && read_raw(path, buf, &n) == 1 && n == 1 && buf[0] == '1';
}
static void tutorial_save(const char *hash) {
    W path[1024];
    if (tutorial_seen && tutorial_path(hash, path) && !tutorial_read(hash)) {
        if (atomic_write(path, "1"))api->Log(mod, "TUTORIAL_MARKER_SAVED");
        else api->Log(mod, "Fast Travel: tutorial marker write failed.");
    }
}
static void (*hp_submit_next)(U, U), (*hp_load_next)(U, U, U, U);
static void hp_submit(U a, U b) {
    /* Ownership is independent of registry validity: carry a failure forward
       only for this exact loaded save, never across title/save transitions. */
    if (dog_ready && same_owner() && (registry_ok || registry_fault)) {
        char hash[65], buf[1025];
        int hashed = hash_buffer(b, 0x300000, hash), was_ok = registry_ok;
        if (hashed)tutorial_save(hash);
        if (!was_ok || !hashed || !encode_registry(buf) || !snapshot_write(hash, buf)) {
            registry_ok = 0;
            registry_fault = 1;
            int marked = hashed && snapshot_mark_failed(hash);
            if (!marked) {
                critical_toast = ft_text(FT_TEXT_SAVE_MAY_LOSE_DESTINATIONS);
                api->Log(mod, "Fast Travel: could not persist registry failure marker; native save continues.");
            } else if (was_ok) {
                critical_toast = ft_text(FT_TEXT_SAVE_DESTINATIONS_DISABLED);
                api->Log(mod, "Fast Travel: snapshot write failed or save identity collision; failure marker saved; native save continues.");
            } else {
                api->Log(mod, "Fast Travel: locked registry failure marker carried forward; native save continues.");
            }
        }
    }
    hp_submit_next(a, b);
}
static void hp_load(U a, U b, U c, U d) {
    pending_seen = dog_ready;
    pending_valid = dog_ready && hash_buffer(q(c), q(d), pending_hash);
    hp_load_next(a, b, c, d);
}
