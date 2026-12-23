#include "../src/mod/trench_dig.h"
#include "../src/mod/trench_logic.h"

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

} // namespace

int main() {
    printf("Running gtmf-trench-dig v0.2.0 test suites...\n");
    if (test_dig_class_classification() != 0) return 1;
    if (test_compat_masks() != 0) return 1;
    if (test_dir8_orientation_mapping() != 0) return 1;
    if (test_heightmap_delta_subtraction() != 0) return 1;
    if (test_trnc_packet_roundtrip() != 0) return 1;
    if (test_winmm_dll_exports() != 0) return 1;
    printf("All %d test suites PASSED.\n", g_tests_run);
    return 0;
}
