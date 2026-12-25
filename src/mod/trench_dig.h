#pragma once
#include <cstdint>
#include <vector>
#include <string>

namespace gtmf::trench {

// Custom opaque lockstep event carried inside LocalOrderCaptured -> TurnCommit.
// Intercepted in Detour_CtrltimerTick BEFORE adv_interf!INTERF_REPLAY_EVENT.
constexpr uint32_t TRENCH_EVENT_MAGIC = 0x54524E43u; // "TRNC"

enum class DigAction : uint8_t {
    StartOrToggle = 1,
    Cancel        = 2,
};

#pragma pack(push, 1)
struct TrenchDigEvent {
    uint32_t magic;        // TRENCH_EVENT_MAGIC
    uint8_t  action;       // DigAction
    uint8_t  dir8;         // 0..7 engine trench dir8 (carve_trench arg)
    uint8_t  stage1_type;  // trench_type for Stage 1 (8 = hasty foxholes)
    uint8_t  stage2_type;  // trench_type for Stage 2 (0 = full squad trench, 8 = prepared small trench)
    uint32_t unit_handle;  // deterministic div_unit handle
    uint32_t poly_num;     // 0..8 (from i_landbase::vt[0x38])
    uint32_t cell_idx;     // from i_plcmapeff::vt[0x40]
    uint32_t s1_ms;        // Stage 1 duration in sim ms (baked at command time for determinism)
    uint32_t s2_ms;        // Stage 2 duration in sim ms
    float    anchor_x;     // squad centroid X at dig start
    float    anchor_y;     // squad centroid Y
    float    anchor_z;     // squad centroid Z
    float    fwd_x;        // unit forward X (for diegetic facing indicator)
    float    fwd_z;        // unit forward Z
};
#pragma pack(pop)

struct TrenchConfig {
    bool     enabled                = true;
    uint32_t stage1_sec             = 25;  // Hasty foxholes (infantry)
    uint32_t stage2_sec             = 45;  // Full prepared trench (infantry, additional after Stage 1)
    bool     allow_gun_emplacements = true;
    uint32_t gun_emplacement_sec    = 120; // AT / field gun / mortar / MG pit (single-stage)
    bool     allow_vehicle_scrapes  = true;
    uint32_t vehicle_scrape_sec     = 150; // Vehicle hull-down scrape (single-stage)
};

// Renderable snapshot of an active or recently finished dig job for D3D11 diegetic UI
struct TrenchVisualMarker {
    uint32_t unit_handle = 0;
    uint8_t  dig_class   = 1;     // 1 = Infantry, 2 = GunEmplacement, 3 = VehicleScrape
    uint8_t  stage       = 1;     // 1 = stage 1, 2 = stage 2, 3 = completed flash
    float    progress    = 0.0f;  // 0.0 .. 1.0 within current stage
    float    total_frac  = 0.0f;  // 0.0 .. 1.0 overall 2-stage progress
    float    x = 0.0f, y = 0.0f, z = 0.0f;
    float    fwd_x = 0.0f, fwd_z = 1.0f;
    uint32_t remaining_sec = 0;
    float    flash_age_sec = 0.0f; // used when stage == 3 (completed banner)
    uint8_t  stage_just_done = 0;  // 1 or 2 for brief stage-done flash
};

struct TrenchHudSnapshot {
    uint32_t active_count    = 0;
    uint32_t completed_count = 0;
    bool     has_toast       = false;
    bool     toast_is_warn   = false;
    float    toast_age_sec   = 0.0f;
    std::string toast_text;
    std::vector<TrenchVisualMarker> markers;
};

// Optional Co-op lockstep event sink (registered when gtmf-coop host API is attached)
using IsCoopLockstepFn = bool(*)();
using EmitCoopEventFn  = void(*)(const uint8_t* data, uint32_t len);

// Lifecycle & config
void set_module_bases(uintptr_t adv_game_base);
void set_coop_bridge(IsCoopLockstepFn is_active_fn, EmitCoopEventFn emit_fn);
void reset_battle_state();
void set_config(const TrenchConfig& cfg);
TrenchConfig get_config();

// Player command entry point (callable from Alt+D hotkey).
// Validates selected friendly infantry squads & terrain cells, then either:
//   - Co-op lockstep active: emits TrenchDigEvent(s) through LockstepManager::on_local_order_captured
//   - Offline SP: queues TrenchDigEvent(s) for deterministic SP sim tick execution
// Returns number of squads affected (started or cancelled).
int request_dig_for_selected(void* intereff, bool battle_started);
int cancel_all_digs(void* intereff);

// Lockstep & SP event dispatch (called inside Detour_CtrltimerTick)
bool is_trench_event(const uint8_t* data, size_t len);
void apply_committed_event(void* intereff, const uint8_t* data, size_t len);

// Advance all active 2-stage dig jobs by exact simulation delta (phys_ms).
// MUST be called on the main sim thread inside Detour_CtrltimerTick (both Co-op and SP).
void tick_sim(void* intereff, uint32_t phys_ms);

// Drain any locally queued SP events (called in SP Detour_CtrltimerTick before tick_sim)
void drain_local_sp_events(void* intereff);

// Thread-safe snapshot for D3D11 overlay rendering (works in both SP and Co-op!)
TrenchHudSnapshot get_hud_snapshot();

} // namespace gtmf::trench
