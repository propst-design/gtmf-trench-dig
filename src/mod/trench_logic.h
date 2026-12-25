#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace gtmf::trench {

// Verified against dig_trenchs_sum_dift (ATF1RGB8 256x1024, 4bpp BGRA, 4 variants x 16 rows)
// and adv_game!0x180187F2F compatibility bitmasks:
//   t=0: Infantry full squad trench   (compat 0x0006)
//   t=1: Light gun/mortar/MG pit      (compat 0x0286)
//   t=2: Light gun/mortar/MG pit alt  (compat 0x0286)
//   t=3: Heavy AT/field gun pit       (compat 0x028E)
//   t=4: Vehicle hull-down scrape     (compat 0x0AFE)
//   t=5: Hull-down + crew foxholes    (compat 0x0AFE)
//   t=6: Hull-down + connected trench (compat 0x0AFE)
//   t=7: Heavy AT/field gun pit alt   (compat 0x028E)
//   t=8: Infantry hasty foxholes      (compat 0x0006)
//   t=9: T-shaped MG/mortar pit       (compat 0x028E)
enum class DigClass : uint8_t {
    None           = 0,
    Infantry       = 1,
    GunEmplacement = 2,
    VehicleScrape  = 3,
};

inline bool is_gun_pit_trench_type(uint32_t t) {
    return t == 1u || t == 2u || t == 3u || t == 7u || t == 9u;
}

inline bool is_vehicle_scrape_trench_type(uint32_t t) {
    return t == 4u || t == 5u || t == 6u;
}

inline uint32_t trench_type_compat_mask(uint32_t trench_type) {
    switch (trench_type) {
        case 0u:
        case 8u:
            return 0x0006u;
        case 1u:
        case 2u:
            return 0x0286u;
        case 3u:
        case 7u:
        case 9u:
            return 0x028Eu;
        case 4u:
        case 5u:
        case 6u:
        case 11u:
            return 0x0AFEu;
        default:
            return 0u;
    }
}

inline DigClass classify_dig_unit(bool has_veh_or_gun, uint32_t cfg_tr_type,
                                  bool allow_gun, bool allow_veh) {
    if (!has_veh_or_gun) {
        return DigClass::Infantry;
    }
    if (is_gun_pit_trench_type(cfg_tr_type)) {
        return allow_gun ? DigClass::GunEmplacement : DigClass::None;
    }
    if (is_vehicle_scrape_trench_type(cfg_tr_type)) {
        return allow_veh ? DigClass::VehicleScrape : DigClass::None;
    }
    return DigClass::None;
}

inline DigClass dig_class_from_event(uint8_t stage1_type, uint32_t s2_ms) {
    if (s2_ms > 0u) return DigClass::Infantry;
    if (is_gun_pit_trench_type(stage1_type)) return DigClass::GunEmplacement;
    if (is_vehicle_scrape_trench_type(stage1_type)) return DigClass::VehicleScrape;
    return DigClass::Infantry;
}

// In adv_game!0x188017 + 0x18D3B9, carve_trench maps dir8 -> slot_dir8 = (dir8 + 4) & 7.
// Pick best_slot maximizing dot product with forward vector, then pass (best_slot + 4) & 7.
inline uint8_t compute_best_dir8_from_vecs(float fx, float fz,
                                           const float dir_vecs[8][2],
                                           float* out_fx, float* out_fz) {
    int best_slot = 0;
    float best_dot = -1e9f;
    for (int i = 0; i < 8; ++i) {
        float d = fx * dir_vecs[i][0] + fz * dir_vecs[i][1];
        if (d > best_dot) {
            best_dot = d;
            best_slot = i;
        }
    }
    if (out_fx) *out_fx = dir_vecs[best_slot][0];
    if (out_fz) *out_fz = dir_vecs[best_slot][1];
    return static_cast<uint8_t>((best_slot + 4) & 7);
}

inline void apply_stage1_delta_subtract(uint16_t cur[4096], const int16_t s1_delta[4096]) {
    for (size_t i = 0; i < 4096; ++i) {
        int32_t restored = static_cast<int32_t>(cur[i]) - static_cast<int32_t>(s1_delta[i]);
        if (restored < 0) restored = 0;
        if (restored > 65535) restored = 65535;
        cur[i] = static_cast<uint16_t>(restored);
    }
}

inline uint32_t clamp_u32(uint32_t v, uint32_t lo, uint32_t hi) {
    return (v < lo) ? lo : (v > hi ? hi : v);
}

inline bool is_cell_already_dug(DigClass dcls, uint8_t recorded_stage) {
    return recorded_stage >= 2u || (dcls != DigClass::Infantry && recorded_stage >= 1u);
}

inline bool should_resume_stage2(DigClass dcls, uint8_t recorded_stage) {
    return dcls == DigClass::Infantry && recorded_stage == 1u;
}

inline void format_active_dig_banner(uint32_t active_count, uint32_t min_remaining_sec,
                                     uint32_t completed_count, char* buf, size_t buf_sz) {
    if (!buf || buf_sz == 0) return;
    if (completed_count > 0) {
        snprintf(buf, buf_sz, "DIGGING: %u ACTIVE (%us) | %u DUG",
                 active_count, min_remaining_sec, completed_count);
    } else {
        snprintf(buf, buf_sz, "DIGGING: %u ACTIVE (%us)",
                 active_count, min_remaining_sec);
    }
}

struct WorldPt3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline std::vector<WorldPt3> compute_dig_footprint(float cx, float cy, float cz,
                                                   float fwd_x, float fwd_z,
                                                   DigClass dcls) {
    float flen = sqrtf(fwd_x * fwd_x + fwd_z * fwd_z);
    float fx = 0.0f, fz = 1.0f;
    if (std::isfinite(flen) && flen > 1e-4f) {
        fx = fwd_x / flen;
        fz = fwd_z / flen;
    }
    // Right vector in (X, Z) plane (perpendicular clockwise from forward)
    float rx = fz;
    float rz = -fx;
    auto pt = [&](float right_m, float fwd_m) -> WorldPt3 {
        return {cx + rx * right_m + fx * fwd_m, cy, cz + rz * right_m + fz * fwd_m};
    };

    std::vector<WorldPt3> out;
    if (dcls == DigClass::GunEmplacement) {
        // Open-rear horseshoe gun pit: 5.0m radius from -135 deg to +135 deg
        constexpr float kPi = 3.14159265358979323846f;
        constexpr float kR = 5.0f;
        out.reserve(7);
        for (int i = 0; i <= 6; ++i) {
            float ang = (-135.0f + 270.0f * (static_cast<float>(i) / 6.0f)) * (kPi / 180.0f);
            out.push_back(pt(sinf(ang) * kR, cosf(ang) * kR));
        }
    } else if (dcls == DigClass::VehicleScrape) {
        // U-shaped armored vehicle hull-down berm: 5.2m wide x 8.0m deep
        out = {
            pt(-2.6f, -4.0f),
            pt(-2.6f,  4.0f),
            pt( 2.6f,  4.0f),
            pt( 2.6f, -4.0f)
        };
    } else {
        // Infantry squad trench / foxhole line: 14m wide x 3m open-rear parapet bracket
        out = {
            pt(-7.0f, -1.5f),
            pt(-7.0f,  1.5f),
            pt( 7.0f,  1.5f),
            pt( 7.0f, -1.5f)
        };
    }
    return out;
}

} // namespace gtmf::trench
