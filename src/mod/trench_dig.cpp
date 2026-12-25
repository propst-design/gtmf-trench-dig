#include "trench_dig.h"
#include "trench_logic.h"
#include "../common/log.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <map>
#include <deque>
#include <mutex>
#include <algorithm>
#include <atomic>

namespace gtmf::trench {

namespace {

// Verified RVAs / offsets for GRAVITECH3 ver. 6.00 (Build Sep 20 2024 16:43:17 final release, x64)
constexpr size_t INTERF_OFF_SELECT     = 0x270; // i_select*
constexpr size_t INTERF_OFF_TRENCHER   = 0x2A8; // i_trencher*
constexpr size_t INTERF_OFF_ORENDER_Q  = 0x210; // async orender/trench busy check (vt[0x70])

constexpr size_t TRENCHER_OFF_DIR8_VECS = 0x0F0; // 8 x vec4 compass firing vectors
constexpr size_t TRENCHER_OFF_GRID_INV  = 0x170; // vec4 spatial grid inverse cell size (48x48)
constexpr size_t TRENCHER_OFF_GRID_OFF  = 0x180; // vec4 spatial grid world origin offset
constexpr size_t TRENCHER_OFF_GRID_MAX  = 0x190; // vec4 spatial grid max indices (47.0f)
constexpr size_t TRENCHER_OFF_LANDBASE  = 0x1A0; // i_landbase*
constexpr size_t TRENCHER_OFF_PLCMAP    = 0x1A8; // i_plcmapeff*
constexpr size_t TRENCHER_OFF_MATMAN    = 0x1B0; // i_matman*
constexpr size_t TRENCHER_OFF_DIVISIONS = 0x1B8; // i_divisions*
constexpr size_t TRENCHER_OFF_GAMESPEC  = 0x1D8; // i_gamespec*
constexpr size_t TRENCHER_OFF_ATLAS_PTR = 0x240; // loaded trenchs_map .atf header*
constexpr size_t TRENCHER_OFF_GRID_BASE = 0x340; // 48*48 buckets, stride 0x40 (ptr @ +0x00, count @ +0x0C), slot stride 0x70
constexpr size_t TRENCHER_OFF_DISABLED  = 0x25428;

constexpr uintptr_t GAME_RVA_HM_READ_BLOCK  = 0x1C26B0; // void (block_mgr, bx, by, uint16_t* dst, uint32_t stride)
constexpr uintptr_t GAME_RVA_HM_WRITE_BLOCK = 0x1C28C0; // void (block_mgr, bx, by, const uint16_t* src, uint32_t stride)

// Fallback compass angles matching adv_game.codelib .rdata 0x1FE100 / 0x1FE220 (dir8 0..7)
constexpr float kPi = 3.14159265358979323846f;
constexpr float kLeashRadiusSq = 11.0f * 11.0f; // Cancel dig if squad moves >11m away from anchor

struct DigJob {
    uint32_t unit_handle = 0;
    uint32_t poly_num    = 0;
    uint32_t cell_idx    = 0;
    DigClass dig_class   = DigClass::Infantry;
    uint8_t  dir8        = 0;
    uint8_t  stage1_type = 8;
    uint8_t  stage2_type = 0;
    uint8_t  stage       = 1; // 1 = digging stage 1 (or single-stage), 2 = deepening to full trench
    uint32_t elapsed_ms  = 0;
    uint32_t s1_ms       = 25000;
    uint32_t s2_ms       = 45000; // 0 for single-stage gun pit / vehicle hull-down scrape
    uint32_t check_acc_ms = 0;
    float    anchor_x    = 0.0f;
    float    anchor_y    = 0.0f;
    float    anchor_z    = 0.0f;
    float    fwd_x       = 0.0f;
    float    fwd_z       = 1.0f;
    bool     has_s1_delta = false;
    std::vector<int16_t> s1_delta; // 64x64 heightmap delta applied by Stage 1
};

struct CompletedFlash {
    uint32_t unit_handle = 0;
    DigClass dig_class   = DigClass::Infantry;
    uint8_t  stage_done  = 1; // 1 = Stage 1 foxholes ready, 2 = full position complete
    float    x = 0.0f, y = 0.0f, z = 0.0f;
    float    fwd_x = 0.0f, fwd_z = 1.0f;
    uint64_t created_ms = 0;
};

struct SquadQuery {
    bool     valid       = false;
    bool     is_friendly = false;
    bool     is_infantry = false;
    bool     is_alive    = false;
    uint32_t soldier_cnt = 0;
    uint32_t cfg_tr_type = 0;
    float    cx = 0.0f, cy = 0.0f, cz = 0.0f;
    float    fx = 0.0f, fz = 1.0f;
};

struct CellQuery {
    bool     valid    = false;
    bool     blocked  = false;
    uint32_t poly_num = 0;
    uint32_t cell_idx = 0xFFFFFFFFu;
    uint32_t flags    = 0;
};

struct CellRecord {
    uint8_t stage = 0; // 1 = Stage 1 foxholes carved, 2 = Stage 2 full trench complete
    std::vector<int16_t> s1_delta;
};

static inline uint64_t make_cell_key(uint32_t poly_num, uint32_t cell_idx) {
    return (static_cast<uint64_t>(poly_num) << 32) | static_cast<uint64_t>(cell_idx);
}

std::atomic<uintptr_t> g_adv_game_base{0};
IsCoopLockstepFn       g_coop_is_active = nullptr;
EmitCoopEventFn        g_coop_emit_event = nullptr;

std::mutex                    g_mtx;
TrenchConfig                  g_cfg;
std::map<uint32_t, DigJob>    g_active_jobs;   // sorted by unit_handle -> 100% deterministic iteration!
std::map<uint64_t, CellRecord> g_cell_records; // tracks cells dug during this battle (prevents double-carve)
std::deque<TrenchDigEvent>    g_local_sp_queue;
std::vector<CompletedFlash>   g_flashes;
uint32_t                      g_completed_count = 0;
std::string                   g_toast_text;
bool                          g_toast_warn = false;
uint64_t                      g_toast_ms   = 0;
bool                          g_logged_dir8_vecs = false;

void set_toast_locked(const std::string& msg, bool warn) {
    g_toast_text = msg;
    g_toast_warn = warn;
    g_toast_ms   = GetTickCount64();
}

void set_toast(const std::string& msg, bool warn) {
    std::lock_guard<std::mutex> lk(g_mtx);
    set_toast_locked(msg, warn);
}

// =========================================================================
// SEH-guarded plain-C engine interop helpers (zero C++ unwind objects in __try!)
// =========================================================================

static void* seh_get_trencher(void* intereff) {
    __try {
        if (!intereff) return nullptr;
        void* tr = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_TRENCHER);
        if (!tr) return nullptr;
        uint8_t disabled = *reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(tr) + TRENCHER_OFF_DISABLED);
        if (disabled) return nullptr;
        return tr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

static bool seh_get_player_side(void* trencher, uint32_t* out_side) {
    __try {
        if (!trencher || !out_side) return false;
        void* gs = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(trencher) + TRENCHER_OFF_GAMESPEC);
        if (!gs) return false;
        auto vt = *reinterpret_cast<void***>(gs);
        using GetInfo_t = uint8_t*(__fastcall*)(void*);
        auto get_info = reinterpret_cast<GetInfo_t>(vt[0x28 / 8]);
        uint8_t* info = get_info(gs);
        if (!info) return false;
        *out_side = *reinterpret_cast<uint32_t*>(info + 0x90); // +0x90 = player side, +0x94 = enemy side
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static uint32_t seh_collect_selected_unit_handles(void* intereff, uint32_t* out_handles, uint32_t max_count) {
    __try {
        if (!intereff || !out_handles || max_count == 0) return 0;
        void* sel = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_SELECT);
        if (!sel) return 0;
        auto svt = *reinterpret_cast<void***>(sel);
        using GetArr_t = void*(__fastcall*)(void*);
        using GetDivHandle_t = uint32_t(__fastcall*)(void*);

        uint32_t out_n = 0;
        auto push_unique = [&](uint32_t h) {
            // Canonical div_unit handles are 32-aligned; low 5 bits index individual soldiers in the squad.
            h &= ~0x1Fu;
            if (!h) return;
            for (uint32_t k = 0; k < out_n; ++k) {
                if (out_handles[k] == h) return;
            }
            if (out_n < max_count) out_handles[out_n++] = h;
        };

        // 1. i_select->vt[0x100]() -> live selected i_object* array -> obj->vt[0x2A0]() returns div_unit handle!
        auto get_objs = reinterpret_cast<GetArr_t>(svt[0x100 / 8]);
        void* oarr = get_objs(sel);
        if (oarr) {
            void* const* ptrs = *reinterpret_cast<void* const* const*>(oarr);
            uint32_t cnt = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(oarr) + 0x0C);
            if (ptrs && cnt > 0 && cnt < 4096) {
                for (uint32_t i = 0; i < cnt; ++i) {
                    void* obj = ptrs[i];
                    if (!obj) continue;
                    auto ovt = *reinterpret_cast<void***>(obj);
                    auto get_uh = reinterpret_cast<GetDivHandle_t>(ovt[0x2A0 / 8]);
                    uint32_t uh = get_uh(obj);
                    push_unique(uh);
                }
            }
        }

        // 2. Fallback: i_select->vt[0xF8]() -> direct division handles array
        if (out_n == 0) {
            auto get_handles = reinterpret_cast<GetArr_t>(svt[0xF8 / 8]);
            void* harr = get_handles(sel);
            if (harr) {
                const uint32_t* hptr = *reinterpret_cast<const uint32_t* const*>(harr);
                uint32_t hcnt = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(harr) + 0x0C);
                if (hptr && hcnt > 0 && hcnt < 4096) {
                    for (uint32_t i = 0; i < hcnt; ++i) push_unique(hptr[i]);
                }
            }
        }

        // 3. Fallback: primary selected object via i_select->vt[0x48]()
        if (out_n == 0) {
            auto get_one = reinterpret_cast<GetArr_t>(svt[0x48 / 8]);
            void* obj = get_one(sel);
            if (obj) {
                auto ovt = *reinterpret_cast<void***>(obj);
                auto get_uh = reinterpret_cast<GetDivHandle_t>(ovt[0x2A0 / 8]);
                push_unique(get_uh(obj));
            }
        }
        return out_n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static bool seh_query_squad(void* trencher, uint32_t unit_handle, uint32_t player_side, SquadQuery* out) {
    __try {
        if (!trencher || !unit_handle || !out) return false;
        *out = SquadQuery{};

        void* divs = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(trencher) + TRENCHER_OFF_DIVISIONS);
        if (!divs) return false;
        auto dvt = *reinterpret_cast<void***>(divs);

        using GetDivUnit_t = uint8_t*(__fastcall*)(void*, uint32_t);
        using GetMembers_t = void*(__fastcall*)(void*, uint32_t, uint32_t, uint32_t);
        auto get_du = reinterpret_cast<GetDivUnit_t>(dvt[0x58 / 8]);
        uint8_t* du = get_du(divs, unit_handle);
        if (!du) return false;

        out->valid = true;
        uint32_t side = *reinterpret_cast<uint32_t*>(du + 0x60);
        out->is_friendly = (side == player_side);

        void* veh_or_gun = *reinterpret_cast<void**>(du + 0x40);
        if (!veh_or_gun) veh_or_gun = *reinterpret_cast<void**>(du + 0x3B0);
        out->is_infantry = (veh_or_gun == nullptr);

        uint32_t flags3a8 = *reinterpret_cast<uint32_t*>(du + 0x3A8);
        out->cfg_tr_type = *reinterpret_cast<uint32_t*>(du + 0x390);
        uint32_t du_cnt  = *reinterpret_cast<uint32_t*>(du + 0x414);

        using GetVec_t  = const float*(__fastcall*)(void*);
        using IsAlive_t = uint8_t(__fastcall*)(void*);

        // Crewed AT/field guns & armored vehicles use chassis/carriage pos & facing directly
        if (veh_or_gun != nullptr) {
            auto vvt = *reinterpret_cast<void***>(veh_or_gun);
            auto is_ok = reinterpret_cast<IsAlive_t>(vvt[0xD0 / 8]);
            if (is_ok(veh_or_gun) && ((flags3a8 & 1u) != 0 || du_cnt > 0)) {
                const float* p = reinterpret_cast<GetVec_t>(vvt[0x58 / 8])(veh_or_gun);
                const float* d = reinterpret_cast<GetVec_t>(vvt[0x48 / 8])(veh_or_gun);
                if (p && std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2])) {
                    out->is_alive = true;
                    out->soldier_cnt = 1;
                    out->cx = p[0];
                    out->cy = p[1];
                    out->cz = p[2];
                    if (d && std::isfinite(d[0]) && std::isfinite(d[2])) {
                        float flen = sqrtf(d[0] * d[0] + d[2] * d[2]);
                        if (flen > 1e-4f) {
                            out->fx = d[0] / flen;
                            out->fz = d[2] / flen;
                        }
                    }
                }
            }
            return true;
        }

        // Fetch live squad soldiers via i_divisions->vt[0x60](unit_handle, 1, 0) (verified in adv_game!0x186FA3)
        auto get_members = reinterpret_cast<GetMembers_t>(dvt[0x60 / 8]);
        void* marr = get_members(divs, unit_handle, 1, 0);
        if (!marr) return true;

        void* const* ptrs = *reinterpret_cast<void* const* const*>(marr);
        uint32_t cnt = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(marr) + 0x0C);
        if (!ptrs || cnt == 0 || cnt > 256) return true;

        float sx = 0.0f, sy = 0.0f, sz = 0.0f;
        float dfx = 0.0f, dfz = 0.0f;
        uint32_t live = 0;

        for (uint32_t i = 0; i < cnt; ++i) {
            void* s = ptrs[i];
            if (!s) continue;
            auto svt = *reinterpret_cast<void***>(s);
            auto is_ok = reinterpret_cast<IsAlive_t>(svt[0xD0 / 8]);
            if (!is_ok(s)) continue;
            auto get_pos = reinterpret_cast<GetVec_t>(svt[0x58 / 8]);
            auto get_dir = reinterpret_cast<GetVec_t>(svt[0x48 / 8]);
            const float* p = get_pos(s);
            const float* d = get_dir(s);
            if (!p || !std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) continue;
            sx += p[0]; sy += p[1]; sz += p[2];
            if (d && std::isfinite(d[0]) && std::isfinite(d[2])) {
                dfx += d[0]; dfz += d[2];
            }
            live++;
        }

        if (live > 0 && ((flags3a8 & 1u) != 0 || du_cnt > 0)) {
            out->is_alive = true;
            out->soldier_cnt = live;
            float inv = 1.0f / static_cast<float>(live);
            out->cx = sx * inv;
            out->cy = sy * inv;
            out->cz = sz * inv;
            float flen = sqrtf(dfx * dfx + dfz * dfz);
            if (flen > 1e-4f) {
                out->fx = dfx / flen;
                out->fz = dfz / flen;
            } else {
                out->fx = 0.0f;
                out->fz = 1.0f;
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static bool seh_query_cell(void* trencher, uint32_t unit_handle, float wx, float wy, float wz, CellQuery* out) {
    __try {
        if (!trencher || !out) return false;
        *out = CellQuery{};
        void* land = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(trencher) + TRENCHER_OFF_LANDBASE);
        void* plc  = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(trencher) + TRENCHER_OFF_PLCMAP);
        if (!land || !plc) return false;

        alignas(16) float pos[4] = {wx, wy, wz, 0.0f};

        auto lvt = *reinterpret_cast<void***>(land);
        using GetPoly_t = uint32_t(__fastcall*)(void*, const float*);
        auto get_poly = reinterpret_cast<GetPoly_t>(lvt[0x38 / 8]);
        uint32_t poly = get_poly(land, pos);
        if (poly >= 9) return false;

        auto pvt = *reinterpret_cast<void***>(plc);
        using GetCell_t = const uint32_t*(__fastcall*)(void*, const float*, uint32_t*);
        auto get_cell = reinterpret_cast<GetCell_t>(pvt[0x40 / 8]);
        uint32_t cell_idx = 0xFFFFFFFFu;
        const uint32_t* cell_flags = get_cell(plc, pos, &cell_idx);
        if (!cell_flags || cell_idx == 0xFFFFFFFFu) return false;

        out->valid    = true;
        out->poly_num = poly;
        out->cell_idx = cell_idx;
        out->flags    = *cell_flags;
        // plcmapeff stores (occupying_div_unit_handle >> 5) in bits 0..25 (adv_game!0x12F742).
        // A squad's own handle occupying its current cell is normal and allowed; block only if
        // a DIFFERENT unit owns the cell.
        uint32_t occ_handle = (*cell_flags & 0x03FFFFFFu) << 5;
        out->blocked  = (occ_handle != 0 && occ_handle != unit_handle);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Detect ANY pre-existing trench (pre-battle, operational carryover, enemy, map-baked, or previously carved)
// by querying i_trencher's native 48x48 spatial slot grid (verified in adv_game!0x18DEF2..0x18E145,
// 0x18D280, 0x196490, 0x189BA0, and 0x1C85A0).
//
// IMPORTANT: i_trencher's 48x48 grid holds ALL AI cover slots on the map, not just trenches:
//   - Natural map cover (trees, bushes, ditches, ridges; adv_game!0x196490): sflags=1 (bit 1 clear), prio=1.1f
//   - Shell craters (adv_game!0x189BA0):                                    sflags=3, prio=1.5f, is_omni=1.0f
//   - Building / house slots (adv_game!0x195570):                           obj_id (+0x54) != 0xFFFFFFFF
//   - Carved trenches (adv_game!0x187DD0):                                  sflags=3, obj_id=-1, prio=3.0f, cell_idx (+0x50) = exact cell
//   - Map-baked trench_pos (adv_game!0x1C85A0):                             sflags=3, obj_id=-1, prio=5.0f, cell_idx (+0x50) = 0xFFFF
struct ExistingTrenchHit {
    uint32_t sflags    = 0;
    uint16_t slot_cell = 0xFFFFu;
    float    prio      = 0.0f;
    float    dist_m    = 0.0f;
};

static bool seh_has_existing_trench(void* trencher, uint32_t target_poly, uint32_t target_cell_idx,
                                    float wx, float wy, float wz, ExistingTrenchHit* out_hit) {
    __try {
        if (!trencher) return false;
        const uintptr_t base = reinterpret_cast<uintptr_t>(trencher);
        const float* inv_sz = reinterpret_cast<const float*>(base + TRENCHER_OFF_GRID_INV);
        const float* off    = reinterpret_cast<const float*>(base + TRENCHER_OFF_GRID_OFF);
        const float* max_c  = reinterpret_cast<const float*>(base + TRENCHER_OFF_GRID_MAX);

        if (!std::isfinite(inv_sz[0]) || !std::isfinite(inv_sz[2]) || inv_sz[0] <= 0.0f || inv_sz[2] <= 0.0f)
            return false;

        float fx = (wx + off[0]) * inv_sz[0];
        float fz = (wz + off[2]) * inv_sz[2];
        if (fx < 0.0f) fx = 0.0f; else if (fx > max_c[0]) fx = max_c[0];
        if (fz < 0.0f) fz = 0.0f; else if (fz > max_c[2]) fz = max_c[2];

        int gx = static_cast<int>(fx);
        int gz = static_cast<int>(fz);
        if (gx < 0) gx = 0; else if (gx >= 48) gx = 47;
        if (gz < 0) gz = 0; else if (gz >= 48) gz = 47;

        void* land = *reinterpret_cast<void**>(base + TRENCHER_OFF_LANDBASE);
        void* plc  = *reinterpret_cast<void**>(base + TRENCHER_OFF_PLCMAP);
        using GetPoly_t = uint32_t(__fastcall*)(void*, const float*);
        using GetCell_t = const uint32_t*(__fastcall*)(void*, const float*, uint32_t*);
        GetPoly_t get_poly = land ? reinterpret_cast<GetPoly_t>((*reinterpret_cast<void***>(land))[0x38 / 8]) : nullptr;
        GetCell_t get_cell = plc  ? reinterpret_cast<GetCell_t>((*reinterpret_cast<void***>(plc))[0x40 / 8])  : nullptr;

        const uint16_t target_cell16 = static_cast<uint16_t>(target_cell_idx & 0xFFFFu);
        constexpr float kCellDiagSq  = 48.0f * 48.0f; // 32m cell diagonal is ~45.3m (separates polygons 1024m+ apart)
        constexpr float kDirectHitSq = 6.0f * 6.0f;   // direct overlap with a map-baked trench_pos slot

        for (int dz = -1; dz <= 1; ++dz) {
            int nz = gz + dz;
            if (nz < 0 || nz >= 48) continue;
            for (int dx = -1; dx <= 1; ++dx) {
                int nx = gx + dx;
                if (nx < 0 || nx >= 48) continue;
                uint32_t bucket = static_cast<uint32_t>(nz * 48 + nx);
                const uintptr_t baddr = base + TRENCHER_OFF_GRID_BASE + static_cast<size_t>(bucket) * 0x40;
                const uint8_t* slots = *reinterpret_cast<const uint8_t* const*>(baddr + 0x00);
                uint32_t count = *reinterpret_cast<const uint32_t*>(baddr + 0x0C);
                if (!slots || count == 0 || count > 4096) continue;

                for (uint32_t i = 0; i < count; ++i) {
                    const uint8_t* s = slots + static_cast<size_t>(i) * 0x70;

                    // Require active (bit 0), dug/entrenched (bit 1), and not disabled/collapsed (bit 2 clear).
                    // Rejects all natural terrain cover slots (trees, bushes, ditches, ridges) which have sflags == 1.
                    uint32_t sflags = *reinterpret_cast<const uint32_t*>(s + 0x68);
                    if ((sflags & 0x07u) != 0x03u) continue;

                    // Reject building/house cover slots (which carry a valid object/building ID instead of -1).
                    uint32_t obj_id = *reinterpret_cast<const uint32_t*>(s + 0x54);
                    if (obj_id != 0xFFFFFFFFu) continue;

                    // Reject shell craters (prio=1.5f) and ambient cover (1.0f..1.1f).
                    // Real trenches have prio=3.0f (carved) or prio=5.0f (map-baked trench_pos).
                    float prio = *reinterpret_cast<const float*>(s + 0x60);
                    if (!std::isfinite(prio) || prio < 2.5f) continue;

                    const float* sp = reinterpret_cast<const float*>(s + 0x00);
                    if (!std::isfinite(sp[0]) || !std::isfinite(sp[2])) continue;
                    float ddx = sp[0] - wx;
                    float ddz = sp[2] - wz;
                    float d2  = ddx * ddx + ddz * ddz;
                    if (d2 >= kCellDiagSq) continue;

                    uint16_t slot_cell = *reinterpret_cast<const uint16_t*>(s + 0x50);
                    bool matched = false;
                    if (slot_cell != 0xFFFFu) {
                        // Carved trench: exact per-cell match (allows digging continuous lines in adjacent empty cells!)
                        matched = (slot_cell == target_cell16);
                    } else {
                        // Map-baked trench_pos: block if standing directly on it or if it lies in the target cell.
                        if (d2 < kDirectHitSq) {
                            matched = true;
                        } else if (get_poly && get_cell) {
                            alignas(16) float spos[4] = {sp[0], wy, sp[2], 0.0f};
                            uint32_t sp_poly = get_poly(land, spos);
                            if (sp_poly == target_poly) {
                                uint32_t sp_cell = 0xFFFFFFFFu;
                                const uint32_t* cf = get_cell(plc, spos, &sp_cell);
                                if (cf && sp_cell == target_cell_idx) {
                                    matched = true;
                                }
                            }
                        }
                    }

                    if (matched) {
                        if (out_hit) {
                            out_hit->sflags    = sflags;
                            out_hit->slot_cell = slot_cell;
                            out_hit->prio      = prio;
                            out_hit->dist_m    = sqrtf(d2);
                        }
                        return true;
                    }
                }
            }
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Compute exact engine dir8 (0..7) so trench firing slots aim along (fx, fz).
// In adv_game!0x188017 + 0x18D3B9, carve_trench maps dir8 -> slot_dir8 = (dir8 + 4) & 7,
// and looks up the firing direction vector at [trencher + 0xF0 + slot_dir8 * 0x10].
static uint8_t seh_compute_dir8(void* trencher, float fx, float fz, float* out_snapped_fx, float* out_snapped_fz) {
    __try {
        float flen = sqrtf(fx * fx + fz * fz);
        if (flen < 1e-4f) { fx = 0.0f; fz = 1.0f; }
        else { fx /= flen; fz /= flen; }

        bool vecs_ok = false;
        float vx[8] = {}, vz[8] = {};
        if (trencher) {
            const float* tbl = reinterpret_cast<const float*>(reinterpret_cast<uintptr_t>(trencher) + TRENCHER_OFF_DIR8_VECS);
            int good = 0;
            for (int i = 0; i < 8; ++i) {
                float x = tbl[i * 4 + 0];
                float z = tbl[i * 4 + 2];
                float l = sqrtf(x * x + z * z);
                if (std::isfinite(l) && l > 0.5f && l < 1.5f) {
                    vx[i] = x / l;
                    vz[i] = z / l;
                    good++;
                }
            }
            vecs_ok = (good == 8);
        }

        if (vecs_ok) {
            if (!g_logged_dir8_vecs) {
                g_logged_dir8_vecs = true;
                LOG_INFO("[TRENCH] i_trencher+0xF0 dir8 vecs: 0=(%.2f,%.2f) 1=(%.2f,%.2f) 2=(%.2f,%.2f) 3=(%.2f,%.2f) 4=(%.2f,%.2f)",
                         vx[0], vz[0], vx[1], vz[1], vx[2], vz[2], vx[3], vz[3], vx[4], vz[4]);
            }
            int best_slot = 0;
            float best_dot = -2.0f;
            for (int i = 0; i < 8; ++i) {
                float d = fx * vx[i] + fz * vz[i];
                if (d > best_dot) {
                    best_dot = d;
                    best_slot = i;
                }
            }
            if (out_snapped_fx) *out_snapped_fx = vx[best_slot];
            if (out_snapped_fz) *out_snapped_fz = vz[best_slot];
            return static_cast<uint8_t>((best_slot + 4) & 7);
        }

        // Fallback using verified angle table (0x1FE100 / 0x1FE220):
        // [PI, 3PI/4, PI/2, PI/4, 0, 7PI/4, 3PI/2, 5PI/4]
        static const float kAngles[8] = {
            kPi, 0.75f * kPi, 0.5f * kPi, 0.25f * kPi,
            0.0f, 1.75f * kPi, 1.5f * kPi, 1.25f * kPi
        };
        int best_dir = 0;
        float best_dot = -2.0f;
        for (int i = 0; i < 8; ++i) {
            float ax = sinf(kAngles[i]);
            float az = cosf(kAngles[i]);
            float d = fx * ax + fz * az;
            if (d > best_dot) {
                best_dot = d;
                best_dir = i;
            }
        }
        if (out_snapped_fx) *out_snapped_fx = sinf(kAngles[best_dir]);
        if (out_snapped_fz) *out_snapped_fz = cosf(kAngles[best_dir]);
        return static_cast<uint8_t>(best_dir);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (out_snapped_fx) *out_snapped_fx = fx;
        if (out_snapped_fz) *out_snapped_fz = fz;
        return 0;
    }
}

// Read or write the exact 64x64 uint16 heightmap patch for (poly_num, cell_idx).
// Mirrors adv_game!0x1880EE..0x188364 and 0x188C30..0x188C8A instruction-for-instruction!
static bool seh_rw_heightmap_patch(void* trencher, uintptr_t adv_game,
                                   uint32_t poly_num, uint32_t cell_idx,
                                   uint16_t* buf4096, bool is_write) {
    __try {
        if (!trencher || !adv_game || !buf4096 || poly_num >= 9) return false;
        void* land = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(trencher) + TRENCHER_OFF_LANDBASE);
        if (!land) return false;
        auto lvt = *reinterpret_cast<void***>(land);

        using GetPolys_t = uint8_t*(__fastcall*)(void*);
        using GetFreq_t  = float(__fastcall*)(void*);
        using GetRes_t   = uint32_t(__fastcall*)(void*);
        auto get_polys = reinterpret_cast<GetPolys_t>(lvt[0x20 / 8]);
        auto get_freq  = reinterpret_cast<GetFreq_t>(lvt[0x40 / 8]);
        auto get_res   = reinterpret_cast<GetRes_t>(lvt[0x48 / 8]);

        uint8_t* polys = get_polys(land);
        if (!polys) return false;
        uint8_t* poly_rec = polys + static_cast<size_t>(poly_num) * 0x3A0;
        if (*reinterpret_cast<void**>(poly_rec + 0x50) == nullptr) return false;

        void* block_mgr = *reinterpret_cast<void**>(poly_rec + 0x58 + 0x48);
        if (!block_mgr) return false;

        int freq_i = static_cast<int>(get_freq(land));
        if (freq_i < 32) return false;
        uint32_t grid_w = static_cast<uint32_t>(freq_i) >> 5;
        if (grid_w == 0) return false;

        uint32_t cell_y = cell_idx / grid_w;
        uint32_t cell_x = cell_idx % grid_w;

        uint32_t hm_res = get_res(land);
        uint32_t scale = hm_res / static_cast<uint32_t>(freq_i);
        if (scale == 0 || scale > 8) return false;

        uint32_t start_bx = (cell_x * (scale << 5)) >> 2;
        uint32_t start_by = (cell_y * (scale << 5)) >> 2;
        uint32_t max_blk  = (*reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(block_mgr) + 8)) >> 2;

        using BlockOp_t = void(__fastcall*)(void*, uint32_t, uint32_t, uint16_t*, uint32_t);
        auto fn = reinterpret_cast<BlockOp_t>(adv_game + (is_write ? GAME_RVA_HM_WRITE_BLOCK : GAME_RVA_HM_READ_BLOCK));

        for (uint32_t ix = 0; ix < 16; ++ix) {
            uint32_t bx = start_bx + ix;
            if (bx >= max_blk) continue;
            for (uint32_t iy = 0; iy < 16; ++iy) {
                uint32_t by = start_by + iy;
                if (by >= max_blk) continue;
                uint16_t* dst = buf4096 + ((iy << 6) + ix) * 4;
                fn(block_mgr, bx, by, dst, 0x40);
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static uint32_t seh_get_atlas_width(void* trencher) {
    __try {
        if (!trencher) return 0;
        uint8_t* atlas = *reinterpret_cast<uint8_t**>(reinterpret_cast<uintptr_t>(trencher) + TRENCHER_OFF_ATLAS_PTR);
        if (!atlas) return 0;
        uint32_t num_mips = *reinterpret_cast<uint32_t*>(atlas + 0x80);
        if (num_mips == 0 || num_mips > 32) return 0;
        uint16_t w = *reinterpret_cast<uint16_t*>(atlas + static_cast<size_t>(num_mips - 1) * 8 + 0x88);
        return static_cast<uint32_t>(w);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static bool seh_carve_trench(void* intereff, void* trencher,
                             uint32_t poly_num, uint32_t cell_idx,
                             uint32_t trench_type, uint32_t dir8,
                             uint32_t variant, uint32_t flags) {
    __try {
        if (!trencher) return false;
        auto tvt = *reinterpret_cast<void***>(trencher);
        using Carve_t = uint8_t(__fastcall*)(void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
        auto carve = reinterpret_cast<Carve_t>(tvt[0x30 / 8]);
        uint8_t ok = carve(trencher, poly_num, cell_idx, trench_type, dir8, variant, flags);

        // Commit dug-earth ground material update immediately if matman is available
        void* matman = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(trencher) + TRENCHER_OFF_MATMAN);
        if (matman) {
            auto mvt = *reinterpret_cast<void***>(matman);
            using CommitMat_t = void(__fastcall*)(void*);
            auto commit_mat = reinterpret_cast<CommitMat_t>(mvt[0x50 / 8]);
            commit_mat(matman);
        }

        // Wait for async orender / terrain rebuild queue so Host & Client finalize on the exact same turn
        if (intereff) {
            void* q210 = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_ORENDER_Q);
            if (q210) {
                auto qvt = *reinterpret_cast<void***>(q210);
                using IsBusy_t = uint8_t(__fastcall*)(void*);
                auto is_busy = reinterpret_cast<IsBusy_t>(qvt[0x70 / 8]);
                for (int w = 0; w < 500 && is_busy(q210); ++w) {
                    Sleep(1);
                }
            }
        }
        return ok != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static bool execute_stage1_carve(void* intereff, void* trencher, DigJob& job) {
    uintptr_t ag = g_adv_game_base.load();
    uint16_t before[4096] = {};
    uint16_t after[4096]  = {};
    bool got_before = seh_rw_heightmap_patch(trencher, ag, job.poly_num, job.cell_idx, before, false);

    // flags = 0x20: bit 5 clears hide_on_2d_map (adv_game!0x187B71) so native 2D map icon draws too
    bool ok = seh_carve_trench(intereff, trencher, job.poly_num, job.cell_idx,
                               job.stage1_type, job.dir8, 0u, 0x20u);

    if (ok && got_before && seh_rw_heightmap_patch(trencher, ag, job.poly_num, job.cell_idx, after, false)) {
        job.s1_delta.resize(4096);
        for (size_t i = 0; i < 4096; ++i) {
            int32_t d = static_cast<int32_t>(after[i]) - static_cast<int32_t>(before[i]);
            if (d < -32767) d = -32767;
            if (d >  32767) d =  32767;
            job.s1_delta[i] = static_cast<int16_t>(d);
        }
        job.has_s1_delta = true;
    }

    LOG_INFO("[TRENCH] Stage 1 (Hasty Foxholes) %s for unit=0x%08X poly=%u cell=%u type=%u dir8=%u (delta=%d)",
             ok ? "CARVED" : "FAILED", job.unit_handle, job.poly_num, job.cell_idx,
             job.stage1_type, job.dir8, job.has_s1_delta ? 1 : 0);
    return ok;
}

static bool execute_stage2_carve(void* intereff, void* trencher, DigJob& job) {
    uintptr_t ag = g_adv_game_base.load();

    // Undo Stage 1 heightmap delta cleanly before carving Stage 2 so additive carving
    // produces exact 1.0x native trench depth while preserving any shell craters!
    if (job.has_s1_delta && job.s1_delta.size() == 4096) {
        uint16_t cur[4096] = {};
        if (seh_rw_heightmap_patch(trencher, ag, job.poly_num, job.cell_idx, cur, false)) {
            apply_stage1_delta_subtract(cur, job.s1_delta.data());
            seh_rw_heightmap_patch(trencher, ag, job.poly_num, job.cell_idx, cur, true);
        }
    }

    uint32_t atlas_w = seh_get_atlas_width(trencher);
    uint32_t variant = (atlas_w >= 256) ? 2u : 0u;
    // flags = 0x20: draw on 2D map, and do NOT set bit 4 (0x10) so Stage 2 cleanly upgrades the same cell!
    bool ok = seh_carve_trench(intereff, trencher, job.poly_num, job.cell_idx,
                               job.stage2_type, job.dir8, variant, 0x20u);

    LOG_INFO("[TRENCH] Stage 2 (Full Trench) %s for unit=0x%08X poly=%u cell=%u type=%u dir8=%u var=%u (atlas_w=%u)",
             ok ? "CARVED" : "FAILED", job.unit_handle, job.poly_num, job.cell_idx,
             job.stage2_type, job.dir8, variant, atlas_w);
    return ok;
}

static void apply_event_internal(void* intereff, const TrenchDigEvent& ev) {
    if (ev.magic != TRENCH_EVENT_MAGIC || ev.unit_handle == 0) return;
    void* trencher = seh_get_trencher(intereff);
    if (!trencher) return;

    std::lock_guard<std::mutex> lk(g_mtx);

    if (ev.action == static_cast<uint8_t>(DigAction::Cancel)) {
        auto it = g_active_jobs.find(ev.unit_handle);
        if (it != g_active_jobs.end()) {
            LOG_INFO("[TRENCH] Cancelled dig for unit=0x%08X (stage=%u)", ev.unit_handle, it->second.stage);
            g_active_jobs.erase(it);
        }
        return;
    }

    if (ev.action == static_cast<uint8_t>(DigAction::StartOrToggle)) {
        auto it = g_active_jobs.find(ev.unit_handle);
        if (it != g_active_jobs.end()) {
            LOG_INFO("[TRENCH] Toggled OFF dig for unit=0x%08X (was stage=%u)", ev.unit_handle, it->second.stage);
            g_active_jobs.erase(it);
            return;
        }

        // Prevent two different squads from digging the exact same cell simultaneously
        for (const auto& kv : g_active_jobs) {
            if (kv.second.poly_num == ev.poly_num && kv.second.cell_idx == ev.cell_idx) {
                LOG_INFO("[TRENCH] Cell poly=%u cell=%u already being dug by unit=0x%08X; ignoring 0x%08X",
                         ev.poly_num, ev.cell_idx, kv.first, ev.unit_handle);
                return;
            }
        }

        DigClass dcls = dig_class_from_event(ev.stage1_type, ev.s2_ms);
        bool single_stage = (ev.s2_ms == 0u);

        uint64_t ckey = make_cell_key(ev.poly_num, ev.cell_idx);
        auto crit = g_cell_records.find(ckey);
        if (crit != g_cell_records.end() && is_cell_already_dug(dcls, crit->second.stage)) {
            LOG_INFO("[TRENCH] Cell poly=%u cell=%u already dug (stage=%u); ignoring 0x%08X",
                     ev.poly_num, ev.cell_idx, crit->second.stage, ev.unit_handle);
            return;
        }

        DigJob job;
        job.unit_handle = ev.unit_handle;
        job.poly_num    = ev.poly_num;
        job.cell_idx    = ev.cell_idx;
        job.dig_class   = dcls;
        job.dir8        = ev.dir8 & 7u;
        job.stage1_type = ev.stage1_type < 16 ? ev.stage1_type : 8u;
        job.stage2_type = ev.stage2_type < 16 ? ev.stage2_type : 0u;
        if (crit != g_cell_records.end() && should_resume_stage2(dcls, crit->second.stage)) {
            // Resume directly into Stage 2 using saved Stage 1 heightmap delta (infantry only)!
            job.stage        = 2;
            job.has_s1_delta = (crit->second.s1_delta.size() == 4096);
            job.s1_delta     = crit->second.s1_delta;
        } else {
            job.stage = 1;
        }
        job.elapsed_ms  = 0;
        job.s1_ms       = ev.s1_ms >= 3000 ? ev.s1_ms : 25000;
        job.s2_ms       = single_stage ? 0u : (ev.s2_ms >= 3000 ? ev.s2_ms : 45000);
        job.anchor_x    = ev.anchor_x;
        job.anchor_y    = ev.anchor_y;
        job.anchor_z    = ev.anchor_z;
        job.fwd_x       = ev.fwd_x;
        job.fwd_z       = ev.fwd_z;

        uint8_t start_stage = job.stage;
        g_active_jobs[ev.unit_handle] = std::move(job);
        LOG_INFO("[TRENCH] Started %s (class=%u) for unit=0x%08X at (%.1f,%.1f,%.1f) poly=%u cell=%u dir8=%u types=%u->%u dur=%u/%ums",
                 single_stage ? "single-stage dig" : (start_stage == 2 ? "Stage 2 upgrade" : "2-stage dig"),
                 static_cast<unsigned>(dcls), ev.unit_handle, ev.anchor_x, ev.anchor_y, ev.anchor_z,
                 ev.poly_num, ev.cell_idx, ev.dir8, ev.stage1_type, ev.stage2_type, ev.s1_ms, ev.s2_ms);
    }
}

} // namespace

void set_module_bases(uintptr_t adv_game_base) {
    g_adv_game_base.store(adv_game_base);
}

void set_coop_bridge(IsCoopLockstepFn is_active_fn, EmitCoopEventFn emit_fn) {
    g_coop_is_active  = is_active_fn;
    g_coop_emit_event = emit_fn;
}

void reset_battle_state() {
    std::lock_guard<std::mutex> lk(g_mtx);
    g_active_jobs.clear();
    g_cell_records.clear();
    g_local_sp_queue.clear();
    g_flashes.clear();
    g_completed_count = 0;
    g_toast_text.clear();
    g_toast_ms = 0;
}

void set_config(const TrenchConfig& cfg) {
    std::lock_guard<std::mutex> lk(g_mtx);
    g_cfg.enabled                = cfg.enabled;
    g_cfg.stage1_sec             = clamp_u32(cfg.stage1_sec, 5u, 300u);
    g_cfg.stage2_sec             = clamp_u32(cfg.stage2_sec, 5u, 300u);
    g_cfg.allow_gun_emplacements = cfg.allow_gun_emplacements;
    g_cfg.gun_emplacement_sec    = clamp_u32(cfg.gun_emplacement_sec, 10u, 600u);
    g_cfg.allow_vehicle_scrapes  = cfg.allow_vehicle_scrapes;
    g_cfg.vehicle_scrape_sec     = clamp_u32(cfg.vehicle_scrape_sec, 10u, 600u);
}

TrenchConfig get_config() {
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_cfg;
}

bool is_trench_event(const uint8_t* data, size_t len) {
    if (!data || len != sizeof(TrenchDigEvent)) return false;
    uint32_t magic = 0;
    memcpy(&magic, data, 4);
    return magic == TRENCH_EVENT_MAGIC;
}

void apply_committed_event(void* intereff, const uint8_t* data, size_t len) {
    if (!is_trench_event(data, len)) return;
    TrenchDigEvent ev{};
    memcpy(&ev, data, sizeof(ev));
    apply_event_internal(intereff, ev);
}

void drain_local_sp_events(void* intereff) {
    std::deque<TrenchDigEvent> pending;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        if (g_local_sp_queue.empty()) return;
        pending.swap(g_local_sp_queue);
    }
    for (const auto& ev : pending) {
        apply_event_internal(intereff, ev);
    }
}

int request_dig_for_selected(void* intereff, bool battle_started) {
    TrenchConfig cfg = get_config();
    if (!cfg.enabled) {
        set_toast("TRENCH DIGGING DISABLED IN GTMF_TRENCH.INI", true);
        return 0;
    }
    if (!intereff) return 0;
    if (!battle_started) {
        set_toast("WAIT FOR BATTLE TO START BEFORE DIGGING", true);
        return 0;
    }

    void* trencher = seh_get_trencher(intereff);
    if (!trencher) {
        set_toast("TRENCH SYSTEM UNAVAILABLE ON THIS MAP", true);
        return 0;
    }

    uint32_t player_side = 0;
    if (!seh_get_player_side(trencher, &player_side)) {
        set_toast("CANNOT READ PLAYER SIDE", true);
        return 0;
    }

    uint32_t handles[32] = {};
    uint32_t hcount = seh_collect_selected_unit_handles(intereff, handles, 32);
    if (hcount == 0) {
        set_toast("SELECT AN INFANTRY SQUAD TO DIG TRENCH", true);
        return 0;
    }

    // Check whether ALL selected eligible infantry squads are already digging (so Alt+D cleanly toggles OFF)
    std::vector<uint32_t> eligible_digging;
    std::vector<TrenchDigEvent> to_start;
    bool any_stage2_resume = false;
    int non_infantry = 0;
    int blocked_cells = 0;
    int already_dug = 0;
    int non_friendly = 0;

    {
        std::lock_guard<std::mutex> lk(g_mtx);
        // Track cells claimed within this same Alt+D batch so 2 stacked squads don't pick the same cell
        std::vector<std::pair<uint32_t, uint32_t>> batch_cells;
        for (const auto& kv : g_active_jobs) {
            batch_cells.emplace_back(kv.second.poly_num, kv.second.cell_idx);
        }

        for (uint32_t i = 0; i < hcount; ++i) {
            uint32_t uh = handles[i];
            if (g_active_jobs.find(uh) != g_active_jobs.end()) {
                eligible_digging.push_back(uh);
                continue;
            }

            SquadQuery sq{};
            if (!seh_query_squad(trencher, uh, player_side, &sq) || !sq.valid) continue;
            if (!sq.is_friendly) { non_friendly++; continue; }
            DigClass dcls = classify_dig_unit(!sq.is_infantry, sq.cfg_tr_type,
                                              cfg.allow_gun_emplacements, cfg.allow_vehicle_scrapes);
            if (dcls == DigClass::None) { non_infantry++; continue; }
            if (!sq.is_alive) continue;

            CellQuery cq{};
            if (!seh_query_cell(trencher, uh, sq.cx, sq.cy, sq.cz, &cq) || !cq.valid || cq.blocked) {
                LOG_INFO("[TRENCH] Cell rejected for unit=0x%08X pos=(%.1f,%.1f,%.1f) valid=%d poly=%u cell=%u flags=0x%08X",
                         uh, sq.cx, sq.cy, sq.cz, cq.valid ? 1 : 0, cq.poly_num, cq.cell_idx, cq.flags);
                blocked_cells++;
                continue;
            }

            uint64_t ckey = make_cell_key(cq.poly_num, cq.cell_idx);
            auto crit = g_cell_records.find(ckey);
            if (crit != g_cell_records.end() && is_cell_already_dug(dcls, crit->second.stage)) {
                already_dug++;
                continue;
            }

            // Block digging on top of pre-existing trenches (battle-start / operational carryover / enemy / map-baked),
            // while still allowing infantry to resume Stage 2 on a Stage 1 foxhole cell we carved earlier.
            bool is_own_stage1 = (crit != g_cell_records.end() && should_resume_stage2(dcls, crit->second.stage));
            if (is_own_stage1) any_stage2_resume = true;
            ExistingTrenchHit hit{};
            if (!is_own_stage1 && seh_has_existing_trench(trencher, cq.poly_num, cq.cell_idx, sq.cx, sq.cy, sq.cz, &hit)) {
                LOG_INFO("[TRENCH] Pre-existing trench detected near unit=0x%08X pos=(%.1f,%.1f,%.1f) poly=%u cell=%u (slot_cell=0x%04X prio=%.1f flags=0x%X dist=%.1fm)",
                         uh, sq.cx, sq.cy, sq.cz, cq.poly_num, cq.cell_idx, hit.slot_cell, hit.prio, hit.sflags, hit.dist_m);
                already_dug++;
                continue;
            }

            bool dup_cell = false;
            for (const auto& bc : batch_cells) {
                if (bc.first == cq.poly_num && bc.second == cq.cell_idx) { dup_cell = true; break; }
            }
            if (dup_cell) {
                blocked_cells++;
                continue;
            }

            float sfx = sq.fx, sfz = sq.fz;
            uint8_t dir8 = seh_compute_dir8(trencher, sq.fx, sq.fz, &sfx, &sfz);

            TrenchDigEvent ev{};
            ev.magic       = TRENCH_EVENT_MAGIC;
            ev.action      = static_cast<uint8_t>(DigAction::StartOrToggle);
            ev.dir8        = dir8;
            if (dcls == DigClass::Infantry) {
                // Stage 1: hasty foxholes (type 8); Stage 2: full squad trench (type 0 if >=7 men, else deepened type 8)
                ev.stage1_type = 8u;
                ev.stage2_type = (sq.soldier_cnt >= 7) ? 0u : 8u;
                ev.s1_ms       = cfg.stage1_sec * 1000u;
                ev.s2_ms       = cfg.stage2_sec * 1000u;
            } else if (dcls == DigClass::GunEmplacement) {
                ev.stage1_type = static_cast<uint8_t>(sq.cfg_tr_type);
                ev.stage2_type = static_cast<uint8_t>(sq.cfg_tr_type);
                ev.s1_ms       = cfg.gun_emplacement_sec * 1000u;
                ev.s2_ms       = 0u;
            } else {
                ev.stage1_type = static_cast<uint8_t>(sq.cfg_tr_type);
                ev.stage2_type = static_cast<uint8_t>(sq.cfg_tr_type);
                ev.s1_ms       = cfg.vehicle_scrape_sec * 1000u;
                ev.s2_ms       = 0u;
            }
            ev.unit_handle = uh;
            ev.poly_num    = cq.poly_num;
            ev.cell_idx    = cq.cell_idx;
            ev.anchor_x    = sq.cx;
            ev.anchor_y    = sq.cy;
            ev.anchor_z    = sq.cz;
            ev.fwd_x       = sfx;
            ev.fwd_z       = sfz;

            batch_cells.emplace_back(cq.poly_num, cq.cell_idx);
            to_start.push_back(ev);
        }
    }

    auto dispatch = [&](const TrenchDigEvent& ev) {
        if (g_coop_is_active && g_coop_emit_event && g_coop_is_active()) {
            g_coop_emit_event(reinterpret_cast<const uint8_t*>(&ev), sizeof(ev));
        } else {
            std::lock_guard<std::mutex> lk(g_mtx);
            g_local_sp_queue.push_back(ev);
        }
    };

    if (!to_start.empty()) {
        for (const auto& ev : to_start) dispatch(ev);
        char msg[96];
        if (to_start.size() == 1) {
            DigClass dc = dig_class_from_event(to_start[0].stage1_type, to_start[0].s2_ms);
            if (dc == DigClass::GunEmplacement) {
                snprintf(msg, sizeof(msg), "DIGGING GUN EMPLACEMENT (%us)", cfg.gun_emplacement_sec);
            } else if (dc == DigClass::VehicleScrape) {
                snprintf(msg, sizeof(msg), "DIGGING HULL-DOWN POSITION (%us)", cfg.vehicle_scrape_sec);
            } else if (any_stage2_resume) {
                snprintf(msg, sizeof(msg), "RESUMING STAGE 2 TRENCH (%us)", cfg.stage2_sec);
            } else {
                snprintf(msg, sizeof(msg), "DIGGING IN (2-STAGE: %us FOXHOLES -> +%us TRENCH)",
                         cfg.stage1_sec, cfg.stage2_sec);
            }
        } else {
            snprintf(msg, sizeof(msg), "%zu UNITS DIGGING IN", to_start.size());
        }
        set_toast(msg, false);
        return static_cast<int>(to_start.size());
    }

    if (!eligible_digging.empty()) {
        for (uint32_t uh : eligible_digging) {
            TrenchDigEvent ev{};
            ev.magic       = TRENCH_EVENT_MAGIC;
            ev.action      = static_cast<uint8_t>(DigAction::Cancel);
            ev.unit_handle = uh;
            dispatch(ev);
        }
        char msg[96];
        if (eligible_digging.size() == 1) snprintf(msg, sizeof(msg), "TRENCH DIGGING CANCELLED");
        else snprintf(msg, sizeof(msg), "CANCELLED DIGGING FOR %zu SQUADS", eligible_digging.size());
        set_toast(msg, false);
        return static_cast<int>(eligible_digging.size());
    }

    if (already_dug > 0) {
        set_toast("CANNOT DIG HERE: ALREADY ENTRENCHED", true);
    } else if (blocked_cells > 0) {
        set_toast("CANNOT DIG HERE: OBSTRUCTED OR EXISTING TRENCH", true);
    } else if (non_infantry > 0) {
        set_toast("UNIT TYPE CANNOT DIG OR DISABLED IN INI", true);
    } else if (non_friendly > 0) {
        set_toast("SELECT FRIENDLY UNITS", true);
    } else {
        set_toast("NO ELIGIBLE UNIT SELECTED", true);
    }
    return 0;
}

int cancel_all_digs(void* intereff) {
    if (!intereff) return 0;
    std::vector<uint32_t> handles;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        handles.reserve(g_active_jobs.size());
        for (const auto& kv : g_active_jobs) {
            handles.push_back(kv.first);
        }
    }
    if (handles.empty()) {
        set_toast("NO ACTIVE DIG JOBS TO CANCEL", false);
        return 0;
    }

    for (uint32_t uh : handles) {
        TrenchDigEvent ev{};
        ev.magic       = TRENCH_EVENT_MAGIC;
        ev.action      = static_cast<uint8_t>(DigAction::Cancel);
        ev.unit_handle = uh;
        if (g_coop_is_active && g_coop_emit_event && g_coop_is_active()) {
            g_coop_emit_event(reinterpret_cast<const uint8_t*>(&ev), sizeof(ev));
        } else {
            std::lock_guard<std::mutex> lk(g_mtx);
            g_local_sp_queue.push_back(ev);
        }
    }

    char msg[64];
    snprintf(msg, sizeof(msg), "CANCELLED %zu DIG JOB%s", handles.size(), handles.size() == 1 ? "" : "S");
    set_toast(msg, false);
    return static_cast<int>(handles.size());
}

void tick_sim(void* intereff, uint32_t phys_ms) {
    if (!intereff || phys_ms == 0) return;

    void* trencher = seh_get_trencher(intereff);
    if (!trencher) return;

    uint32_t player_side = 0;
    if (!seh_get_player_side(trencher, &player_side)) return;

    // Collect actions in deterministic sorted unit_handle order!
    std::vector<uint32_t> to_erase;
    std::vector<uint32_t> stage1_due;
    std::vector<uint32_t> stage2_due;

    {
        std::lock_guard<std::mutex> lk(g_mtx);
        if (g_active_jobs.empty()) return;

        for (auto& kv : g_active_jobs) {
            DigJob& job = kv.second;
            job.elapsed_ms   += phys_ms;
            job.check_acc_ms += phys_ms;

            // Periodically verify squad is still alive and holding position (deterministic sim-ms interval!)
            if (job.check_acc_ms >= 500u) {
                job.check_acc_ms -= 500u;
                SquadQuery sq{};
                if (!seh_query_squad(trencher, job.unit_handle, player_side, &sq) || !sq.is_alive) {
                    LOG_INFO("[TRENCH] Stopping dig for unit=0x%08X (squad lost/inactive)", job.unit_handle);
                    to_erase.push_back(job.unit_handle);
                    continue;
                }
                float dx = sq.cx - job.anchor_x;
                float dz = sq.cz - job.anchor_z;
                if ((dx * dx + dz * dz) > kLeashRadiusSq) {
                    LOG_INFO("[TRENCH] Stopping dig for unit=0x%08X (moved %.1fm from dig site)",
                             job.unit_handle, sqrtf(dx * dx + dz * dz));
                    to_erase.push_back(job.unit_handle);
                    if (job.stage == 2) {
                        set_toast_locked("SQUAD MOVED -- KEPT STAGE 1 FOXHOLES", false);
                    } else {
                        set_toast_locked("SQUAD MOVED -- DIGGING CANCELLED", true);
                    }
                    continue;
                }
            }

            if (job.stage == 1 && job.elapsed_ms >= job.s1_ms) {
                stage1_due.push_back(job.unit_handle);
            } else if (job.stage == 2 && job.elapsed_ms >= job.s2_ms) {
                stage2_due.push_back(job.unit_handle);
            }
        }

        for (uint32_t uh : to_erase) g_active_jobs.erase(uh);
    }

    // Execute engine terrain carves OUTSIDE mutex lock (still deterministic sorted unit_handle order!)
    for (uint32_t uh : stage1_due) {
        DigJob job_copy;
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            auto it = g_active_jobs.find(uh);
            if (it == g_active_jobs.end()) continue;
            job_copy = it->second;
        }

        bool ok = execute_stage1_carve(intereff, trencher, job_copy);

        std::lock_guard<std::mutex> lk(g_mtx);
        auto it = g_active_jobs.find(uh);
        if (it == g_active_jobs.end()) continue;
        if (ok) {
            uint64_t ckey = make_cell_key(it->second.poly_num, it->second.cell_idx);
            if (it->second.s2_ms == 0u) {
                // Single-stage gun pit or vehicle hull-down scrape complete!
                g_completed_count++;
                g_cell_records[ckey].stage = 2;
                g_cell_records[ckey].s1_delta.clear();
                g_flashes.push_back({uh, it->second.dig_class, 2, it->second.anchor_x, it->second.anchor_y,
                                     it->second.anchor_z, it->second.fwd_x, it->second.fwd_z, GetTickCount64()});
                set_toast_locked(it->second.dig_class == DigClass::VehicleScrape
                                 ? "HULL-DOWN POSITION COMPLETE!"
                                 : "GUN EMPLACEMENT COMPLETE!", false);
                g_active_jobs.erase(it);
            } else {
                it->second.stage = 2;
                it->second.elapsed_ms = 0;
                it->second.has_s1_delta = job_copy.has_s1_delta;
                it->second.s1_delta = job_copy.s1_delta;
                g_cell_records[ckey].stage = 1;
                g_cell_records[ckey].s1_delta = std::move(job_copy.s1_delta);
                g_flashes.push_back({uh, DigClass::Infantry, 1, it->second.anchor_x, it->second.anchor_y,
                                     it->second.anchor_z, it->second.fwd_x, it->second.fwd_z, GetTickCount64()});
                set_toast_locked("STAGE 1 FOXHOLES READY -- DEEPENING TO FULL TRENCH", false);
            }
        } else {
            g_active_jobs.erase(it);
            set_toast_locked("ENTRENCHING FAILED ON THIS CELL", true);
        }
    }

    for (uint32_t uh : stage2_due) {
        DigJob job_copy;
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            auto it = g_active_jobs.find(uh);
            if (it == g_active_jobs.end()) continue;
            job_copy = it->second;
        }

        bool ok = execute_stage2_carve(intereff, trencher, job_copy);

        std::lock_guard<std::mutex> lk(g_mtx);
        auto it = g_active_jobs.find(uh);
        if (it != g_active_jobs.end()) {
            if (ok) {
                g_completed_count++;
                uint64_t ckey = make_cell_key(it->second.poly_num, it->second.cell_idx);
                g_cell_records[ckey].stage = 2;
                g_cell_records[ckey].s1_delta.clear();
                g_flashes.push_back({uh, DigClass::Infantry, 2, it->second.anchor_x, it->second.anchor_y, it->second.anchor_z,
                                     it->second.fwd_x, it->second.fwd_z, GetTickCount64()});
                set_toast_locked("FULL TRENCH COMPLETE!", false);
            }
            g_active_jobs.erase(it);
        }
    }
}

TrenchHudSnapshot get_hud_snapshot() {
    uint64_t now = GetTickCount64();
    std::lock_guard<std::mutex> lk(g_mtx);

    TrenchHudSnapshot out;
    out.active_count    = static_cast<uint32_t>(g_active_jobs.size());
    out.completed_count = g_completed_count;

    if (!g_toast_text.empty() && now >= g_toast_ms && (now - g_toast_ms) < 3500ULL) {
        out.has_toast     = true;
        out.toast_is_warn = g_toast_warn;
        out.toast_age_sec = static_cast<float>(now - g_toast_ms) / 1000.0f;
        out.toast_text    = g_toast_text;
    }

    for (const auto& kv : g_active_jobs) {
        const DigJob& j = kv.second;
        TrenchVisualMarker m;
        m.unit_handle = j.unit_handle;
        m.dig_class   = static_cast<uint8_t>(j.dig_class);
        m.stage       = j.stage;
        uint32_t cur_dur = (j.stage == 1) ? j.s1_ms : j.s2_ms;
        m.progress    = cur_dur > 0 ? (std::min)(1.0f, static_cast<float>(j.elapsed_ms) / static_cast<float>(cur_dur)) : 1.0f;
        uint32_t tot_dur = j.s1_ms + j.s2_ms;
        uint32_t tot_el  = (j.stage == 1) ? j.elapsed_ms : (j.s1_ms + j.elapsed_ms);
        m.total_frac  = tot_dur > 0 ? (std::min)(1.0f, static_cast<float>(tot_el) / static_cast<float>(tot_dur)) : 1.0f;
        m.remaining_sec = (cur_dur > j.elapsed_ms) ? ((cur_dur - j.elapsed_ms + 999u) / 1000u) : 0u;
        m.x = j.anchor_x; m.y = j.anchor_y; m.z = j.anchor_z;
        m.fwd_x = j.fwd_x; m.fwd_z = j.fwd_z;
        out.markers.push_back(m);
    }

    // Prune & include brief completion banners (3.5s)
    auto it = g_flashes.begin();
    while (it != g_flashes.end()) {
        if (now < it->created_ms || (now - it->created_ms) > 3500ULL) {
            it = g_flashes.erase(it);
        } else {
            TrenchVisualMarker m;
            m.unit_handle     = it->unit_handle;
            m.dig_class       = static_cast<uint8_t>(it->dig_class);
            m.stage           = 3;
            m.stage_just_done = it->stage_done;
            m.flash_age_sec   = static_cast<float>(now - it->created_ms) / 1000.0f;
            m.x = it->x; m.y = it->y; m.z = it->z;
            m.fwd_x = it->fwd_x; m.fwd_z = it->fwd_z;
            out.markers.push_back(m);
            ++it;
        }
    }

    return out;
}

} // namespace gtmf::trench
