#include "../src/common/game_build.h"
#include "../src/common/unit_state.h"
#include "../src/mod/trench_dig.h"
#include "../src/mod/trench_logic.h"
#include "../src/common/hook.h"

#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace gtmf::trench;

namespace {

int g_tests_run = 0;

#define CHECK(expr)                                                                 \
    do {                                                                            \
        if (!(expr)) {                                                              \
            fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #expr);       \
            return 1;                                                               \
        }                                                                           \
    } while (0)

int test_dig_class_classification() {
    ++g_tests_run;
    // Infantry (no veh/gun) always classifies as Infantry regardless of cfg_tr_type
    for (uint32_t t = 0; t <= 15; ++t) {
        CHECK(classify_dig_unit(false, t, true, true) == DigClass::Infantry);
        CHECK(classify_dig_unit(false, t, false, false) == DigClass::Infantry);
    }
    // Gun pits: 1, 2, 3, 7, 9
    for (uint32_t t : {1u, 2u, 3u, 7u, 9u}) {
        CHECK(classify_dig_unit(true, t, true, true) == DigClass::GunEmplacement);
        CHECK(classify_dig_unit(true, t, false, true) == DigClass::None);
    }
    // Vehicle hull-down scrapes: 4, 5, 6
    for (uint32_t t : {4u, 5u, 6u}) {
        CHECK(classify_dig_unit(true, t, true, true) == DigClass::VehicleScrape);
        CHECK(classify_dig_unit(true, t, true, false) == DigClass::None);
    }
    // Infantry-only or empty types rejected for veh/gun
    for (uint32_t t : {0u, 8u, 10u, 12u, 13u, 14u, 15u}) {
        CHECK(classify_dig_unit(true, t, true, true) == DigClass::None);
    }
    printf("  [PASS] test_dig_class_classification\n");
    return 0;
}

int test_compat_masks() {
    ++g_tests_run;
    CHECK(trench_type_compat_mask(0) == 0x0006u);
    CHECK(trench_type_compat_mask(8) == 0x0006u);
    CHECK(trench_type_compat_mask(1) == 0x0286u);
    CHECK(trench_type_compat_mask(2) == 0x0286u);
    CHECK(trench_type_compat_mask(3) == 0x028Eu);
    CHECK(trench_type_compat_mask(7) == 0x028Eu);
    CHECK(trench_type_compat_mask(9) == 0x028Eu);
    CHECK(trench_type_compat_mask(4) == 0x0AFEu);
    CHECK(trench_type_compat_mask(5) == 0x0AFEu);
    CHECK(trench_type_compat_mask(6) == 0x0AFEu);
    CHECK(trench_type_compat_mask(11) == 0x0AFEu);
    CHECK(trench_type_compat_mask(12) == 0x0000u);
    printf("  [PASS] test_compat_masks\n");
    return 0;
}

int test_dir8_orientation_mapping() {
    ++g_tests_run;
    const float kS = 0.70710678f;
    const float dirs[8][2] = {
        { 0.0f,  1.0f}, { kS,  kS}, { 1.0f,  0.0f}, { kS, -kS},
        { 0.0f, -1.0f}, {-kS, -kS}, {-1.0f,  0.0f}, {-kS,  kS},
    };
    for (int i = 0; i < 8; ++i) {
        float ofx = 0.0f, ofz = 0.0f;
        uint8_t d8 = compute_best_dir8_from_vecs(dirs[i][0], dirs[i][1], dirs, &ofx, &ofz);
        CHECK(d8 == static_cast<uint8_t>((i + 4) & 7));
        CHECK(fabsf(ofx - dirs[i][0]) < 1e-4f);
        CHECK(fabsf(ofz - dirs[i][1]) < 1e-4f);
    }
    printf("  [PASS] test_dir8_orientation_mapping\n");
    return 0;
}

int test_heightmap_delta_subtraction() {
    ++g_tests_run;
    std::vector<uint16_t> cur(4096, 1000);
    std::vector<int16_t>  delta(4096, 0);
    // Stage 1 dug a -200 trench at index 100
    cur[100] = 800;
    delta[100] = -200;
    // A shell crater also hit index 100 for -150 between Stage 1 & Stage 2
    cur[100] = 650;
    // Underflow guard
    cur[200] = 50;
    delta[200] = 300;
    // Overflow guard
    cur[300] = 65500;
    delta[300] = -300;

    apply_stage1_delta_subtract(cur.data(), delta.data());
    CHECK(cur[100] == 850);   // 1000 - 150 crater preserved!
    CHECK(cur[200] == 0);     // clamped at 0
    CHECK(cur[300] == 65535); // clamped at 65535
    CHECK(cur[0] == 1000);    // untouched cell unchanged
    printf("  [PASS] test_heightmap_delta_subtraction\n");
    return 0;
}

int test_trnc_packet_roundtrip() {
    ++g_tests_run;
    CHECK(sizeof(TrenchDigEvent) == 48);

    TrenchDigEvent ev_inf{};
    ev_inf.magic = TRENCH_EVENT_MAGIC;
    ev_inf.action = static_cast<uint8_t>(DigAction::StartOrToggle);
    ev_inf.stage1_type = 8; ev_inf.stage2_type = 0;
    ev_inf.s1_ms = 25000; ev_inf.s2_ms = 45000;
    CHECK(dig_class_from_event(ev_inf.stage1_type, ev_inf.s2_ms) == DigClass::Infantry);

    TrenchDigEvent ev_gun{};
    ev_gun.magic = TRENCH_EVENT_MAGIC;
    ev_gun.stage1_type = 3; ev_gun.stage2_type = 3;
    ev_gun.s1_ms = 120000; ev_gun.s2_ms = 0;
    CHECK(dig_class_from_event(ev_gun.stage1_type, ev_gun.s2_ms) == DigClass::GunEmplacement);

    TrenchDigEvent ev_veh{};
    ev_veh.magic = TRENCH_EVENT_MAGIC;
    ev_veh.stage1_type = 4; ev_veh.stage2_type = 4;
    ev_veh.s1_ms = 150000; ev_veh.s2_ms = 0;
    CHECK(dig_class_from_event(ev_veh.stage1_type, ev_veh.s2_ms) == DigClass::VehicleScrape);

    printf("  [PASS] test_trnc_packet_roundtrip\n");
    return 0;
}

int test_winmm_dll_exports() {
    ++g_tests_run;
    // Load without calling DllMain side effects via DONT_RESOLVE_DLL_REFERENCES
    HMODULE mod = LoadLibraryExW(L"build\\winmm.dll", nullptr, DONT_RESOLVE_DLL_REFERENCES);
    CHECK(mod != nullptr);
    CHECK(GetProcAddress(mod, "timeGetTime") != nullptr);
    CHECK(GetProcAddress(mod, "waveOutOpen") != nullptr);
    FreeLibrary(mod);
    printf("  [PASS] test_winmm_dll_exports\n");
    return 0;
}

int test_stage2_resume_and_hud_format() {
    ++g_tests_run;
    CHECK(!is_cell_already_dug(DigClass::Infantry, 0));
    CHECK(!is_cell_already_dug(DigClass::Infantry, 1));
    CHECK(is_cell_already_dug(DigClass::Infantry, 2));
    CHECK(is_cell_already_dug(DigClass::GunEmplacement, 1));
    CHECK(is_cell_already_dug(DigClass::VehicleScrape, 1));

    CHECK(!should_resume_stage2(DigClass::Infantry, 0));
    CHECK(should_resume_stage2(DigClass::Infantry, 1));
    CHECK(!should_resume_stage2(DigClass::Infantry, 2));
    CHECK(!should_resume_stage2(DigClass::GunEmplacement, 1));
    CHECK(!should_resume_stage2(DigClass::VehicleScrape, 1));

    char buf[96] = {};
    format_active_dig_banner(2, 18, 0, buf, sizeof(buf));
    CHECK(strcmp(buf, "DIGGING: 2 ACTIVE (18s)") == 0);
    format_active_dig_banner(1, 5, 3, buf, sizeof(buf));
    CHECK(strcmp(buf, "DIGGING: 1 ACTIVE (5s) | 3 DUG") == 0);

    printf("  [PASS] test_stage2_resume_and_hud_format\n");
    return 0;
}

using StubFn = int(__fastcall*)(int);
static gtmf::hook::InlineHook g_test_hk1;
static gtmf::hook::InlineHook g_test_hk2;

static int __fastcall detour_add10(int x) {
    auto orig = reinterpret_cast<StubFn>(g_test_hk1.trampoline);
    return orig(x) + 10;
}

static int __fastcall detour_mul2(int x) {
    auto orig = reinterpret_cast<StubFn>(g_test_hk2.trampoline);
    return orig(x) * 2;
}

int test_inline_hook_chaining() {
    ++g_tests_run;
    // Executable 16-byte function: mov eax, ecx; add eax, 1; ret; nops... (14+ bytes, no RIP-rel)
    static const uint8_t kPrologue[16] = {
        0x89, 0xC8,       // mov eax, ecx
        0x83, 0xC0, 0x01, // add eax, 1
        0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, // 9x nop (total 14 bytes before ret)
        0xC3, 0x90        // ret; nop
    };
    uint8_t* code = static_cast<uint8_t*>(
        VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    CHECK(code != nullptr);
    memcpy(code, kPrologue, sizeof(kPrologue));
    FlushInstructionCache(GetCurrentProcess(), code, 64);

    auto fn = reinterpret_cast<StubFn>(code);
    CHECK(fn(5) == 6);

    CHECK(gtmf::hook::install_inline_or_chain(g_test_hk1, code, reinterpret_cast<void*>(&detour_add10),
                                              14, kPrologue, 5));
    CHECK(!g_test_hk1.chained);
    CHECK(fn(5) == 16); // (5 + 1) + 10

    CHECK(gtmf::hook::install_inline_or_chain(g_test_hk2, code, reinterpret_cast<void*>(&detour_mul2),
                                              14, kPrologue, 5));
    CHECK(g_test_hk2.chained);
    CHECK(fn(5) == 32); // ((5 + 1) + 10) * 2

    gtmf::hook::remove_inline(g_test_hk2);
    CHECK(fn(5) == 16);
    gtmf::hook::remove_inline(g_test_hk1);
    CHECK(fn(5) == 6);
    CHECK(memcmp(code, kPrologue, sizeof(kPrologue)) == 0);

    VirtualFree(code, 0, MEM_RELEASE);
    printf("  [PASS] test_inline_hook_chaining\n");
    return 0;
}

int test_dig_footprint_geometry() {
    ++g_tests_run;

    // 1. Infantry: 14m wide (-7..+7) x 3m deep (-1.5..+1.5) facing +Z
    auto inf = gtmf::trench::compute_dig_footprint(100.0f, 5.0f, 200.0f, 0.0f, 1.0f, gtmf::trench::DigClass::Infantry);
    CHECK(inf.size() == 4);
    CHECK(fabsf(inf[1].x - 93.0f) < 0.01f && fabsf(inf[1].z - 201.5f) < 0.01f);
    CHECK(fabsf(inf[2].x - 107.0f) < 0.01f && fabsf(inf[2].z - 201.5f) < 0.01f);

    // 2. Gun emplacement: 7-pt horseshoe arc, radius 5.0m, midpoint straight ahead (+Z)
    auto gun = gtmf::trench::compute_dig_footprint(0.0f, 0.0f, 0.0f, 0.0f, 1.0f, gtmf::trench::DigClass::GunEmplacement);
    CHECK(gun.size() == 7);
    CHECK(fabsf(gun[3].x) < 0.01f && fabsf(gun[3].z - 5.0f) < 0.01f);
    CHECK(gun[0].z < 0.0f && gun[6].z < 0.0f); // open rear

    // 3. Vehicle hull-down scrape: 5.2m x 8.0m U-berm + zero-vector fallback
    auto veh = gtmf::trench::compute_dig_footprint(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, gtmf::trench::DigClass::VehicleScrape);
    CHECK(veh.size() == 4);
    CHECK(fabsf(veh[1].x - (-2.6f)) < 0.01f && fabsf(veh[1].z - 4.0f) < 0.01f);
    CHECK(fabsf(veh[2].x - 2.6f) < 0.01f && fabsf(veh[2].z - 4.0f) < 0.01f);

    printf("  [PASS] test_dig_footprint_geometry\n");
    return 0;
}

int test_unit_state() {
    // Regression: +0x3B0 is the unit's LEAD element. For a rifle squad that is a soldier, which must not
    // classify the squad as a vehicle; and vt[0xD0]/[0xD8] are type checks, never "alive".
    using namespace gtmf::unit_state;
    struct Obj { void** vt; float hp; };
    struct F {
        static uint8_t __fastcall yes(void*) { return 1; }
        static uint8_t __fastcall no(void*) { return 0; }
        static float __fastcall hp(void* o) { return static_cast<Obj*>(o)->hp; }
    };
    static void* soldier_vt[0x200 / 8] = {};
    static void* techn_vt[0x200 / 8] = {};
    soldier_vt[0xD0 / 8] = reinterpret_cast<void*>(&F::yes); soldier_vt[0xD8 / 8] = reinterpret_cast<void*>(&F::no);
    techn_vt[0xD0 / 8]   = reinterpret_cast<void*>(&F::no);  techn_vt[0xD8 / 8]   = reinterpret_cast<void*>(&F::yes);
    soldier_vt[0x180 / 8] = techn_vt[0x180 / 8] = reinterpret_cast<void*>(&F::hp);
    Obj soldier{soldier_vt, 1.0f}, tank{techn_vt, 0.8f}, wreck{techn_vt, 0.0f};

    alignas(8) uint8_t du[0x400] = {};
    auto set = [&](size_t off, void* p) { *reinterpret_cast<void**>(du + off) = p; };
    bool ok = unit_vehicle(du) == nullptr;
    set(0x3B0, &soldier); ok = ok && unit_vehicle(du) == nullptr;
    set(0x3B0, &tank);    ok = ok && unit_vehicle(du) == &tank;
    set(0x3B0, &soldier); set(0x40, &tank); ok = ok && unit_vehicle(du) == &tank;
    ok = ok && is_effective(&soldier) && is_effective(&tank) && !is_effective(&wreck);
    if (!ok) { printf("  [FAIL] test_unit_state\n"); return 1; }
    printf("  [PASS] test_unit_state\n");
    return 0;
}

int test_game_build_guard() {
    ++g_tests_run;
    using namespace gtmf::game_build;
    static uint8_t img[16][0x400];
    const size_t n = sizeof(kSupported) / sizeof(kSupported[0]);
    auto make = [&](size_t i, uint32_t stamp) {
        IMAGE_DOS_HEADER dos{}; dos.e_magic = IMAGE_DOS_SIGNATURE; dos.e_lfanew = 0x80;
        IMAGE_NT_HEADERS64 nt{}; nt.Signature = IMAGE_NT_SIGNATURE; nt.FileHeader.TimeDateStamp = stamp;
        memcpy(img[i], &dos, sizeof(dos)); memcpy(img[i] + 0x80, &nt, sizeof(nt));
    };
    auto find = [&](const char* name) -> const void* {
        for (size_t i = 0; i < n; ++i) if (strcmp(kSupported[i].name, name) == 0) return img[i];
        return nullptr;
    };
    for (size_t i = 0; i < n; ++i) make(i, kSupported[i].stamp);
    CHECK(check(find).ok);
    // Any single different module must disable the mod.
    for (size_t i = 0; i < n; ++i) {
        make(i, kSupported[i].stamp + 1);
        auto r = check(find);
        CHECK(!r.ok && strcmp(r.module, kSupported[i].name) == 0 && r.found == kSupported[i].stamp + 1);
        make(i, kSupported[i].stamp);
    }
    CHECK(!check([](const char*) -> const void* { return nullptr; }).ok);
    static const uint8_t junk[0x400] = {};
    CHECK(pe_stamp(junk) == 0);
    printf("  [PASS] test_game_build_guard\n");
    return 0;
}

} // namespace

int main() {
    printf("Running gtmf-trench-dig v0.4.2 test suites...\n");
    if (test_dig_class_classification() != 0) return 1;
    if (test_game_build_guard() != 0) return 1;
    if (test_unit_state() != 0) return 1;
    if (test_compat_masks() != 0) return 1;
    if (test_dir8_orientation_mapping() != 0) return 1;
    if (test_heightmap_delta_subtraction() != 0) return 1;
    if (test_trnc_packet_roundtrip() != 0) return 1;
    if (test_winmm_dll_exports() != 0) return 1;
    if (test_stage2_resume_and_hud_format() != 0) return 1;
    if (test_inline_hook_chaining() != 0) return 1;
    if (test_dig_footprint_geometry() != 0) return 1;
    printf("All %d test suites PASSED.\n", g_tests_run);
    return 0;
}
