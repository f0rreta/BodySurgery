// As linhas do menu. Os valores guardam-se como inteiros: valor mostrado = v / div.
enum Section { S_BODY, S_CHEST, S_BELLY, S_HIPS, S_LEGS, S_ARMS, S_BACK, S_NECK, S_FIT, S_COUNT };
constexpr const char* SECTIONS[S_COUNT] = {"Body", "Chest", "Belly", "Hips", "Legs", "Arms", "Back", "Neck", "Fit & Motion"};
enum Kind { K_CTL, K_SIZE, K_WET, K_PROP, K_FIT, K_MOTION };  // quem aplica a linha
struct Row { const char* key; const wchar_t* wkey; int sec, kind; const char* label; const char* desc; int lo, hi, def, div; const char* header; };
#define R(k, sec, kind, label, desc, lo, hi, def, div, head) {k, L##k, sec, kind, label, desc, lo, hi, def, div, head}
#define PAIR(k, sec, label) R(k, sec, K_CTL, label, "", -150, 150, 0, 100, nullptr)
#define ONE(k, sec, label) R(k, sec, K_CTL, label, "", -50, 150, 0, 100, nullptr)
#define PROP(k, label) R(k, S_BODY, K_PROP, label, "Percent. 100 is the game's own.", 75, 135, 100, 1, nullptr)
#define FITR(k, label) R(k, S_FIT, K_FIT, label, "Centimetres outward (+) or inward (-).", -60, 100, 0, 10, nullptr)
constexpr const char* ADD = "Added to every part of the body.";
constexpr const char* REG = "Weighted change, stronger on some parts than on others.";
constexpr Row ROWS[] = {
    R("height", S_BODY, K_SIZE, "Height and build", "Only taller than the character's own size has an effect.", 942, 1250, 942, 1000, "The whole body"),
    R("body_fat", S_BODY, K_CTL, "Body fat (all parts together)", ADD, -100, 120, 0, 100, nullptr),
    R("muscle", S_BODY, K_CTL, "Muscle (all parts together)", ADD, -40, 120, 0, 100, nullptr),
    R("regional_fat", S_BODY, K_CTL, "Regional fat", REG, -100, 100, 0, 100, nullptr),
    R("regional_muscle", S_BODY, K_CTL, "Regional muscle", REG, -100, 100, 0, 100, nullptr),
    R("wet_skin", S_BODY, K_WET, "Wet skin", "Percent. 0 leaves it to the game.", 0, 100, 0, 1, nullptr),
    R("waist", S_BODY, K_PROP, "Waist", "Percent. 100 is the game's own.", 75, 135, 100, 1, "Bone proportions"),
    PROP("left_hip", "Left hip"), PROP("right_hip", "Right hip"), PROP("left_thigh", "Left thigh"), PROP("right_thigh", "Right thigh"),
    PROP("left_calf", "Left calf"), PROP("right_calf", "Right calf"), PROP("left_chest", "Left chest"), PROP("right_chest", "Right chest"),
    R("clothes_follow", S_BODY, K_PROP, "Clothes follow shape", "Percent. How much the clothes go along with these proportions.", 0, 100, 100, 1, nullptr),

    ONE("chest_muscle", S_CHEST, "Chest muscle"), PAIR("chest_fat", S_CHEST, "Chest fat"), PAIR("chest_height", S_CHEST, "Chest height"),
    PAIR("breast_height", S_CHEST, "Breast height"), PAIR("breast_size", S_CHEST, "Breast size"), ONE("breast_roundness", S_CHEST, "Breast roundness"),
    PAIR("breasts_apart", S_CHEST, "Breasts apart"), PAIR("cleavage", S_CHEST, "Cleavage"),

    ONE("belly_muscle", S_BELLY, "Belly muscle"), PAIR("belly_fat", S_BELLY, "Belly fat"), ONE("belly_roundness", S_BELLY, "Belly roundness"),
    PAIR("love_handles", S_BELLY, "Love handles"), ONE("love_handles_muscle", S_BELLY, "Love handles muscle"),

    ONE("hips_muscle", S_HIPS, "Hips muscle"), PAIR("hips_fat", S_HIPS, "Hips fat"), ONE("hip_width", S_HIPS, "Hip width"), PAIR("hip_height", S_HIPS, "Hip height"),
    ONE("butt_muscle", S_HIPS, "Butt muscle"), PAIR("butt_fat", S_HIPS, "Butt fat"), ONE("butt_size", S_HIPS, "Butt size"),

    ONE("thighs_muscle", S_LEGS, "Thighs muscle"), PAIR("thighs_fat", S_LEGS, "Thighs fat"), ONE("calves_muscle", S_LEGS, "Calves muscle"), PAIR("calves_fat", S_LEGS, "Calves fat"),

    ONE("shoulders_muscle", S_ARMS, "Shoulders muscle"), PAIR("shoulders_fat", S_ARMS, "Shoulders fat"), ONE("upper_arms_muscle", S_ARMS, "Upper arms muscle"),
    PAIR("upper_arms_fat", S_ARMS, "Upper arms fat"), ONE("biceps_muscle", S_ARMS, "Biceps muscle"), ONE("triceps_muscle", S_ARMS, "Triceps muscle"),
    ONE("forearms_muscle", S_ARMS, "Forearms muscle"), PAIR("forearms_fat", S_ARMS, "Forearms fat"),

    ONE("back_muscle", S_BACK, "Back muscle"), PAIR("back_fat", S_BACK, "Back fat"),
    ONE("neck_muscle", S_NECK, "Neck muscle"), PAIR("neck_fat", S_NECK, "Neck fat"),

    R("fit_chest", S_FIT, K_FIT, "Clothes at the chest", "Centimetres outward (+) or inward (-).", -60, 100, 0, 10, "Clothes fit"),
    FITR("fit_waist", "Clothes at the waist"), FITR("fit_hips", "Clothes at the hips"), FITR("fit_legs", "Clothes at the legs"),
    FITR("fit_shoulders", "Clothes at the shoulders and neck"), FITR("fit_bust", "Bust of the clothes"),
    R("shoulder_width", S_FIT, K_FIT, "Shoulder width (each side)", "Centimetres.", 0, 100, 0, 10, "Build"),
    R("arm_length", S_FIT, K_FIT, "Arm length", "Centimetres.", 0, 100, 0, 10, nullptr),
    R("breast_bounce", S_FIT, K_MOTION, "Breast bounce", "Percent. 0 is the game's own motion.", 0, 200, 0, 1, "Motion"),
    R("butt_bounce", S_FIT, K_MOTION, "Butt bounce", "Percent. 0 is the game's own motion.", 0, 200, 0, 1, nullptr),
    R("bounce_softness", S_FIT, K_MOTION, "Bounce softness", "Percent. Higher swings slower.", 0, 100, 50, 1, nullptr),
    R("bounce_settling", S_FIT, K_MOTION, "Bounce settling", "Percent. Higher swings on for longer.", 0, 100, 50, 1, nullptr),
    R("butt_height", S_FIT, K_MOTION, "Butt height", "Millimetres.", -25, 25, 0, 1, nullptr),
};
constexpr int NR = int(sizeof ROWS / sizeof *ROWS);
constexpr bool eq(const char* a, const char* b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
consteval int row(const char* key) {  // nome errado: nao compila
    for (int i = 0; i < NR; ++i) if (eq(ROWS[i].key, key)) return i;
    __builtin_unreachable();
}
constexpr int R_HEIGHT = row("height"), R_FAT = row("body_fat"), R_MUSCLE = row("muscle"), R_RFAT = row("regional_fat"), R_RMUSCLE = row("regional_muscle"),
              R_WET = row("wet_skin"), R_PROP = row("waist"), R_FOLLOW = row("clothes_follow"), R_CHEST_L = row("left_chest"), R_FIT = row("fit_chest"),
              R_MOTION = row("breast_bounce");
static_assert(R_FOLLOW - R_PROP == 9 && R_MOTION - R_FIT == 8);

// Os controlos do jogo. more/less: uma entrada para "mais" e outra para "menos". all: 0 gordura, 1 musculo, -1 nenhum.
// w: o peso da parte em Regional fat / Regional muscle (Modmee core/regional.hpp).
struct Ctl { uint32_t more, less; int row, all; float w; };
constexpr Ctl CTLS[] = {
    {0x722b3991, 0xe79422cf, row("back_fat"), 0, .75f},     {0xefc858c0, 0x74a5940e, row("belly_fat"), 0, 1.f},
    {0xb65f7951, 0x1d70bfc2, row("butt_fat"), 0, .9f},      {0x4c92b04a, 0xb3925c52, row("calves_fat"), 0, .55f},
    {0xfbc18785, 0x47164eb7, row("chest_fat"), 0, .8f},     {0x7e5f130b, 0x49c5ac98, row("forearms_fat"), 0, .4f},
    {0x0978bf99, 0x596b89f1, row("hips_fat"), 0, .85f},     {0xb0c81e7f, 0x9ffec641, row("love_handles"), 0, .9f},
    {0x334633c1, 0xefc4dbff, row("neck_fat"), 0, .35f},     {0x6d8264ca, 0xfb039566, row("shoulders_fat"), 0, .55f},
    {0x525a6395, 0x7636ca63, row("thighs_fat"), 0, .95f},   {0xc8a41369, 0x5a7029e5, row("upper_arms_fat"), 0, .65f},
    {0x083e8443, 0, row("back_muscle"), 1, .9f},            {0x860a629a, 0, row("belly_muscle"), 1, .6f},
    {0x2267feeb, 0, row("butt_muscle"), 1, .75f},           {0x798aa11f, 0, row("calves_muscle"), 1, .8f},
    {0xf8ca1901, 0, row("chest_muscle"), 1, 1.f},           {0x33c4e1ea, 0, row("forearms_muscle"), 1, .75f},
    {0xfc1aaed3, 0, row("hips_muscle"), 1, .65f},           {0x3f088cd7, 0, row("love_handles_muscle"), 1, .55f},
    {0x97d111cf, 0, row("neck_muscle"), 1, .5f},            {0xab82da7b, 0, row("shoulders_muscle"), 1, 1.f},
    {0x9e37dc2e, 0, row("thighs_muscle"), 1, .9f},          {0x37657a6b, 0, row("upper_arms_muscle"), 1, 1.f},
    {0xc0fd5915, 0, row("biceps_muscle"), 1, .75f},         {0xa981e727, 0, row("triceps_muscle"), 1, .8f},
    {0xa064c82b, 0x9b89a2b0, row("chest_height"), -1, 0},   {0xf9bc636e, 0x12b6dd5f, row("breast_height"), -1, 0},
    {0x377b0101, 0x48f90678, row("breast_size"), -1, 0},    {0x8a7d0c78, 0, row("breast_roundness"), -1, 0},
    {0xb3e7142f, 0x36c800c8, row("breasts_apart"), -1, 0},  {0xf9dc7b4c, 0xc7717edf, row("cleavage"), -1, 0},
    {0xa1aede2a, 0, row("belly_roundness"), -1, 0},         {0x6c83d62b, 0, row("hip_width"), -1, 0},
    {0xa64a2b22, 0xee16a69c, row("hip_height"), -1, 0},     {0x5a502ae2, 0, row("butt_size"), -1, 0},
};
constexpr int NC = int(sizeof CTLS / sizeof *CTLS), NI = NC * 2;

// Os nomes do Corpo Leve 1.0.0, para trazer os valores de la.
struct Old { const wchar_t* was; int now; };
constexpr Old OLD[] = {
    {L"gordura", R_FAT}, {L"musculo", R_MUSCLE}, {L"peito_musculo", row("chest_muscle")}, {L"peito_gordura", row("chest_fat")},
    {L"peito_altura", row("chest_height")}, {L"seios_altura", row("breast_height")}, {L"seios_tamanho", row("breast_size")},
    {L"seios_redondos", row("breast_roundness")}, {L"seios_afastados", row("breasts_apart")}, {L"ancas_musculo", row("hips_muscle")},
    {L"ancas_gordura", row("hips_fat")}, {L"ancas_largura", row("hip_width")}, {L"ancas_altura", row("hip_height")},
    {L"rabo_musculo", row("butt_muscle")}, {L"rabo_gordura", row("butt_fat")}, {L"rabo_tamanho", row("butt_size")},
};
