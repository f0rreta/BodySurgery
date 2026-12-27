// Proporcoes, ajuste da roupa e movimento: escritos por cima da pose que o jogo calcula (0x4DA5740).
// O gancho e o do proprio VISE (register_hook) e so entra quando uma destas linhas sai do normal.
// Adaptado do Modmee: fit.inc, jiggle.inc, posehook.inc, core/body_finish.hpp (GPL-3.0; KLVS and Z-ROX).
constexpr Site S_SKEL_UPDATE{0x04DA4DB0, {0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x8b, 0x81, 0xd4, 0x01, 0, 0, 0x85, 0xc0, 0x7e, 0x4a}};
constexpr Site S_SKEL_POSE{0x04DA5740, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xec, 0x28}};
constexpr Site S_BONE_INDEX{0x000746E0, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x38}};
constexpr const char* SPRINGS[4] = {"sec_l_full_breast", "sec_r_full_breast", "bm_l_butt", "bm_r_butt"};
constexpr float SPRING_MAX = 0.05f;  // metros que um osso pode sair do sitio
constexpr int MAX_BONES = 4096;

struct Ent {
    uint8_t kind;           // 0 livre, 1 escala do corpo, 2 roupa para fora, 3 ao longo do osso, 4 mola
    uint8_t spring;         // kind 4: qual das quatro. kind 2: a mola que segue, ou 0xFF
    bool release, seen, init;
    int16_t slot, pslot, bone;
    float amount, follow;
    float base[3], last[3];  // o valor do jogo e o que la deixamos
    float x[3], v[3];        // mola: posicao e velocidade
};
constexpr int NB = int(sizeof BONES / sizeof *BONES), MAX_ENT = NB + 4 + 32;
struct Pose {
    uintptr_t skel, part;
    int slots, count, n;
    bool springs;
    float amt[2], rear, k, c;
    int64_t qpc;
    int16_t layout[MAX_BONES];
    Ent e[MAX_ENT];
};
Pose g_pose, g_new;                  // g_pose so se toca com g_pose_lock
Atomic<uintptr_t> g_pose_skel{0};    // o esqueleto que nos interessa: os outros saem logo
Atomic<int> g_pose_lock{0}, g_pose_moved{0}, g_pose_fault{0};
using PoseFn = uint64_t (*)(uintptr_t, void*, void*);
PoseFn g_pose_original = nullptr;
vise_handle_t g_pose_hook{};
int g_pose_state = 0;                // 0 por pedir, 1 ligado, 2 recusado
uint64_t g_pose_retry = 0, g_pose_look = 0;
int64_t g_qpf = 0;

bool lock_pose(int tries) {
    for (; tries; --tries) { if (!g_pose_lock.swap(1)) return true; YieldProcessor(); }
    return false;
}
void unlock_pose() { g_pose_lock = 0; }
void turn(const float* q, const float* v, float* o) {
    const float tx = 2 * (q[1] * v[2] - q[2] * v[1]), ty = 2 * (q[2] * v[0] - q[0] * v[2]), tz = 2 * (q[0] * v[1] - q[1] * v[0]);
    const float x = v[0] + q[3] * tx + (q[1] * tz - q[2] * ty), y = v[1] + q[3] * ty + (q[2] * tx - q[0] * tz), z = v[2] + q[3] * tz + (q[0] * ty - q[1] * tx);
    o[0] = x, o[1] = y, o[2] = z;
}
float root(float v) { return __builtin_sqrtf(v); }
bool all_finite(const float* v) { return finite(v[0]) && finite(v[1]) && finite(v[2]); }
bool same3(const float* a, const float* b) { return a[0] == b[0] && a[1] == b[1] && a[2] == b[2]; }
void copy3(float* a, const float* b) { a[0] = b[0], a[1] = b[1], a[2] = b[2]; }
// O valor do jogo: o que la esta, a nao ser que ainda seja o que nos la deixamos.
bool take_base(Ent& e, const float* now) {
    if (!all_finite(now)) return false;
    for (int a = 0; a < 3; ++a) if (!e.seen || now[a] != e.last[a]) e.base[a] = now[a];
    return true;
}
void unturn(const float* parent, const float* v, float* o) {  // do espaco do corpo para o do osso pai
    const float q[4] = {-parent[0], -parent[1], -parent[2], parent[3]};
    turn(q, v, o);
    for (int a = 0; a < 3; ++a) o[a] = absf(parent[8 + a]) > 1e-3f ? o[a] / parent[8 + a] : 0.f;
    if (!all_finite(o)) o[0] = o[1] = o[2] = 0;
}
// Corre em threads do jogo, logo a seguir a pose. g_pose_lock e nosso.
void write_pose(uintptr_t skel) {
    Pose& P = g_pose;
    if (P.skel != skel || !P.n) return;
    const uintptr_t buf = *reinterpret_cast<uintptr_t*>(skel);
    const int n = *reinterpret_cast<int32_t*>(skel + 0x1D8);
    if (buf < 0x10000 || n != P.slots || *reinterpret_cast<uintptr_t*>(skel + 0x18) != P.part || *reinterpret_cast<int32_t*>(skel + 0x1D4) != P.count) { g_pose_moved = 1; return; }
    const auto* map = reinterpret_cast<const int16_t*>(buf + size_t(2 * n + 1) * 48);
    for (int i = 0; i < P.count; ++i) if (map[i] != P.layout[i]) { g_pose_moved = 1; return; }  // outra roupa: outros ossos
    const auto update = reinterpret_cast<void (*)(uintptr_t)>(g_base + S_SKEL_UPDATE.rva);
    const auto local = [&](int s) { return reinterpret_cast<float*>(buf + size_t(s) * 48); };
    const auto world = [&](int s) { return reinterpret_cast<const float*>(buf + size_t(n + 1 + s) * 48); };
    float swing[4][3] = {};
    bool wrote = false;
    if (P.springs) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        float dt = P.qpc ? float(double(now.QuadPart - P.qpc) / double(g_qpf)) : 0.f;
        const bool fresh = !(dt > 0) || dt > 0.25f, again = !fresh && dt < 0.002f;  // again: segunda passagem na mesma imagem
        if (!again) P.qpc = now.QuadPart;
        dt = again ? 0 : dt > 1.f / 30 ? 1.f / 30 : dt;
        update(skel);
        for (int i = 0; i < P.n; ++i) {
            Ent& e = P.e[i];
            if (e.kind != 4 || e.release) continue;
            float* d = local(e.slot);
            const float* p = world(e.pslot);
            if (!take_base(e, d + 4)) continue;
            const float s[3] = {e.base[0] * p[8], e.base[1] * p[9], e.base[2] * p[10]};
            float t[3];
            turn(p, s, t);
            for (int a = 0; a < 3; ++a) t[a] += p[4 + a];
            if (!all_finite(t)) continue;
            const float dx = e.x[0] - t[0], dy = e.x[1] - t[1], dz = e.x[2] - t[2];
            if (fresh || !e.init || !(dx * dx + dy * dy + dz * dz <= 0.09f)) { copy3(e.x, t); e.v[0] = e.v[1] = e.v[2] = 0; e.init = true; }
            const int steps = again ? 0 : int(dt * 240.f) + 1;
            for (int q = 0; q < steps; ++q)
                for (int a = 0; a < 3; ++a) {
                    e.v[a] += (-P.k * (e.x[a] - t[a]) - P.c * e.v[a]) * (dt / float(steps));
                    e.x[a] += e.v[a] * (dt / float(steps));
                }
            float off[3];
            for (int a = 0; a < 3; ++a) off[a] = (e.x[a] - t[a]) * P.amt[e.spring >> 1];
            if (e.spring > 1) off[2] += P.rear;
            const float len = root(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]);
            if (!finite(len)) { e.init = false; continue; }
            if (len > SPRING_MAX) for (float& o : off) o *= SPRING_MAX / len;
            copy3(swing[e.spring], off);
            float lo[3];
            unturn(p, off, lo);
            for (int a = 0; a < 3; ++a) d[4 + a] = e.last[a] = e.base[a] + lo[a];
            e.seen = wrote = true;
        }
    }
    for (int i = 0; i < P.n; ++i) {
        Ent& e = P.e[i];
        if (!e.kind || (e.kind == 4 && !e.release)) continue;
        float* d = local(e.slot) + (e.kind == 1 ? 8 : 4);
        if (e.release) {  // largar: repor o do jogo, so se ainda la estiver o nosso
            if (e.seen && same3(d, e.last)) copy3(d, e.base), wrote = true;
            e.kind = 0;
            continue;
        }
        if (!take_base(e, d)) continue;
        float to[3];
        copy3(to, e.base);
        if (e.kind == 1) {  // escala: o comprimento do osso (x) fica
            if (!(to[1] > 0 && to[2] > 0 && to[1] < 8 && to[2] < 8)) continue;
            to[1] *= e.amount, to[2] *= e.amount;
        } else if (e.kind == 3) {
            const float len = root(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
            if (!finite(len) || len < 0.01f) continue;
            for (float& t : to) t *= 1.f + e.amount / len;
        } else {  // para fora da linha do osso do corpo (o eixo x)
            const float len = root(to[1] * to[1] + to[2] * to[2]);
            if (!finite(len)) continue;
            float o = len < 0.01f ? 0.f : e.amount;
            if (o < -len * 0.8f) o = -len * 0.8f;
            if (len >= 0.01f) to[1] += to[1] / len * o, to[2] += to[2] / len * o;
            if (P.springs && e.spring != 0xFF) {
                float w[3], lo[3];
                for (int a = 0; a < 3; ++a) w[a] = swing[e.spring][a] * e.follow;
                unturn(world(e.pslot), w, lo);
                for (int a = 0; a < 3; ++a) to[a] += lo[a];
            }
        }
        copy3(d, to), copy3(e.last, to);
        e.seen = wrote = true;
    }
    if (wrote) update(skel);
    bool live = false;
    for (int i = 0; i < P.n && !live; ++i) live = P.e[i].kind != 0;
    if (!live) g_pose_skel = 0;  // tudo largado: as poses seguintes ja nem entram aqui
}
__attribute__((noinline)) void guarded_pose(uintptr_t skel) {
    __try { write_pose(skel); }
    __except (EXCEPTION_EXECUTE_HANDLER) { g_pose_skel = 0; g_pose_fault = 1; }
}
uint64_t pose_detour(uintptr_t skel, void* frame, void* records) {
    const uint64_t r = g_pose_original(skel, frame, records);
    if (skel && skel == g_pose_skel && lock_pose(4000)) { guarded_pose(skel); unlock_pose(); }
    return r;
}

// ---- no tick ------------------------------------------------------------------------------------
uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) h += uint8_t(*s), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}
bool has(const char* s, const char* part) {
    for (; *s; ++s) { int i = 0; while (part[i] && s[i] == part[i]) ++i; if (!part[i]) return true; }
    return false;
}
bool ends(const char* s, const char* part) { const size_t a = len(s), b = len(part); return a >= b && eq(s + a - b, part); }
struct Skel { uintptr_t obj, buf, part; int n, count, n0; };
bool in_image(uintptr_t a) { return a >= g_base && a < g_base + 184995840u; }
bool open_skel(uintptr_t ped, Skel& s) {
    uintptr_t vt = 0, fn = 0;
    if (!rd(ped, vt) || !in_image(vt) || !rd(vt + 0xA8, fn) || !in_image(fn)) return false;
    s.obj = reinterpret_cast<uintptr_t (*)(uintptr_t)>(fn)(ped);
    return rd(s.obj, s.buf) && s.buf > 0x10000 && rd(s.obj + 0x18, s.part) && rd(s.obj + 0x1D0, s.n0) && rd(s.obj + 0x1D4, s.count) && rd(s.obj + 0x1D8, s.n) &&
           s.n > 0 && s.n <= 2048 && s.count > 0 && s.count <= MAX_BONES && s.n0 >= 0 && s.n0 <= s.count;
}
int parent_of(const Skel& s, int i) {
    int16_t p = -1;
    uintptr_t t = 0;
    if (i < s.n0 ? rd(s.part + 0x40, t) && t : rd(s.obj + 0x198, t) && t) rd(t + size_t(i < s.n0 ? i : i - s.n0) * 2, p);
    return p;
}
int bone_index(const Skel& s, const char* name) {
    int i = -1;
    return reinterpret_cast<bool (*)(uintptr_t, uint32_t, int*)>(g_base + S_BONE_INDEX.rva)(s.obj, joaat(name), &i) && i >= 0 && i < s.count ? i : -1;
}
// Quanto a roupa sobre um osso acompanha as proporcoes, em metros (body_finish.hpp offset).
float follow_shape(const int* prop, int follow, const char* n, int grp) {
    if (!follow || grp >= 6 || grp == 4) return 0;
    const bool l = has(n, "_l_") || has(n, "_lb") || has(n, "_lf") || ends(n, "_l"), r = has(n, "_r_") || has(n, "_rb") || has(n, "_rf") || ends(n, "_r");
    const auto pair = [&](int i) { return (l ? float(prop[i]) : r ? float(prop[i + 1]) : float(prop[i] + prop[i + 1]) * .5f) - 100.f; };
    const float a = grp == 1 ? float(prop[0] - 100) : grp == 2 ? pair(1) : grp == 3 ? (has(n, "calf") ? pair(5) : has(n, "knee") ? (pair(3) + pair(5)) * .5f : pair(3)) : pair(7);
    return a * float(follow) * .000003f;
}
int follow_spring(const char* n, float& w) {
    w = 1.f;
    if (has(n, "gm_bra_l_")) return 0;
    if (has(n, "gm_bra_r_")) return 1;
    if (has(n, "thighbutt")) return has(n, "_l_thighbutt") ? 2 : 3;
    w = 0.6f;
    if (has(n, "spine4_lf") || has(n, "spine5_lf")) return 0;
    if (has(n, "spine4_rf") || has(n, "spine5_rf")) return 1;
    if (has(n, "pelvis_lb") || has(n, "gm_u01_l_thigh01_cb") || has(n, "gm_l01_l_thigh01_cb")) return 2;
    if (has(n, "pelvis_rb") || has(n, "gm_u01_r_thigh01_cb") || has(n, "gm_l01_r_thigh01_cb")) return 3;
    return -1;
}
bool pose_wanted(const int* v, int who) {
    if (!g_on) return false;
    for (int i = R_PROP; i < R_FOLLOW; ++i) if (v[i] != 100 && !(who == 1 && i >= R_CHEST_L)) return true;
    for (int i = R_FIT; i < R_MOTION; ++i) if (v[i]) return true;
    return v[R_MOTION] || v[R_MOTION + 1] || v[R_MOTION + 4];
}
// Faz g_new para este corpo. false: o esqueleto ainda nao esta pronto.
bool build_pose(uintptr_t ped, const int* v, int who, bool want) {
    static uint8_t used[2048];
    Skel s{};
    Pose& P = g_new;
    if (!open_skel(ped, s) || !copy(s.buf + size_t(2 * s.n + 1) * 48, P.layout, size_t(s.count) * 2)) return false;
    P.skel = s.obj, P.part = s.part, P.slots = s.n, P.count = s.count, P.n = 0, P.qpc = 0, P.springs = false;
    memset(used, 0, sizeof used);
    for (int i = 0; i < s.count; ++i) if (P.layout[i] >= 0 && P.layout[i] < s.n && used[P.layout[i]] < 2) ++used[P.layout[i]];
    const auto slot_of = [&](int b) { const int k = b >= 0 && b < s.count ? P.layout[b] : -1; return k >= 0 && k < s.n && used[k] == 1 ? k : -1; };
    if (want) {
        P.amt[0] = float(v[R_MOTION]) / 100.f, P.amt[1] = float(v[R_MOTION + 1]) / 100.f, P.rear = float(v[R_MOTION + 4]) / 1000.f;
        const float w = 6.2831853f * (6.f - 3.5f * float(v[R_MOTION + 2]) / 100.f);
        P.k = w * w, P.c = 2.f * (0.45f - 0.37f * float(v[R_MOTION + 3]) / 100.f) * w;
        const bool on[2] = {P.amt[0] > 0, P.amt[1] > 0 || P.rear != 0};
        const auto add = [&](int kind, int slot, int bone) -> Ent& {
            Ent& e = P.e[P.n++];
            e = Ent{};
            e.kind = uint8_t(kind), e.slot = int16_t(slot), e.bone = int16_t(bone), e.pslot = 0, e.spring = 0xFF;
            return e;
        };
        int bound = 0;
        for (int i = 0; i < 4; ++i) {
            if (!on[i >> 1]) continue;
            const int b = bone_index(s, SPRINGS[i]), k = slot_of(b), p = k >= 0 ? slot_of(parent_of(s, b)) : -1;
            if (k < 0 || p < 0) continue;
            Ent& e = add(4, k, b);
            e.pslot = int16_t(p), e.spring = uint8_t(i);
            P.springs = true;
            bound += i > 1;
        }
        if (bound != 2) P.rear = 0;  // nunca so um lado
        int prop[9], bone[NB], slot[NB];
        for (int i = 0; i < 9; ++i) prop[i] = 100;
        bool shaped = false, arms = true;
        for (int i = 0; i < NB; ++i) {
            bone[i] = bone_index(s, BONES[i].name), slot[i] = slot_of(bone[i]);
            const int f = BONES[i].field;
            if (f >= 0 && slot[i] >= 0 && !(who == 1 && f >= 7)) prop[f] = v[R_PROP + f], shaped |= prop[f] != 100;
            if (BONES[i].grp >= 6 && slot[i] < 0) arms = false;  // meio braco nao se estica
        }
        for (int i = 0; i < NB; ++i) {
            const Bone& B = BONES[i];
            if (slot[i] < 0) continue;
            if (B.field >= 0) {
                if (prop[B.field] != 100) add(1, slot[i], bone[i]).amount = float(prop[B.field]) / 100.f;
                continue;
            }
            const float cm = float(v[R_FIT + B.grp]) / 1000.f;  // decimos de centimetro -> metros
            if (B.grp >= 6) {
                if (arms && cm > 0) add(3, slot[i], bone[i]).amount = B.grp == 7 ? cm * .5f : cm;
                continue;
            }
            const float out = cm + (shaped ? follow_shape(prop, v[R_FOLLOW], B.name, B.grp) : 0.f);
            float fw = 0;
            int f = follow_spring(B.name, fw), p = -1;
            if (f >= 0 && (!P.springs || !on[f >> 1] || (p = slot_of(parent_of(s, bone[i]))) < 0)) f = -1;
            if (out == 0 && f < 0) continue;
            Ent& e = add(2, slot[i], bone[i]);
            e.amount = out, e.follow = fw;
            if (f >= 0) e.spring = uint8_t(f), e.pslot = int16_t(p);
        }
    }
    return true;
}
// O que ainda estiver nos ossos e for nosso volta ao valor do jogo. Sem isto, voltar a um esqueleto antigo tomava o
// nosso valor pelo do jogo e somava o ajuste outra vez. Le e escreve com verificacao: o esqueleto pode ja nao existir.
void give_back() {
    uintptr_t buf = 0;
    int n = 0;
    if (!g_pose.n || !rd(g_pose.skel, buf) || !rd(g_pose.skel + 0x1D8, n) || n != g_pose.slots) return;
    for (int i = 0; i < g_pose.n; ++i) {
        const Ent& e = g_pose.e[i];
        const uintptr_t at = buf + size_t(e.slot) * 48 + (e.kind == 1 ? 32 : 16);
        float now[3];
        if (e.kind && e.seen && copy(at, now, 12) && same3(now, e.last)) poke(at, e.base, 12);
    }
}
void publish_pose() {  // troca com a thread do jogo de fora; o que se sabe dos valores do jogo passa para a nova
    if (!lock_pose(2000000)) { g_pose_moved = 1; return; }
    Pose &A = g_pose, &B = g_new;
    if (A.skel == B.skel) {
        const int fresh = B.n;
        for (int i = 0; i < A.n; ++i) {
            const Ent& o = A.e[i];
            if (!o.kind || !o.seen) continue;
            const int ch = o.kind == 1;  // escala ou posicao: dois canais do mesmo osso
            int k = 0;
            while (k < fresh && !(B.e[k].bone == o.bone && (B.e[k].kind == 1) == ch)) ++k;
            if (k < fresh) {
                Ent& e = B.e[k];
                e.seen = true, copy3(e.base, o.base), copy3(e.last, o.last);
                if (o.kind == 4 && e.kind == 4) e.init = o.init, copy3(e.x, o.x), copy3(e.v, o.v);
            } else if (B.n < MAX_ENT) {
                const int s = o.bone < B.count ? B.layout[o.bone] : -1;
                if (s < 0 || s >= B.slots) continue;
                B.e[B.n] = o;
                B.e[B.n].slot = int16_t(s), B.e[B.n++].release = true;
            }
        }
        B.qpc = A.qpc;
    } else give_back();
    memcpy(&g_pose, &g_new, sizeof(Pose));
    g_pose_skel = B.n ? B.skel : 0;
    unlock_pose();
}
bool ensure_hook(uint64_t t) {
    if (g_pose_state == 1) return true;
    if (g_pose_fault || t < g_pose_retry) return false;
    g_pose_retry = t + 5000;
    int32_t there = 0;
    const char* cap = "hooks";
    if (g_host->size < offsetof(vise_host_api_v1, unregister_hook) + sizeof(void*) ||
        g_host->query_capability(g_host->ctx, vise_str_view_t{cap, 5}, &there) != VISE_OK || !there || !site_ok(S_SKEL_UPDATE) || !site_ok(S_BONE_INDEX)) {
        if (g_pose_state != 2) say("proportions, clothes fit and motion are unavailable: VISE has no hooks here, or the game code is different", VISE_LOG_WARN);
        g_pose_state = 2;
        return false;
    }
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    g_qpf = f.QuadPart;
    vise_hook_desc_v1 d{};
    d.size = sizeof d, d.target_rva = S_SKEL_POSE.rva, d.detour = reinterpret_cast<void*>(pose_detour), d.original = reinterpret_cast<void**>(&g_pose_original);
    d.expected = S_SKEL_POSE.bytes, d.expected_len = 16;
    const vise_status_t r = g_host->register_hook(g_host->ctx, &d, &g_pose_hook);
    if (r == VISE_OK) { g_pose_state = 1; say("pose hook on"); return true; }
    if (r != VISE_ERR_UNAVAILABLE) {
        if (g_pose_state != 2) say("proportions, clothes fit and motion are unavailable: another mod already uses the game's pose routine", VISE_LOG_WARN);
        g_pose_state = 2;
    }
    return false;
}
void pose_step(uintptr_t ped, const int* v, int who, bool changed, uint64_t t) {
    const bool want = pose_wanted(v, who);
    if (g_pose_fault == 1) { g_pose_fault = 2; say("the pose part hit an error and is off until the game restarts", VISE_LOG_ERROR); }
    if ((!want && !g_pose_skel) || !(g_pose_state == 1 || want) || !ensure_hook(t) || g_pose_fault) return;
    bool again = changed || g_pose_moved.swap(0) != 0;
    if (!again && t >= g_pose_look) {  // outro esqueleto (roupa, distancia)?
        g_pose_look = t + 1000;
        Skel s{};
        again = open_skel(ped, s) && s.obj != g_pose_skel && want;
    }
    if (!again) return;
    if (build_pose(ped, v, who, want)) publish_pose(); else g_pose_moved = 1;
}
void pose_stop() {  // o VISE ja tirou o gancho
    g_pose_skel = 0;
    if (!lock_pose(2000000)) return;
    give_back();
    g_pose.n = 0;
    unlock_pose();
}
