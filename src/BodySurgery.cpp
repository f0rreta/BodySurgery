// SPDX-License-Identifier: GPL-3.0-or-later
//
// BodySurgery 2.0.1 - editor de corpo leve para o VISE (GTA VI 1.0.2.1, historia, offline). Antes: Corpo Leve.
//
// Derivado do Modmee Character Editor 0.43.4 (GPL-3.0), sem painel proprio. Mudado em 27-12-2026. Os controlos
// do corpo, as cadeias de memoria e os enderecos sao trabalho de KLVS and Z-ROX. Os nomes dos controlos vem do
// SixNG (holdmysocks). Ver CREDITS.md.
//
// Como funciona: o jogo guarda a forma do corpo em "controlos" (um numero cada). O mod le o valor do jogo
// (a base), soma o ajuste e volta a escrever quando o jogo o repoe. As proporcoes, a roupa e o movimento sao
// escritos por cima da pose (pose.inc). Nada vai para os saves.
//
// Threads: os callbacks do menu correm no overlay e so mexem em atomicos. O jogo toca-se no tick de script, e
// a pose na thread que a calcula. Sem CRT: a unica DLL importada e KERNEL32.
#include <vise.h>
#include <vise_menu_ext.h>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

extern "C" {
int _fltused = 0;
void* memset(void* d, int c, size_t n) { auto p = static_cast<volatile unsigned char*>(d); while (n--) *p++ = (unsigned char)c; return d; }
void* memcpy(void* d, const void* s, size_t n) { auto p = static_cast<volatile unsigned char*>(d); auto q = static_cast<const unsigned char*>(s); while (n--) *p++ = *q++; return d; }
}

namespace {
template <class T> struct Atomic {  // o minimo de std::atomic, sem a biblioteca de C++
    T v;
    operator T() const { return __atomic_load_n(&v, __ATOMIC_SEQ_CST); }
    T operator=(T x) { __atomic_store_n(&v, x, __ATOMIC_SEQ_CST); return x; }
    T swap(T x) { return __atomic_exchange_n(&v, x, __ATOMIC_SEQ_CST); }
    void set_bits(T x) { __atomic_fetch_or(&v, x, __ATOMIC_SEQ_CST); }
};
#include "rows.inc"
#include "bones.inc"
constexpr float CTL_MIN = -0.5f, CTL_MAX = 1.5f, SAME = 1e-4f;
uint32_t input_id(int i) { return i & 1 ? CTLS[i >> 1].less : CTLS[i >> 1].more; }

// ---- enderecos da 1.0.2.1 (KLVS and Z-ROX, via Modmee) -------------------------------------------
struct Site { uint32_t rva; uint8_t bytes[16]; };
constexpr Site S_ENTITY_FROM_ID{0x04D9FA40, {0x48, 0x83, 0xec, 0x28, 0xe8, 0x17, 0, 0, 0, 0x48, 0x85, 0xc0, 0x74, 0x09, 0x48, 0x8b}};
constexpr Site S_SET_FLOAT_PARAM{0x04F95310, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x58}};
constexpr uint32_t RVA_PLAYER_PED = 0x0AB56E38, RVA_TYPE3 = 0x0ABC3B18, RVA_TYPE1 = 0x099A9FE8, RVA_TYPE2 = 0x0A95DF30;
constexpr uint32_t DOF_BODY = 0x2DEEFADD;
constexpr uint64_t N_CHARACTER = 0x6BB683FC651CCE47ull, N_LOADING = 0x6F9A64F38E2B40A7ull, N_FADED = 0x20D007B80AB8D37Full;
constexpr uint32_t LUCIA = 0xD058819F, JASON = 0x072B3FF4;
constexpr uint64_t N_PLAYER_PED = 0x6471F11FF69D8A77ull, N_SET_WET = 0x8F175D3406300A44ull, N_CLEAR_WET = 0x255BC181638DF889ull;
constexpr const wchar_t* SECTION[2] = {L"Lucia", L"Jason"};
constexpr const char* NAME[2] = {"Lucia", "Jason"};

constexpr uint64_t EVERY_MS = 100;     // um olhar ao corpo a cada 0.1 s, nao a cada imagem
constexpr uint64_t CALM_MS = 600;      // espera depois de um carregamento ou troca de personagem
constexpr uint64_t SETTLE_MS = 8000;   // enquanto o jogo ainda veste o corpo, um valor novo dele e uma base nova
constexpr uint64_t FIGHT_MS = 10000;
constexpr int FIGHT_MAX = 30;          // mais reposicoes do que isto em 10 s: o controlo e do jogo

// ---- estado ------------------------------------------------------------------------------------
// O que esta escrito no corpo. Vive num bloco com nome do processo, para que um recarregar do plugin
// (hot-reload) nao tome os nossos valores pelos do jogo e some o ajuste duas vezes.
struct Input { float base, ours; int32_t written; };
struct Body {
    uint32_t magic;
    int32_t who;                     // 0 Lucia, 1 Jason, -1 nenhuma
    uint64_t ped;
    Input in[NI];
    float known[2][NI];              // a ultima base vista de cada personagem
    int32_t has_known[2];
    float own_size[2], size_ours;    // tamanho do jogo (0: por ler) e o que escrevemos (0: nada)
};
constexpr uint32_t BODY_MAGIC = 0x32475342;
Body g_body_local;
Body* g_body = &g_body_local;
float g_last_ours[2][NI];
bool g_has_ours[2][NI];

const vise_host_api_v1* g_host = nullptr;
vise_handle_t g_tick{};
const vise_menu_ext_v1* g_ext = nullptr;
vise_menu_ext_handle_t g_page = 0, g_row[NR]{}, g_head[NR]{}, g_status = 0;
uintptr_t g_base = 0;
bool g_bad_build = false;
wchar_t g_dir[MAX_PATH + 40], g_ini[MAX_PATH + 40];
int g_dir_len = 0;

Atomic<int> g_pending[2][NR];   // o que o menu mostra
Atomic<bool> g_on{true};
Atomic<int> g_shown{0};         // de quem sao as linhas do menu
Atomic<int> g_section{0};
enum { CMD_APPLY = 1, CMD_CANCEL = 2, CMD_RESET = 4, CMD_TOGGLE = 8, CMD_SECTION = 16, CMD_DEFAULTS = 32, CMD_RANDOM = 64 };
Atomic<unsigned> g_cmd{0};
int g_applied[2][NR];           // o que esta em vigor

struct Seen { float last; int n; bool here, has, gave_up; uint64_t since; };
Seen g_seen[NI];
uint64_t g_next = 0, g_calm_from = 0, g_settle_until = 0, g_start = 0, g_wet_next = 0;
uint64_t g_key_ped = 0, g_key_arch = 0;
int g_key_who = -1;
bool g_ready = false, g_force = false, g_pose_dirty = false, g_wet_on = false;
float g_size = 0;               // tamanho a segurar em cada imagem (0: nenhum)

// ---- pequenas ajudas ---------------------------------------------------------------------------
float absf(float v) { return v < 0 ? -v : v; }
float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
size_t len(const char* s) { size_t n = 0; while (s[n]) ++n; return n; }
bool finite(float v) { uint32_t b; __builtin_memcpy(&b, &v, 4); return (b & 0x7f800000u) != 0x7f800000u; }
template <int N = 256> struct Text {
    char s[N];
    int n = 0;
    Text() { s[0] = 0; }
    Text& operator<<(const char* t) { while (*t && n < int(sizeof s) - 1) s[n++] = *t++; s[n] = 0; return *this; }
    Text& operator<<(int v) {
        char b[12]; int k = 0; unsigned u = v < 0 ? 0u - unsigned(v) : unsigned(v);
        do b[k++] = char('0' + u % 10); while (u /= 10);
        if (v < 0) b[k++] = '-';
        while (k && n < int(sizeof s) - 1) s[n++] = b[--k];
        s[n] = 0; return *this;
    }
    bool same(const char* t) const { int i = 0; while (s[i] && s[i] == t[i]) ++i; return s[i] == t[i]; }
};
void say(const char* m, vise_log_level_t l = VISE_LOG_INFO) {
    if (!g_host || !g_host->log) return;
    static Text<512> t; t.n = 0; t << "[BodySurgery] " << m;  // so chamado no init e no tick
    g_host->log(g_host->ctx, l, vise_str_view_t{t.s, size_t(t.n)});
}
void status(const char* text) {
    static Text<> shown;
    if (shown.same(text) || !g_ext || !g_status) return;
    shown.n = 0; shown << text;
    g_ext->set_info_text(g_status, text);
}
bool copy(uintptr_t a, void* out, size_t n) {  // le sem rebentar se a memoria ja nao existir
    SIZE_T got = 0;
    return a > 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(a), out, n, &got) && got == n;
}
bool poke(uintptr_t a, const void* v, size_t n) {
    SIZE_T put = 0;
    return a > 0x10000 && WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(a), v, n, &put) && put == n;
}
template <class T> bool rd(uintptr_t a, T& v) { return copy(a, &v, sizeof v); }


// ---- ficheiro ----------------------------------------------------------------------------------
const wchar_t* path(wchar_t* out, const wchar_t* name) {
    memcpy(out, g_dir, size_t(g_dir_len) * 2);
    int k = 0;
    do out[g_dir_len + k] = name[k]; while (name[k++]);
    return out;
}
bool exists(const wchar_t* f) { return GetFileAttributesW(f) != INVALID_FILE_ATTRIBUTES; }
int ini_int(const wchar_t* file, const wchar_t* sec, const wchar_t* key, int def, int lo, int hi) {
    wchar_t b[16];
    if (!GetPrivateProfileStringW(sec, key, L"", b, 16, file)) return def;
    int i = 0, v = 0; bool neg = false;
    if (b[0] == L'-' || b[0] == L'+') neg = b[i++] == L'-';
    if (b[i] < L'0' || b[i] > L'9') return def;
    for (; b[i] >= L'0' && b[i] <= L'9' && v < 100000; ++i) v = v * 10 + (b[i] - L'0');
    if (neg) v = -v;
    return v < lo ? lo : v > hi ? hi : v;
}
bool save() {  // ficheiro novo ao lado e troca no fim: um corte a meio nao estraga o que la estava
    static Text<8192> t; t.n = 0;
    t << "; BodySurgery 2.0.1 - body sliders: hundredths added to the game's own body (47 = +0.47)\r\n[Mod]\r\nenabled=" << int(g_on) << "\r\n";
    for (int w = 0; w < 2; ++w) {
        t << "\r\n[" << NAME[w] << "]\r\n";
        for (int r = 0; r < NR; ++r) t << ROWS[r].key << "=" << g_applied[w][r] << "\r\n";
    }
    static wchar_t tmp[MAX_PATH + 40];
    path(tmp, L"BodySurgery.ini.tmp");
    HANDLE f = CreateFileW(tmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    const bool ok = WriteFile(f, t.s, DWORD(t.n), &put, nullptr) && put == DWORD(t.n);
    CloseHandle(f);
    return ok && MoveFileExW(tmp, g_ini, MOVEFILE_REPLACE_EXISTING);
}
void load() {
    const bool mine = exists(g_ini);
    if (mine) g_on = ini_int(g_ini, L"Mod", L"enabled", 1, 0, 1) != 0;
    for (int w = 0; w < 2; ++w)
        for (int r = 0; r < NR; ++r)
            g_pending[w][r] = g_applied[w][r] = mine ? ini_int(g_ini, SECTION[w], ROWS[r].wkey, ROWS[r].def, ROWS[r].lo, ROWS[r].hi) : ROWS[r].def;
    if (mine) return;
    static wchar_t old[MAX_PATH + 40];  // primeira vez: os valores do Corpo Leve 1.0.0
    if (!exists(path(old, L"corpo_leve.ini")) && !exists(path(old, L"disabled\\corpo_leve.ini"))) return;
    g_on = ini_int(old, L"Mod", L"ligado", 1, 0, 1) != 0;
    for (int w = 0; w < 2; ++w)
        for (const Old& o : OLD) g_pending[w][o.now] = g_applied[w][o.now] = ini_int(old, SECTION[w], o.was, 0, ROWS[o.now].lo, ROWS[o.now].hi);
    say(save() ? "values imported from corpo_leve.ini" : "values read from corpo_leve.ini, but BodySurgery.ini could not be saved");
}

// ---- jogo --------------------------------------------------------------------------------------
bool native(uint64_t h, bool arg0, uint64_t& out) {
    vise_native_ctx_v1 c{};
    c.size = sizeof c;
    c.arg_count = arg0 ? 1 : 0;
    if (g_host->invoke_native(g_host->ctx, h, &c) != VISE_OK || !c.return_count) return false;
    out = c.returns[0];
    return true;
}
bool loading() {
    uint64_t v = 0;
    constexpr uint64_t ASK[] = {N_LOADING, N_FADED};
    for (uint64_t h : ASK)
        if (!native(h, false, v) || uint8_t(v)) return true;  // sem resposta: melhor nao tocar em nada
    return false;
}
int played() {
    uint64_t v = 0;
    if (!native(N_CHARACTER, true, v)) return -1;
    return uint32_t(v) == LUCIA ? 0 : uint32_t(v) == JASON ? 1 : -1;
}
bool site_ok(const Site& s) {
    uint8_t b[16];
    if (!copy(g_base + s.rva, b, sizeof b)) return false;
    for (int i = 0; i < 16; ++i) if (b[i] != s.bytes[i]) return false;
    return true;
}
bool find_game() {
    if (g_base) return true;
    vise_target_image_info_v1 i{};
    i.size = sizeof i;
    if (g_host->target_image(g_host->ctx, &i) != VISE_OK || !i.base_address) return false;
    g_base = uintptr_t(i.base_address);
    if (i.image_size > RVA_TYPE3 && site_ok(S_ENTITY_FROM_ID) && site_ok(S_SET_FLOAT_PARAM)) {
        say("game recognised, body controls ok");
        return true;
    }
    g_base = 0;
    if (GetTickCount64() - g_start > 20000) {
        g_bad_build = true;
        say("the game code is not 1.0.2.1: the mod stays off and touches nothing", VISE_LOG_ERROR);
    }
    return false;
}
uintptr_t slot_of(uintptr_t obj, size_t t) {
    uint8_t k[6];
    if (!copy(obj + 0x18 + t * 6, k, 6)) return 0;
    for (uint8_t s : k)
        if (s != 0x1E) { uintptr_t v = 0; return rd(obj + 0xA0 + size_t(s) * 8, v) ? v : 0; }
    return 0;
}
uintptr_t store_of(uintptr_t ped) {
    uint32_t id = 0;
    static uint8_t t1 = 0, t2 = 0, t3 = 0;  // numeros de tipo do jogo: fixos depois de ele arrancar
    static bool types = false;
    uint8_t i = 0xFF;
    if (!types || !g_ready) types = rd(g_base + RVA_TYPE1, t1) && rd(g_base + RVA_TYPE2, t2) && rd(g_base + RVA_TYPE3, t3);
    if (!types || !rd(ped + 0x9C, id)) return 0;
    const uintptr_t ent = reinterpret_cast<uintptr_t (*)(uint32_t)>(g_base + S_ENTITY_FROM_ID.rva)(id);
    uintptr_t x = ent ? slot_of(ent, t3) : 0, obj = 0, c = 0, s = 0;
    if (!x || !rd(x + 8, obj) || !obj) return 0;
    const uintptr_t a = slot_of(obj, t1);
    if (!a || !rd(a + 0x18, c) || !c || !rd(c + 0xC0 + t2, i) || i == 0xFF || !rd(c + 0x10 + size_t(i) * 8, s)) return 0;
    return s;
}
// Le os nossos controlos do corpo para g_seen. false: o corpo ainda nao os tem.
// Onde esta cada controlo guarda-se por 2 s (nunca enquanto o jogo ainda veste o corpo), e os valores vem
// num bloco so: em repouso sao poucas leituras em vez de uma por controlo.
bool read_body(uintptr_t store, float (&now)[NI], uint64_t t) {
    struct Dof { uint32_t id, type; uint16_t pad, slot; };
    static_assert(sizeof(Dof) == 12);
    struct Head { uintptr_t list; uint8_t a[0x28]; uint32_t n, b; uint8_t c[0x10]; uintptr_t frame; } h;  // store + 0x20
    static_assert(offsetof(Head, n) == 0x30 && offsetof(Head, frame) == 0x48);
    static Dof buf[512];
    static float block[4096];
    static uint16_t slot[NI];
    static uintptr_t c_store = 0, c_list = 0;
    static uint32_t c_n = 0, lo = 0, hi = 0;
    static uint64_t c_at = 0;
    if (!rd(store + 0x20, h) || !h.list || !h.frame || !h.n || h.n > 50000) return false;
    if (store != c_store || h.list != c_list || h.n != c_n || t - c_at > 2000 || t < g_settle_until || !g_ready) {
        c_store = 0;
        for (Seen& s : g_seen) s.here = false;
        lo = 0xFFFF, hi = 0;
        int found = 0;
        for (uint32_t at = 0; at < h.n; at += 512) {
            const uint32_t m = h.n - at < 512 ? h.n - at : 512;
            if (!copy(h.list + size_t(at) * 12, buf, size_t(m) * 12)) return false;
            for (uint32_t k = 0; k < m; ++k) {
                if (buf[k].type != DOF_BODY || !buf[k].id) continue;
                for (int i = 0; i < NI; ++i) {
                    if (buf[k].id != input_id(i)) continue;
                    g_seen[i].here = true;
                    slot[i] = buf[k].slot;
                    if (slot[i] < lo) lo = slot[i];
                    if (slot[i] > hi) hi = slot[i];
                    ++found;
                    break;
                }
            }
        }
        if (!found) return false;
        c_store = store, c_list = h.list, c_n = h.n, c_at = t;
    }
    const bool whole = hi - lo < 4096 && copy(h.frame + size_t(lo) * 4, block, size_t(hi - lo + 1) * 4);
    for (int i = 0; i < NI; ++i) {
        float v = 0;
        g_seen[i].has = g_seen[i].here && (whole ? (v = block[slot[i] - lo], true) : rd(h.frame + size_t(slot[i]) * 4, v)) && finite(v);
        now[i] = g_seen[i].has ? v : 0.f;
    }
    return true;
}
void put(uintptr_t store, uint32_t id, float v) {
    reinterpret_cast<void (*)(uintptr_t, uint32_t, float)>(g_base + S_SET_FLOAT_PARAM.rva)(store, id, v);
}


#include "pose.inc"

// ---- altura e pele molhada -----------------------------------------------------------------------
// O tamanho esta em quatro matrizes do ped (tamanho - 1, em dois sitios de cada). O jogo repoe o dele quando
// move a personagem, por isso este e o unico valor que se confirma em cada imagem.
float hold_size(uintptr_t ped, float want) {  // devolve o tamanho que la estava, 0 se nao se le
    float pm[16], was = 0;
    uintptr_t a = 0, b = 0;
    if (!copy(ped + 0x40, pm, sizeof pm)) return 0;
    rd(ped + 0x28, a), rd(ped + 0x38, b);
    const uintptr_t mats[4] = {ped + 0x40, a > 0x10000 ? a + 0x160 : 0, a > 0x10000 ? a + 0x1E0 : 0, b > 0x10000 ? b + 0x50 : 0};
    for (int k = 0; k < 4; ++k) {
        float m[16];
        if (!mats[k] || !copy(mats[k], m, sizeof m)) continue;
        if (!finite(m[7]) || !finite(m[11]) || absf(m[7]) > 0.3f || absf(m[11]) > 0.3f || absf(m[7] - m[11]) > 1e-5f) continue;
        if (!(absf(m[12] - pm[12]) <= 1.f && absf(m[13] - pm[13]) <= 1.f && absf(m[14] - pm[14]) <= 1.f)) continue;  // nao e a dela
        if (k == 0) was = 1.f + m[7];
        const float w = want - 1.f;
        if (want > 0 && absf(m[7] - w) >= 1e-5f) poke(mats[k] + 0x1C, &w, 4), poke(mats[k] + 0x2C, &w, 4);
    }
    return was;
}
void size_step(uintptr_t ped, int who, const int* v) {
    Body& b = *g_body;
    const float now = hold_size(ped, 0);
    if (now < 0.9f || now > 1.26f) { g_size = 0; return; }
    if (!(b.size_ours > 0 && absf(now - b.size_ours) < 1e-4f)) b.own_size[who] = now;  // o que la esta e do jogo
    const float own = b.own_size[who], want = float(v[R_HEIGHT]) / 1000.f;
    if (own > 0 && g_on && want > own + 0.0015f) { g_size = b.size_ours = want; hold_size(ped, want); return; }
    if (b.size_ours > 0 && own > 0) hold_size(ped, own);
    g_size = b.size_ours = 0;
}
void wet_step(const int* v, uint64_t t) {
    const int wet = g_on ? v[R_WET] : 0;
    if ((!wet && !g_wet_on) || t < g_wet_next) return;
    g_wet_next = t + 500;
    vise_native_ctx_v1 c{};
    c.size = sizeof c;
    if (g_host->invoke_native(g_host->ctx, N_PLAYER_PED, &c) != VISE_OK || c.return_count < 2 || !(c.returns[0] | c.returns[1])) return;
    vise_native_ctx_v1 d{};
    d.size = sizeof d, d.arg_count = wet ? 3 : 2, d.args[0] = c.returns[0], d.args[1] = c.returns[1];
    const float f = float(wet) / 100.f;
    uint32_t bits; __builtin_memcpy(&bits, &f, 4);
    d.args[2] = bits;
    if (g_host->invoke_native(g_host->ctx, wet ? N_SET_WET : N_CLEAR_WET, &d) == VISE_OK) g_wet_on = wet != 0;
}

// ---- o ajuste ----------------------------------------------------------------------------------
float share(int who, int i) {  // a parte do ajuste que vai para esta entrada
    const Ctl& c = CTLS[i >> 1];
    const int* v = g_applied[who];
    float a = !g_on ? 0.f : float(v[c.row]);
    if (g_on && c.all >= 0) a += float(v[c.all ? R_MUSCLE : R_FAT]) + float(v[c.all ? R_RMUSCLE : R_RFAT]) * c.w;
    a /= 100.f;
    if (i & 1) return a < 0 ? -a : 0.f;
    return a < 0 && c.less && g_seen[i + 1].here ? 0.f : a;
}
void forget_body() { g_ready = false; g_size = 0; g_calm_from = GetTickCount64(); }
float shown(int w, int r) { return float(int(g_pending[w][r])) / float(ROWS[r].div); }
void refresh_rows(int who) {
    if (g_ext) for (int r = 0; r < NR; ++r) g_ext->set_float(g_row[r], shown(who, r));
}
bool on_page(int r, int sec, int who) { return ROWS[r].sec == sec && !(who == 1 && (r == R_CHEST_L || r == R_CHEST_L + 1)); }
void show_section() {
    if (!g_ext) return;
    const int s = g_section, w = g_shown;
    for (int r = 0; r < NR; ++r) {
        if (g_head[r]) g_ext->set_visible(g_head[r], ROWS[r].sec == s);
        g_ext->set_visible(g_row[r], on_page(r, s, w));
    }
}
int random_below(int n) {
    static uint32_t x = 0;
    if (!x) { LARGE_INTEGER q; QueryPerformanceCounter(&q); x = uint32_t(q.QuadPart) | 1; }
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    return int(x % uint32_t(n));
}
void commands() {
    const unsigned cmd = g_cmd.swap(0);
    if (!cmd) return;
    const int w = g_shown, sec = g_section;
    for (int r = 0; r < NR; ++r) {
        if (cmd & CMD_CANCEL) g_pending[w][r] = g_applied[w][r];
        if ((cmd & CMD_RESET) || ((cmd & CMD_DEFAULTS) && ROWS[r].sec == sec)) g_pending[w][r] = ROWS[r].def;
        // Surprise me: so sliders do corpo, ate 0.4 para cada lado (em Body: todas as partes)
        if ((cmd & CMD_RANDOM) && ROWS[r].kind == K_CTL && (sec == S_BODY ? ROWS[r].sec != S_BODY : ROWS[r].sec == sec)) {
            const int lo = ROWS[r].lo < -40 ? -40 : -15;
            g_pending[w][r] = lo + random_below(41 - lo);
        }
        if (cmd & (CMD_APPLY | CMD_RESET)) g_applied[w][r] = g_pending[w][r];
    }
    if (cmd & (CMD_CANCEL | CMD_RESET | CMD_DEFAULTS | CMD_RANDOM)) refresh_rows(w);
    if (cmd & CMD_SECTION) show_section();
    if (cmd & (CMD_APPLY | CMD_RESET | CMD_TOGGLE)) {
        g_force = g_pose_dirty = true;
        g_wet_next = 0;
        if (!save()) say("could not save BodySurgery.ini (protected folder?)", VISE_LOG_WARN);
    }
}
void step(uint64_t t) {
    if (const bool m = GetModuleHandleW(L"modmee.asi"); m || GetModuleHandleW(L"corpo_leve.asi")) {
        status(m ? "Paused: remove modmee.asi first" : "Paused: remove corpo_leve.asi first");
        forget_body();
        return;
    }
    if (g_bad_build) { status("Game version not supported"); return; }
    if (!find_game()) { status("Waiting for the game"); return; }
    uint64_t ped = 0, arch = 0;
    const int who = loading() ? -1 : played();
    if (who < 0 || !rd(g_base + RVA_PLAYER_PED, ped) || !ped || !rd(ped + 0x20, arch)) {
        status("Waiting for the character"); g_key_who = -1; forget_body(); return;
    }
    if (who != g_key_who || ped != g_key_ped || arch != g_key_arch) {  // carregamento, troca ou corpo novo
        g_key_who = who, g_key_ped = ped, g_key_arch = arch;
        forget_body();
        if (g_shown.swap(who) != who) refresh_rows(who), show_section();
        return;
    }
    if (t - g_calm_from < CALM_MS) return;
    const uintptr_t store = store_of(ped);
    static float now[NI];
    if (!store || !read_body(store, now, t)) { status("Waiting for the body"); return; }

    Body& b = *g_body;
    if (b.ped != ped) b.size_ours = 0;
    if (!g_ready) {  // corpo novo: quais destes valores sao do jogo?
        const bool same_ped = b.ped == ped, same_who = same_ped && b.who == who;
        for (int i = 0; i < NI; ++i) {
            Input& in = b.in[i];
            const bool ours = same_ped && in.written && g_seen[i].here && absf(now[i] - in.ours) <= SAME;
            const bool saved_ours = !ours && !same_who && g_seen[i].here && b.has_known[who] && g_has_ours[who][i] && absf(now[i] - g_last_ours[who][i]) <= 0.01f;
            if (saved_ours) {
                in.base = b.known[who][i];
                in.written = 1;
            } else {
                if (!(ours && same_who)) in.base = ours ? (b.has_known[who] ? b.known[who][i] : 0.f) : now[i];
                in.written = ours;  // ainda esta la o nosso (ou o da outra personagem): sera corrigido abaixo
            }
            in.ours = now[i];
            g_seen[i].last = now[i], g_seen[i].n = 0, g_seen[i].gave_up = false;
        }
        b.who = who, b.ped = ped;
        g_ready = g_force = g_pose_dirty = true;
        g_settle_until = t + SETTLE_MS;
    }
    int wrote = 0, active = 0, lost = 0;
    for (int i = 0; i < NI; ++i) {
        Input& in = b.in[i];
        Seen& s = g_seen[i];
        if (!s.here) { in.written = 0; g_has_ours[who][i] = false; continue; }
        const float add = share(who, i);
        const bool still = absf(now[i] - s.last) <= SAME;
        s.last = now[i];
        if (g_force) s.n = 0, s.gave_up = false;
        const bool is_ours = in.written && absf(now[i] - in.ours) <= SAME;
        if (!is_ours && absf(now[i] - in.base) > SAME && (t < g_settle_until || !in.written)) {
            if (!still) { if (add != 0) g_next = t + EVERY_MS; continue; }  // ainda a mexer: espera que pare
            in.base = now[i];
        }
        if (add == 0 && !in.written) { b.known[who][i] = in.base; g_has_ours[who][i] = false; continue; }  // do jogo
        b.known[who][i] = in.base;
        const float want = add == 0 ? in.base : clampf(in.base + add, CTL_MIN, CTL_MAX);
        const bool equal = s.has && absf(now[i] - want) <= SAME;
        if (add != 0) ++active;
        if (equal && !g_force) { in.ours = want; in.written = add != 0; g_has_ours[who][i] = (add != 0); g_last_ours[who][i] = want; continue; }
        if (s.gave_up) { g_has_ours[who][i] = false; ++lost; continue; }
        if (in.written && !is_ours && !g_force) {  // o jogo repos o valor dele
            if (!s.n || t - s.since > FIGHT_MS) s.n = 0, s.since = t;
            if (++s.n > FIGHT_MAX) { s.gave_up = true; ++lost; continue; }
        }
        put(store, input_id(i), want);
        in.ours = want, in.written = 1, s.last = want; g_has_ours[who][i] = (add != 0); g_last_ours[who][i] = want;
        ++wrote;
    }
    b.has_known[who] = 1;
    if (g_force) { Text<> m; m << NAME[who] << ": " << wrote << " controls written, " << active << " adjusted"; say(m.s); }
    g_force = false;
    size_step(ped, who, g_applied[who]);
    wet_step(g_applied[who], t);
    pose_step(ped, g_applied[who], who, g_pose_dirty, t);
    g_pose_dirty = false;

    int waiting = 0, set = 0;
    for (int r = 0; r < NR; ++r) waiting += g_pending[who][r] != g_applied[who][r], set += g_applied[who][r] != ROWS[r].def;
    Text<> m; m << NAME[who] << " · ";
    if (waiting) m << waiting << (waiting == 1 ? " change to apply" : " changes to apply");
    else if (!g_on) m << "off";
    else if (lost) m << "applied (" << lost << " held by the game)";
    else if ((g_pose_state == 2 || g_pose_fault) && pose_wanted(g_applied[who], who)) m << "applied, except fit and motion";
    else m << (set ? "applied" : "original body");
    status(m.s);
}

// ---- menu --------------------------------------------------------------------------------------
void VISE_CALL on_value(void* u, float v) {
    const int r = int(reinterpret_cast<intptr_t>(u));
    if (r < 0 || r >= NR || !finite(v)) return;
    const float x = clampf(v * float(ROWS[r].div), float(ROWS[r].lo), float(ROWS[r].hi));
    g_pending[g_shown][r] = int(x + (x < 0 ? -0.5f : 0.5f));
}
void VISE_CALL on_command(void* u) { g_cmd.set_bits(unsigned(reinterpret_cast<uintptr_t>(u))); }
void VISE_CALL on_toggle(void*, int32_t on) { g_on = on != 0; g_cmd.set_bits(CMD_TOGGLE); }
void VISE_CALL on_section(void*, int32_t s) { if (s >= 0 && s < S_COUNT) { g_section = s; g_cmd.set_bits(CMD_SECTION); } }

const vise_menu_ext_v1* find_menu() {
    HMODULE m = GetModuleHandleW(L"vise-menu.asi");
    if (!m) return nullptr;
    auto get = reinterpret_cast<vise_menu_get_ext_v1_fn>(reinterpret_cast<void*>(GetProcAddress(m, "vise_menu_get_ext_v1")));
    const vise_menu_ext_v1* e = get ? get() : nullptr;
    return e && e->abi_major == 1 && e->size >= sizeof(vise_menu_ext_v1) ? e : nullptr;
}
bool attach() {
    const vise_menu_ext_v1* e = find_menu();
    constexpr const char* P = "body_surgery";
    if (!e || e->register_submenu(P, "BodySurgery", "Body editor. Move the sliders, then choose Apply.", &g_page) != VISE_OK) return false;
    vise_menu_ext_handle_t h = 0;
    const auto cmd = [&](const char* label, const char* desc, unsigned c) { return e->register_action(P, label, desc, on_command, reinterpret_cast<void*>(uintptr_t(c)), &h) == VISE_OK; };
    bool ok = e->register_info(P, "Status", "Starting", &g_status) == VISE_OK;
    ok &= cmd("Apply", "Puts every section on the body and saves it for next time.", CMD_APPLY);
    ok &= cmd("Discard changes", "Back to the last applied values.", CMD_CANCEL);
    ok &= e->register_toggle(P, "Enabled", "Off shows the game's own body and keeps your values.", g_on, on_toggle, nullptr, &h) == VISE_OK;
    ok &= e->register_list(P, "Section", "Which part of the body the rows below belong to.", SECTIONS, S_COUNT, g_section, on_section, nullptr, &h) == VISE_OK;
    ok &= cmd("Return to Defaults (this section)", "Choose Apply to see it.", CMD_DEFAULTS);
    ok &= cmd("Surprise me (this section)", "Random body sliders. In Body: every part. Choose Apply to see it.", CMD_RANDOM);
    for (int r = 0; r < NR; ++r) {
        const Row& R = ROWS[r];
        g_head[r] = 0;
        if (R.header) ok &= e->register_header(P, R.header, &g_head[r]) == VISE_OK;
        ok &= e->register_float(P, R.label, R.desc, shown(g_shown, r), float(R.lo) / float(R.div), float(R.hi) / float(R.div), 1.f / float(R.div), on_value,
                                reinterpret_cast<void*>(intptr_t(r)), &g_row[r]) == VISE_OK;
    }
    ok &= cmd("Reset everything", "The original body, every section. Applied at once.", CMD_RESET);
    if (!ok) { e->unregister_submenu(g_page); g_page = g_status = 0; return false; }
    g_ext = e;
    show_section();
    say("menu ready: Extensions & Custom Menus > BodySurgery");
    return true;
}
void VISE_CALL tick(void*, double) {
    const uint64_t t = GetTickCount64();
    if (g_size > 0) {  // so com altura mudada
        uint64_t ped = 0;
        if (rd(g_base + RVA_PLAYER_PED, ped) && ped == g_key_ped) hold_size(ped, g_size);
    }
    if (!g_cmd && t < g_next) return;  // quase todas as imagens acabam aqui
    g_next = t + EVERY_MS;
    static bool said = false;
    if (!g_ext && !attach() && !said && t - g_start > 10000) {
        said = true;
        say("no vise-menu with number rows found: update VISE. The values of the .ini are still applied", VISE_LOG_WARN);
    }
    commands();
    step(t);
}
void share_state() {
    wchar_t name[40] = L"Local\\BodySurgery.v2.";
    int n = 0; while (name[n]) ++n;
    for (DWORD p = GetCurrentProcessId(); p; p >>= 4) name[n++] = L"0123456789abcdef"[p & 15];
    name[n] = 0;
    // O handle fica aberto de proposito: o bloco tem de durar mais do que este modulo.
    HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Body), name);
    void* v = h ? MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Body)) : nullptr;
    if (!v) return;
    g_body = static_cast<Body*>(v);
    if (g_body->magic != BODY_MAGIC) memset(g_body, 0, sizeof(Body)), g_body->magic = BODY_MAGIC, g_body->who = -1;
}
HMODULE g_self = nullptr;
}  // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!host || !info || host->abi_major != 1 || host->size < offsetof(vise_host_api_v1, target_image) + sizeof(void*)) return VISE_ERR_ABI_MISMATCH;
    if (g_host) return VISE_ERR_ALREADY_REGISTERED;
    auto view = [](const char* s) { return vise_str_view_t{s, len(s)}; };
    *info = vise_plugin_info_v1{sizeof(vise_plugin_info_v1), 1, 2, view("BodySurgery"), view("2.0.1"), view("BodySurgery (from Modmee; KLVS and Z-ROX)")};
    g_host = host;
    g_start = g_calm_from = GetTickCount64();
    DWORD n = GetModuleFileNameW(g_self, g_dir, MAX_PATH);
    if (!n || n >= MAX_PATH) { g_host = nullptr; return VISE_ERR_INTERNAL; }
    while (n && g_dir[n - 1] != L'\\' && g_dir[n - 1] != L'/') --n;
    g_dir_len = int(n);
    path(g_ini, L"BodySurgery.ini");
    share_state();
    load();
    const vise_status_t s = host->register_tick(host->ctx, tick, nullptr, &g_tick);
    if (s != VISE_OK) { g_host = nullptr; return s; }
    return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {
    if (!g_host) return;
    if (g_ext && find_menu() == g_ext) g_ext->unregister_submenu(g_page);
    g_ext = nullptr;
    pose_stop();
    g_host->unregister_tick(g_host->ctx, g_tick);
    g_host = nullptr;
}
extern "C" BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) g_self = h, DisableThreadLibraryCalls(h);
    return TRUE;
}
