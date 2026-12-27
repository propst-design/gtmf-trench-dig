#include "trench_dig.h"
#include "trench_logic.h"
#include "../common/plugin_api.h"
#include "../common/hook.h"
#include "../common/game_build.h"
#include "../common/log.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>
#include <algorithm>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

namespace gtmf::trench_runtime {

namespace {

// Verified RVAs for GRAVITECH3 ver. 6.00 (Build Sep 20 2024 16:43:17 final release, x64)
constexpr uintptr_t RVA_INTERF_FRAME_UPDATE  = 0x54C20; // adv_interf.codelib (18 stolen bytes)
constexpr uintptr_t RVA_MAIN_CTRLTIMER_TICK  = 0x0DA80; // base_main.codelib  (16 stolen bytes: 14 would split an instruction)
constexpr uintptr_t RVA_BASIC_RENDER_PRESENT = 0x868A0; // basic_render.codelib (18 stolen bytes)
constexpr size_t    INTERF_OFF_CAMERA        = 0x1F8;
constexpr size_t    OBJMAN_VT_SIM_TICK_MARK  = 0x220;

const GtmfCoopHostApiV1* g_coop_api = nullptr;
std::atomic<bool>        g_attached_coop{false};
std::atomic<bool>        g_standalone_hooks{false};
bool                     g_alt_d_prev = false;

// INI configuration (gtmf_trench.ini)
bool     g_cfg_enabled = true;
uint32_t g_cfg_s1_sec  = 25;
uint32_t g_cfg_s2_sec  = 45;

void load_trench_config() {
    g_cfg_enabled = GetPrivateProfileIntA("trench", "enabled", 1, ".\\gtmf_trench.ini") != 0;
    int s1   = GetPrivateProfileIntA("trench", "stage1_sec", 25, ".\\gtmf_trench.ini");
    int s2   = GetPrivateProfileIntA("trench", "stage2_sec", 45, ".\\gtmf_trench.ini");
    bool ag  = GetPrivateProfileIntA("trench", "allow_gun_emplacements", 1, ".\\gtmf_trench.ini") != 0;
    int gs   = GetPrivateProfileIntA("trench", "gun_emplacement_sec", 120, ".\\gtmf_trench.ini");
    bool av  = GetPrivateProfileIntA("trench", "allow_vehicle_scrapes", 1, ".\\gtmf_trench.ini") != 0;
    int vs   = GetPrivateProfileIntA("trench", "vehicle_scrape_sec", 150, ".\\gtmf_trench.ini");
    if (s1 < 5 || s1 > 300) s1 = 25;
    if (s2 < 5 || s2 > 300) s2 = 45;
    if (gs < 10 || gs > 600) gs = 120;
    if (vs < 10 || vs > 600) vs = 150;
    g_cfg_s1_sec = static_cast<uint32_t>(s1);
    g_cfg_s2_sec = static_cast<uint32_t>(s2);
    trench::set_config({g_cfg_enabled, g_cfg_s1_sec, g_cfg_s2_sec,
                        ag, static_cast<uint32_t>(gs),
                        av, static_cast<uint32_t>(vs)});
}

// =========================================================================
// Shared 3D Diegetic Overlay Rendering (used via GtmfOverlayDrawV1 in BOTH modes!)
// =========================================================================
void render_trench_world_overlay(const GtmfOverlayDrawV1* d, bool is_tacgame) {
    if (!d || !is_tacgame) return;
    auto tr = trench::get_hud_snapshot();
    if (tr.markers.empty() && !tr.has_toast) return;

    float sw = d->screen_w;
    float sh = d->screen_h;

    for (const auto& m : tr.markers) {
        float sx = 0.0f, sy = 0.0f;
        if (!d->project_world(m.x, m.y + 3.2f, m.z, &sx, &sy)) continue;
        if (sx < 24.0f || sx > sw - 24.0f || sy < 56.0f || sy > sh - 116.0f) continue;

        if (m.stage == 3) {
            float fade = (m.flash_age_sec > 2.3f) ? (1.0f - (m.flash_age_sec - 2.3f) / 1.2f) : 1.0f;
            if (fade < 0.0f) fade = 0.0f;
            float ar = (m.stage_just_done == 1) ? 0.94f : 0.30f;
            float ag = (m.stage_just_done == 1) ? 0.76f : 0.90f;
            float ab = (m.stage_just_done == 1) ? 0.28f : 0.48f;
            float p = (m.flash_age_sec < 1.2f) ? (m.flash_age_sec / 1.2f) : 1.0f;
            if (p < 1.0f) {
                d->push_ring(sx, sy + 6.0f, 10.0f + p * 26.0f, 2.0f, 24, ar, ag, ab, (1.0f - p) * 0.90f);
            }
            const char* btxt = (m.stage_just_done == 1) ? "FOXHOLES READY (1/2)"
                             : (m.dig_class == 2) ? "GUN PIT READY"
                             : (m.dig_class == 3) ? "HULL-DOWN READY"
                             : "TRENCH COMPLETE (2/2)";
            float by_off = (m.stage_just_done == 1) ? (-46.0f - m.flash_age_sec * 8.0f) : (-22.0f - m.flash_age_sec * 6.0f);
            float half_pill = static_cast<float>(strlen(btxt)) * 3.0f * 1.10f + 10.0f;
            float csx = (std::max)(half_pill + 6.0f, (std::min)(sw - half_pill - 6.0f, sx));
            float csy = (std::max)(58.0f, sy + by_off);
            d->push_pill_tag(csx, csy, 1.10f, btxt, ar, ag, ab, fade * 0.96f);
            continue;
        }

        float ar = (m.stage == 1) ? 0.94f : 0.34f;
        float ag = (m.stage == 1) ? 0.76f : 0.90f;
        float ab = (m.stage == 1) ? 0.28f : 0.50f;
        if (m.dig_class == 2)      { ar = 0.96f; ag = 0.64f; ab = 0.24f; }
        else if (m.dig_class == 3) { ar = 0.42f; ag = 0.78f; ab = 0.96f; }

        // Ground-projected entrenchment footprint outline (open-rear bracket / horseshoe / U-berm)
        auto fpts = trench::compute_dig_footprint(
            m.x, m.y + 0.35f, m.z, m.fwd_x, m.fwd_z, static_cast<trench::DigClass>(m.dig_class));
        for (size_t i = 0; i + 1 < fpts.size(); ++i) {
            float p0x = 0.0f, p0y = 0.0f, p1x = 0.0f, p1y = 0.0f;
            if (d->project_world(fpts[i].x, fpts[i].y, fpts[i].z, &p0x, &p0y) &&
                d->project_world(fpts[i + 1].x, fpts[i + 1].y, fpts[i + 1].z, &p1x, &p1y)) {
                bool is_front = (fpts.size() == 4 && i == 1);
                d->push_line(p0x, p0y, p1x, p1y, is_front ? 2.2f : 1.6f, ar, ag, ab, 0.68f);
            }
        }

        // Ground-projected trench facing line & parapet chevron
        float g0x = 0.0f, g0y = 0.0f, g1x = 0.0f, g1y = 0.0f;
        if (d->project_world(m.x, m.y + 0.6f, m.z, &g0x, &g0y) &&
            d->project_world(m.x + m.fwd_x * 9.0f, m.y + 0.6f, m.z + m.fwd_z * 9.0f, &g1x, &g1y)) {
            d->push_line(g0x, g0y, g1x, g1y, 2.0f, ar, ag, ab, 0.78f);
            float dx = g1x - g0x, dy = g1y - g0y;
            float dlen = sqrtf(dx * dx + dy * dy);
            if (dlen > 4.0f) {
                dx /= dlen; dy /= dlen;
                float px = -dy, py = dx;
                d->push_tri(g1x + dx * 5.0f, g1y + dy * 5.0f,
                            g1x - dx * 3.0f + px * 4.5f, g1y - dy * 3.0f + py * 4.5f,
                            g1x - dx * 3.0f - px * 4.5f, g1y - dy * 3.0f - py * 4.5f,
                            ar, ag, ab, 0.90f);
            }
        }

        char tag[64];
        int pct = static_cast<int>(m.progress * 100.0f + 0.5f);
        if (m.dig_class == 2) {
            ar = 0.96f; ag = 0.64f; ab = 0.24f;
            snprintf(tag, sizeof(tag), "GUN PIT %d%% (%us)", pct, m.remaining_sec);
        } else if (m.dig_class == 3) {
            ar = 0.42f; ag = 0.78f; ab = 0.96f;
            snprintf(tag, sizeof(tag), "HULL-DOWN %d%% (%us)", pct, m.remaining_sec);
        } else if (m.stage == 1) {
            snprintf(tag, sizeof(tag), "DIG 1/2 FOXHOLES %d%% (%us)", pct, m.remaining_sec);
        } else {
            snprintf(tag, sizeof(tag), "DIG 2/2 TRENCH %d%% (%us)", pct, m.remaining_sec);
        }
        float half_pill = static_cast<float>(strlen(tag)) * 3.0f * 1.02f + 10.0f;
        float csx = (std::max)(half_pill + 6.0f, (std::min)(sw - half_pill - 6.0f, sx));
        d->push_pill_tag(csx, sy - 26.0f, 1.02f, tag, ar, ag, ab, 0.95f);

        float bw = 96.0f, bh = 7.0f;
        float bx = csx - bw * 0.5f;
        float by = sy - 10.0f;
        d->push_rect(bx + 1.0f, by + 1.0f, bw, bh, 0.0f, 0.0f, 0.0f, 0.55f);
        d->push_rect(bx, by, bw, bh, 0.05f, 0.07f, 0.06f, 0.90f);
        if (m.dig_class == 2 || m.dig_class == 3) {
            float fill = (bw - 2.0f) * m.progress;
            if (fill > 0.5f) d->push_rect(bx + 1.0f, by + 1.0f, fill, bh - 2.0f, ar, ag, ab, 0.96f);
        } else {
            float half_w = (bw - 3.0f) * 0.5f;
            if (m.stage == 1) {
                float fill = half_w * m.progress;
                if (fill > 0.5f) d->push_rect(bx + 1.0f, by + 1.0f, fill, bh - 2.0f, 0.94f, 0.76f, 0.28f, 0.96f);
            } else {
                d->push_rect(bx + 1.0f, by + 1.0f, half_w, bh - 2.0f, 0.94f, 0.76f, 0.28f, 0.96f);
                float fill2 = half_w * m.progress;
                if (fill2 > 0.5f) d->push_rect(bx + 2.0f + half_w, by + 1.0f, fill2, bh - 2.0f, 0.32f, 0.90f, 0.48f, 0.96f);
            }
            d->push_rect(bx + 1.0f + half_w, by, 1.0f, bh, 0.72f, 0.78f, 0.68f, 0.85f);
        }
        d->push_border(bx, by, bw, bh, 1.0f, ar, ag, ab, 0.65f);
    }

    if (tr.active_count > 0) {
        uint32_t min_rem = 0;
        bool has_rem = false;
        for (const auto& m : tr.markers) {
            if (m.stage == 1 || m.stage == 2) {
                if (!has_rem || m.remaining_sec < min_rem) {
                    min_rem = m.remaining_sec;
                    has_rem = true;
                }
            }
        }
        char banner[96];
        trench::format_active_dig_banner(tr.active_count, min_rem, tr.completed_count, banner, sizeof(banner));
        d->push_pill_tag(sw * 0.5f, sh - 224.0f, 1.05f, banner, 0.94f, 0.76f, 0.28f, 0.94f);
    }

    if (tr.has_toast && !tr.toast_text.empty()) {
        float fade = (tr.toast_age_sec > 2.5f) ? (1.0f - (tr.toast_age_sec - 2.5f) / 1.0f) : 1.0f;
        if (fade > 0.02f) {
            float tr_r = tr.toast_is_warn ? 0.96f : 0.94f;
            float tr_g = tr.toast_is_warn ? 0.38f : 0.78f;
            float tr_b = tr.toast_is_warn ? 0.26f : 0.30f;
            d->push_pill_tag(sw * 0.5f, sh - 196.0f, 1.25f, tr.toast_text.c_str(), tr_r, tr_g, tr_b, fade * 0.96f);
        }
    }
}

// =========================================================================
// Co-op Plugin Mode Callbacks (attached to gtmf-coop dinput8.dll)
// =========================================================================
void cb_battle_init(uintptr_t adv_game_base) {
    load_trench_config();
    trench::set_module_bases(adv_game_base);
    trench::reset_battle_state();
}

void cb_frame_update(void* intereff, bool battle_started, bool /*coop_active*/, bool menu_open, bool win_focused) {
    bool dig_req = false;
    bool cancel_all_req = false;
    if (win_focused && !menu_open) {
        bool alt   = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        bool key_d = alt && ((GetAsyncKeyState('D') & 0x8000) != 0);
        if (key_d && !g_alt_d_prev) {
            if (shift) cancel_all_req = true;
            else       dig_req = true;
        }
        g_alt_d_prev = key_d;
    } else {
        g_alt_d_prev = false;
    }
    if (cancel_all_req && intereff) {
        trench::cancel_all_digs(intereff);
    } else if (dig_req && intereff) {
        trench::request_dig_for_selected(intereff, battle_started);
    }
}

void cb_sim_tick(void* intereff, uint32_t phys_ms, bool coop_active) {
    if (!intereff) return;
    if (!coop_active) {
        trench::drain_local_sp_events(intereff);
    }
    if (phys_ms > 0) {
        trench::tick_sim(intereff, phys_ms);
    }
}

void cb_committed_event(void* intereff, const uint8_t* data, uint32_t len) {
    if (intereff && trench::is_trench_event(data, len)) {
        trench::apply_committed_event(intereff, data, len);
    }
}

// =========================================================================
// Standalone Single-Player Mode (used ONLY when gtmf-coop is NOT installed!)
// =========================================================================
namespace sp {

static const uint8_t FONT5X7[95][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
    {0x00,0x01,0x02,0x04,0x00},{0x20,0x54,0x54,0x54,0x78},{0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x20},
    {0x38,0x44,0x44,0x48,0x7F},{0x38,0x54,0x54,0x54,0x18},{0x08,0x7E,0x09,0x01,0x02},{0x0C,0x52,0x52,0x52,0x3E},
    {0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x44,0x3D,0x00},{0x7F,0x10,0x28,0x44,0x00},
    {0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x18,0x04,0x78},{0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},
    {0x7C,0x14,0x14,0x14,0x08},{0x08,0x14,0x14,0x18,0x7C},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x20},
    {0x04,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},
    {0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},{0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},
    {0x00,0x00,0x7F,0x00,0x00},{0x00,0x41,0x36,0x08,0x00},{0x10,0x08,0x08,0x10,0x08}
};

struct Vertex2D { float x, y, u, v, r, g, b, a; };
constexpr size_t MAX_VERTS = 65536;

const char* g_hlsl = R"(
Texture2D fontTex : register(t0);
SamplerState fontSamp : register(s0);
struct VSIn { float2 pos : POSITION; float2 uv : TEXCOORD0; float4 col : COLOR; };
struct PSIn { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; float4 col : COLOR; };
PSIn VSMain(VSIn v) { PSIn o; o.pos = float4(v.pos, 0.0, 1.0); o.uv = v.uv; o.col = v.col; return o; }
float4 PSMain(PSIn i) : SV_TARGET { return i.col * fontTex.Sample(fontSamp, i.uv); }
)";

hook::InlineHook g_hk_interf_update;
hook::InlineHook g_hk_ctrltimer_tick;
hook::InlineHook g_hk_pre_present;

using InterfUpdate_t    = void(__fastcall*)(void* intereff, float dt);
using CtrltimerTick_t   = void(__fastcall*)(void* ct, float dt, uint32_t arg3);
using ObjmanSimTick_t   = uint32_t(__fastcall*)(void* objman, uint8_t is_begin, double sim_time);
using RenderPrePresent_t = void(__fastcall*)(void* render_d3d11);

ObjmanSimTick_t   g_orig_sim_tick = nullptr;
std::atomic<bool> g_objman_hooked{false};
void*             g_intereff = nullptr;
std::atomic<bool> g_battle_started{false};
double            g_last_sim_time = -1.0;
uint32_t          g_pending_phys_ms = 0;

std::mutex g_cam_mtx;
bool       g_has_cam = false;
float      g_view_proj[16] = {};

ID3D11Device*             g_dev       = nullptr;
ID3D11DeviceContext*      g_ctx       = nullptr;
ID3D11VertexShader*       g_vs        = nullptr;
ID3D11PixelShader*        g_ps        = nullptr;
ID3D11InputLayout*        g_il        = nullptr;
ID3D11Buffer*             g_vb        = nullptr;
ID3D11BlendState*         g_bs        = nullptr;
ID3D11RasterizerState*    g_rs        = nullptr;
ID3D11DepthStencilState*  g_ds        = nullptr;
ID3D11Texture2D*          g_font_tex  = nullptr;
ID3D11ShaderResourceView* g_font_srv  = nullptr;
ID3D11SamplerState*       g_font_samp = nullptr;
std::vector<Vertex2D>     g_verts;
float                     g_sw = 1280.0f, g_sh = 720.0f;
float                     g_frame_vp[16] = {};
bool                      g_frame_has_cam = false;

constexpr int   kAtlasW = 512;
constexpr int   kAtlasH = 256;
constexpr float kSolidU = 1.5f / static_cast<float>(kAtlasW);
constexpr float kSolidV = 1.5f / static_cast<float>(kAtlasH);

struct GlyphMetric {
    float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
    float w_px = 0.0f, h_px = 0.0f, adv_px = 0.0f;
};
bool        g_atlas_ready = false;
GlyphMetric g_glyphs[95] = {};
float       g_atlas_cap_h = 18.0f;

bool seh_read_vp(void* intereff, float out_vp[16]) {
    __try {
        void* cam = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_CAMERA);
        if (!cam) return false;
        auto vt = *reinterpret_cast<void***>(cam);
        using GetVp_t = float*(__fastcall*)(void*);
        float* vp = reinterpret_cast<GetVp_t>(vt[0x90 / 8])(cam);
        if (!vp) return false;
        memcpy(out_vp, vp, 64);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void push_tri(float x0, float y0, float x1, float y1, float x2, float y2, float r, float g, float b, float a) {
    if (g_verts.size() + 3 > MAX_VERTS) return;
    auto nx = [&](float x) { return (x / g_sw) * 2.0f - 1.0f; };
    auto ny = [&](float y) { return 1.0f - (y / g_sh) * 2.0f; };
    g_verts.push_back({nx(x0), ny(y0), kSolidU, kSolidV, r, g, b, a});
    g_verts.push_back({nx(x1), ny(y1), kSolidU, kSolidV, r, g, b, a});
    g_verts.push_back({nx(x2), ny(y2), kSolidU, kSolidV, r, g, b, a});
}

void push_tex_quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1,
                   float r, float g, float b, float a) {
    if (g_verts.size() + 6 > MAX_VERTS) return;
    auto nx = [&](float px) { return (px / g_sw) * 2.0f - 1.0f; };
    auto ny = [&](float py) { return 1.0f - (py / g_sh) * 2.0f; };
    float x0 = nx(x), y0 = ny(y), x1 = nx(x + w), y1 = ny(y + h);
    g_verts.push_back({x0, y0, u0, v0, r, g, b, a});
    g_verts.push_back({x1, y0, u1, v0, r, g, b, a});
    g_verts.push_back({x1, y1, u1, v1, r, g, b, a});
    g_verts.push_back({x0, y0, u0, v0, r, g, b, a});
    g_verts.push_back({x1, y1, u1, v1, r, g, b, a});
    g_verts.push_back({x0, y1, u0, v1, r, g, b, a});
}

void push_rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    push_tri(x, y, x + w, y, x + w, y + h, r, g, b, a);
    push_tri(x, y, x + w, y + h, x, y + h, r, g, b, a);
}

void push_border(float x, float y, float w, float h, float t, float r, float g, float b, float a) {
    push_rect(x, y, w, t, r, g, b, a);
    push_rect(x, y + h - t, w, t, r, g, b, a);
    push_rect(x, y, t, h, r, g, b, a);
    push_rect(x + w - t, y, t, h, r, g, b, a);
}

void push_line(float x0, float y0, float x1, float y1, float t, float r, float g, float b, float a) {
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.5f) return;
    float px = -dy / len * (t * 0.5f), py = dx / len * (t * 0.5f);
    push_tri(x0 - px, y0 - py, x1 - px, y1 - py, x1 + px, y1 + py, r, g, b, a);
    push_tri(x0 - px, y0 - py, x1 + px, y1 + py, x0 + px, y0 + py, r, g, b, a);
}

void push_ring(float cx, float cy, float rad, float t, int segs, float r, float g, float b, float a) {
    if (segs < 6) segs = 6;
    constexpr float kTwoPi = 6.2831853f;
    for (int i = 0; i < segs; ++i) {
        float a0 = (static_cast<float>(i) / segs) * kTwoPi;
        float a1 = (static_cast<float>(i + 1) / segs) * kTwoPi;
        push_line(cx + cosf(a0) * rad, cy + sinf(a0) * rad,
                  cx + cosf(a1) * rad, cy + sinf(a1) * rad, t, r, g, b, a);
    }
}

float measure_text_width(const char* txt, float sc) {
    if (!txt) return 0.0f;
    if (!g_atlas_ready) return static_cast<float>(strlen(txt)) * 6.0f * sc;
    float scale = (11.5f * sc) / g_atlas_cap_h;
    float w = 0.0f;
    for (const char* p = txt; *p; ++p) {
        int idx = static_cast<unsigned char>(*p) - 32;
        if (idx >= 0 && idx < 95) w += g_glyphs[idx].adv_px * scale;
        else                      w += 6.0f * sc;
    }
    return w;
}

void push_text(float x, float y, float sc, const char* txt, float r, float g, float b, float a) {
    if (!txt) return;
    if (!g_atlas_ready) {
        float cx = x;
        for (const char* p = txt; *p; ++p) {
            int ch = static_cast<unsigned char>(*p);
            if (ch >= 32 && ch <= 126) {
                const uint8_t* col = FONT5X7[ch - 32];
                for (int c = 0; c < 5; ++c) {
                    uint8_t bits = col[c];
                    for (int row = 0; row < 7; ++row) {
                        if (bits & (1u << row)) {
                            push_rect(cx + c * sc, y + row * sc, sc, sc, r, g, b, a);
                        }
                    }
                }
            }
            cx += 6.0f * sc;
        }
        return;
    }

    float scale = (11.5f * sc) / g_atlas_cap_h;
    float cx = x;
    float cy = y - 2.0f * sc;
    for (const char* p = txt; *p; ++p) {
        int idx = static_cast<unsigned char>(*p) - 32;
        if (idx >= 0 && idx < 95) {
            const GlyphMetric& gm = g_glyphs[idx];
            if (idx > 0 && gm.w_px > 0.0f && gm.h_px > 0.0f) {
                float gw = gm.w_px * scale;
                float gh = gm.h_px * scale;
                push_tex_quad(cx + 1.0f, cy + 1.0f, gw, gh, gm.u0, gm.v0, gm.u1, gm.v1,
                              0.0f, 0.0f, 0.0f, 0.70f * a);
                push_tex_quad(cx, cy, gw, gh, gm.u0, gm.v0, gm.u1, gm.v1,
                              r, g, b, a);
            }
            cx += gm.adv_px * scale;
        } else {
            cx += 6.0f * sc;
        }
    }
}

void push_text_centered(float x, float y, float w, float h, float sc, const char* txt, float r, float g, float b, float a) {
    float tw = measure_text_width(txt, sc);
    float th = g_atlas_ready ? (10.5f * sc) : (7.0f * sc);
    push_text(x + (w - tw) * 0.5f, y + (h - th) * 0.5f, sc, txt, r, g, b, a);
}

void push_pill_tag(float cx, float cy, float sc, const char* txt, float ar, float ag, float ab, float a) {
    if (!txt) return;
    float tw = measure_text_width(txt, sc);
    float th = g_atlas_ready ? (10.5f * sc) : (7.0f * sc);
    float pw = tw + 14.0f, ph = th + 8.0f;
    float px = cx - pw * 0.5f, py = cy - ph * 0.5f;
    push_rect(px + 2.0f, py + 2.0f, pw, ph, 0.0f, 0.0f, 0.0f, 0.45f * a);
    push_rect(px, py, pw, ph, 0.06f, 0.08f, 0.07f, 0.88f * a);
    push_rect(px, py, pw, 2.0f, ar, ag, ab, a);
    push_border(px, py, pw, ph, 1.0f, ar, ag, ab, 0.65f * a);
    push_text(px + 7.0f, py + 4.0f, sc, txt, 0.96f, 0.97f, 0.92f, a);
}

bool project_world(float wx, float wy, float wz, float* out_sx, float* out_sy) {
    if (!g_frame_has_cam || !out_sx || !out_sy) return false;
    const float* m = g_frame_vp;
    float cx = wx * m[0] + wy * m[4] + wz * m[8]  + m[12];
    float cy = wx * m[1] + wy * m[5] + wz * m[9]  + m[13];
    float cw = wx * m[3] + wy * m[7] + wz * m[11] + m[15];
    if (cw <= 0.1f) return false;
    *out_sx = (cx / cw * 0.5f + 0.5f) * g_sw;
    *out_sy = (0.5f - cy / cw * 0.5f) * g_sh;
    return true;
}

bool dummy_ui_button(float, float, float, float, const char*, float, float, float, float, bool, bool, float) { return false; }
void dummy_toast(const char*) {}
void dummy_close() {}

void release_d3d() {
    g_atlas_ready = false;
    if (g_font_samp) { g_font_samp->Release(); g_font_samp = nullptr; }
    if (g_font_srv)  { g_font_srv->Release();  g_font_srv  = nullptr; }
    if (g_font_tex)  { g_font_tex->Release();  g_font_tex  = nullptr; }
    if (g_ds)  { g_ds->Release();  g_ds  = nullptr; }
    if (g_rs)  { g_rs->Release();  g_rs  = nullptr; }
    if (g_bs)  { g_bs->Release();  g_bs  = nullptr; }
    if (g_vb)  { g_vb->Release();  g_vb  = nullptr; }
    if (g_il)  { g_il->Release();  g_il  = nullptr; }
    if (g_ps)  { g_ps->Release();  g_ps  = nullptr; }
    if (g_vs)  { g_vs->Release();  g_vs  = nullptr; }
    if (g_ctx) { g_ctx->Release(); g_ctx = nullptr; }
    if (g_dev) { g_dev->Release(); g_dev = nullptr; }
}

void build_font_atlas() {
    g_atlas_ready = false;
    if (!g_dev) return;

    HDC hdc = CreateCompatibleDC(nullptr);
    if (!hdc) return;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = kAtlasW;
    bmi.bmiHeader.biHeight      = -kAtlasH;
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    uint8_t* dib_bits = nullptr;
    HBITMAP hbm = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, reinterpret_cast<void**>(&dib_bits), nullptr, 0);
    if (!hbm || !dib_bits) {
        if (hbm) DeleteObject(hbm);
        DeleteDC(hdc);
        return;
    }
    memset(dib_bits, 0, static_cast<size_t>(kAtlasW) * kAtlasH * 4);
    HGDIOBJ old_bm = SelectObject(hdc, hbm);

    HFONT hfont = CreateFontW(-22, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                              ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Bahnschrift");
    if (!hfont) {
        hfont = CreateFontW(-22, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                            ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    }
    if (!hfont) {
        SelectObject(hdc, old_bm);
        DeleteObject(hbm);
        DeleteDC(hdc);
        return;
    }

    HGDIOBJ old_font = SelectObject(hdc, hfont);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));

    TEXTMETRICA tm{};
    GetTextMetricsA(hdc, &tm);
    g_atlas_cap_h = static_cast<float>((std::max)(12L, tm.tmAscent));

    constexpr int kCellW = 32;
    constexpr int kCellH = 38;
    constexpr int kCols  = 16;
    constexpr int kStartY = 16;

    for (int i = 0; i < 95; ++i) {
        char ch = static_cast<char>(32 + i);
        SIZE sz{};
        GetTextExtentPoint32A(hdc, &ch, 1, &sz);
        int col = i % kCols;
        int row = i / kCols;
        int px  = col * kCellW + 2;
        int py  = kStartY + row * kCellH + 2;
        TextOutA(hdc, px, py, &ch, 1);

        float gw = static_cast<float>((std::min)(kCellW - 4, static_cast<int>(sz.cx) + 2));
        float gh = static_cast<float>((std::min)(kCellH - 4, static_cast<int>(sz.cy) + 2));
        g_glyphs[i].u0     = static_cast<float>(px) / static_cast<float>(kAtlasW);
        g_glyphs[i].v0     = static_cast<float>(py) / static_cast<float>(kAtlasH);
        g_glyphs[i].u1     = static_cast<float>(px + gw) / static_cast<float>(kAtlasW);
        g_glyphs[i].v1     = static_cast<float>(py + gh) / static_cast<float>(kAtlasH);
        g_glyphs[i].w_px   = gw;
        g_glyphs[i].h_px   = gh;
        g_glyphs[i].adv_px = static_cast<float>(sz.cx);
    }
    GdiFlush();

    std::vector<uint32_t> rgba(static_cast<size_t>(kAtlasW) * kAtlasH, 0);
    for (int y = 0; y < kAtlasH; ++y) {
        for (int x = 0; x < kAtlasW; ++x) {
            size_t idx = static_cast<size_t>(y) * kAtlasW + x;
            if (x < 4 && y < 4) {
                rgba[idx] = 0xFFFFFFFFu;
            } else {
                uint8_t r = dib_bits[idx * 4 + 2];
                float lum = powf(static_cast<float>(r) / 255.0f, 0.85f);
                uint8_t a = static_cast<uint8_t>((std::min)(255.0f, lum * 255.0f + 0.5f));
                rgba[idx] = (static_cast<uint32_t>(a) << 24) | 0x00FFFFFFu;
            }
        }
    }

    SelectObject(hdc, old_font);
    DeleteObject(hfont);
    SelectObject(hdc, old_bm);
    DeleteObject(hbm);
    DeleteDC(hdc);

    D3D11_TEXTURE2D_DESC td{};
    td.Width            = kAtlasW;
    td.Height           = kAtlasH;
    td.MipLevels        = 1;
    td.ArraySize        = 1;
    td.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage            = D3D11_USAGE_IMMUTABLE;
    td.BindFlags        = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA init{};
    init.pSysMem     = rgba.data();
    init.SysMemPitch = kAtlasW * 4;

    if (SUCCEEDED(g_dev->CreateTexture2D(&td, &init, &g_font_tex)) && g_font_tex) {
        if (SUCCEEDED(g_dev->CreateShaderResourceView(g_font_tex, nullptr, &g_font_srv)) && g_font_srv) {
            D3D11_SAMPLER_DESC sd{};
            sd.Filter         = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
            sd.AddressU       = D3D11_TEXTURE_ADDRESS_CLAMP;
            sd.AddressV       = D3D11_TEXTURE_ADDRESS_CLAMP;
            sd.AddressW       = D3D11_TEXTURE_ADDRESS_CLAMP;
            sd.MaxLOD         = D3D11_FLOAT32_MAX;
            if (SUCCEEDED(g_dev->CreateSamplerState(&sd, &g_font_samp)) && g_font_samp) {
                g_atlas_ready = true;
            }
        }
    }
}

bool ensure_d3d(IDXGISwapChain* sc) {
    ID3D11Device* cur_dev = nullptr;
    if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&cur_dev))) || !cur_dev) {
        return false;
    }
    if (g_dev == cur_dev && g_vs && g_ps && g_il && g_vb && g_bs && g_rs && g_ds) {
        cur_dev->Release();
        return true;
    }
    release_d3d();
    g_dev = cur_dev;
    g_dev->GetImmediateContext(&g_ctx);
    ID3DBlob* vsb = nullptr; ID3DBlob* psb = nullptr;
    if (FAILED(D3DCompile(g_hlsl, strlen(g_hlsl), nullptr, nullptr, nullptr, "VSMain", "vs_4_0", 0, 0, &vsb, nullptr))) {
        release_d3d();
        return false;
    }
    if (FAILED(D3DCompile(g_hlsl, strlen(g_hlsl), nullptr, nullptr, nullptr, "PSMain", "ps_4_0", 0, 0, &psb, nullptr))) {
        vsb->Release();
        release_d3d();
        return false;
    }
    g_dev->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, &g_vs);
    g_dev->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, &g_ps);
    D3D11_INPUT_ELEMENT_DESC ied[3] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0,  8, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0}
    };
    g_dev->CreateInputLayout(ied, 3, vsb->GetBufferPointer(), vsb->GetBufferSize(), &g_il);
    vsb->Release(); psb->Release();
    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = sizeof(Vertex2D) * MAX_VERTS;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    g_dev->CreateBuffer(&bd, nullptr, &g_vb);
    D3D11_BLEND_DESC bld{};
    bld.RenderTarget[0].BlendEnable = TRUE;
    bld.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bld.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bld.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bld.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bld.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    bld.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    g_dev->CreateBlendState(&bld, &g_bs);
    D3D11_RASTERIZER_DESC rsd{};
    rsd.FillMode = D3D11_FILL_SOLID;
    rsd.CullMode = D3D11_CULL_NONE;
    g_dev->CreateRasterizerState(&rsd, &g_rs);
    D3D11_DEPTH_STENCIL_DESC dsd{};
    dsd.DepthEnable = FALSE;
    g_dev->CreateDepthStencilState(&dsd, &g_ds);
    build_font_atlas();
    g_verts.reserve(4096);
    if (!(g_vs && g_ps && g_il && g_vb && g_bs && g_rs && g_ds)) {
        release_d3d();
        return false;
    }
    return true;
}

void __fastcall Detour_PrePresent(void* rend) {
    auto orig = reinterpret_cast<RenderPrePresent_t>(g_hk_pre_present.trampoline);
    if (rend) {
        auto* sc = *reinterpret_cast<IDXGISwapChain**>(reinterpret_cast<uintptr_t>(rend) + 0x50);
        if (sc) {
            DXGI_SWAP_CHAIN_DESC desc{};
            if (SUCCEEDED(sc->GetDesc(&desc)) && ensure_d3d(sc)) {
                g_sw = static_cast<float>(desc.BufferDesc.Width ? desc.BufferDesc.Width : 1280);
                g_sh = static_cast<float>(desc.BufferDesc.Height ? desc.BufferDesc.Height : 720);
                {
                    std::lock_guard<std::mutex> lk(g_cam_mtx);
                    g_frame_has_cam = g_has_cam;
                    if (g_has_cam) memcpy(g_frame_vp, g_view_proj, sizeof(g_frame_vp));
                }
                g_verts.clear();
                GtmfOverlayDrawV1 d{
                    &push_rect, &push_border, &push_line, &push_tri, &push_ring,
                    &push_text, &push_text_centered, &push_pill_tag, &project_world,
                    &dummy_ui_button, &dummy_toast, &dummy_close, g_sw, g_sh
                };
                render_trench_world_overlay(&d, true);
                if (!g_verts.empty()) {
                    ID3D11Texture2D* bb = nullptr;
                    ID3D11RenderTargetView* rtv = nullptr;
                    if (SUCCEEDED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&bb))) && bb) {
                        if (SUCCEEDED(g_dev->CreateRenderTargetView(bb, nullptr, &rtv)) && rtv) {
                            D3D11_MAPPED_SUBRESOURCE ms{};
                            if (SUCCEEDED(g_ctx->Map(g_vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
                                memcpy(ms.pData, g_verts.data(), g_verts.size() * sizeof(Vertex2D));
                                g_ctx->Unmap(g_vb, 0);
                                ID3D11RenderTargetView* prtv = nullptr; ID3D11DepthStencilView* pdsv = nullptr;
                                g_ctx->OMGetRenderTargets(1, &prtv, &pdsv);
                                D3D11_VIEWPORT pvp{}; UINT nvp = 1; g_ctx->RSGetViewports(&nvp, &pvp);
                                ID3D11BlendState* pbs = nullptr; FLOAT pbf[4] = {}; UINT psm = 0; g_ctx->OMGetBlendState(&pbs, pbf, &psm);
                                ID3D11DepthStencilState* pds = nullptr; UINT psr = 0; g_ctx->OMGetDepthStencilState(&pds, &psr);
                                ID3D11RasterizerState* prs = nullptr; g_ctx->RSGetState(&prs);
                                ID3D11VertexShader* pvs = nullptr; ID3D11PixelShader* pps = nullptr; ID3D11InputLayout* pil = nullptr;
                                ID3D11ShaderResourceView* psrv = nullptr; ID3D11SamplerState* psamp = nullptr;
                                D3D11_PRIMITIVE_TOPOLOGY ptop = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
                                g_ctx->VSGetShader(&pvs, nullptr, nullptr); g_ctx->PSGetShader(&pps, nullptr, nullptr);
                                g_ctx->PSGetShaderResources(0, 1, &psrv); g_ctx->PSGetSamplers(0, 1, &psamp);
                                g_ctx->IAGetInputLayout(&pil); g_ctx->IAGetPrimitiveTopology(&ptop);

                                D3D11_VIEWPORT vp{0, 0, g_sw, g_sh, 0.0f, 1.0f};
                                g_ctx->OMSetRenderTargets(1, &rtv, nullptr);
                                g_ctx->RSSetViewports(1, &vp);
                                FLOAT bf[4] = {0, 0, 0, 0};
                                g_ctx->OMSetBlendState(g_bs, bf, 0xFFFFFFFF);
                                g_ctx->OMSetDepthStencilState(g_ds, 0);
                                g_ctx->RSSetState(g_rs);
                                g_ctx->IASetInputLayout(g_il);
                                UINT stride = sizeof(Vertex2D), offset = 0;
                                g_ctx->IASetVertexBuffers(0, 1, &g_vb, &stride, &offset);
                                g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                                g_ctx->VSSetShader(g_vs, nullptr, 0);
                                g_ctx->PSSetShader(g_ps, nullptr, 0);
                                if (g_font_srv)  g_ctx->PSSetShaderResources(0, 1, &g_font_srv);
                                if (g_font_samp) g_ctx->PSSetSamplers(0, 1, &g_font_samp);
                                g_ctx->Draw(static_cast<UINT>(g_verts.size()), 0);

                                g_ctx->OMSetRenderTargets(1, &prtv, pdsv);
                                if (nvp > 0) g_ctx->RSSetViewports(nvp, &pvp);
                                g_ctx->OMSetBlendState(pbs, pbf, psm);
                                g_ctx->OMSetDepthStencilState(pds, psr);
                                g_ctx->RSSetState(prs);
                                g_ctx->VSSetShader(pvs, nullptr, 0);
                                g_ctx->PSSetShader(pps, nullptr, 0);
                                g_ctx->PSSetShaderResources(0, 1, &psrv);
                                g_ctx->PSSetSamplers(0, 1, &psamp);
                                g_ctx->IASetInputLayout(pil);
                                g_ctx->IASetPrimitiveTopology(ptop);
                                if (psrv) psrv->Release(); if (psamp) psamp->Release();
                                if (prtv) prtv->Release(); if (pdsv) pdsv->Release();
                                if (pbs) pbs->Release(); if (pds) pds->Release(); if (prs) prs->Release();
                                if (pvs) pvs->Release(); if (pps) pps->Release(); if (pil) pil->Release();
                            }
                            rtv->Release();
                        }
                        bb->Release();
                    }
                }
            }
        }
    }
    orig(rend);
}

uint32_t __fastcall Detour_SimTickMark(void* objman, uint8_t is_begin, double sim_time) {
    uint32_t ret = g_orig_sim_tick(objman, is_begin, sim_time);
    if (!is_begin && sim_time > 0.0) {
        if (sim_time > 0.05) g_battle_started.store(true);
        if (g_last_sim_time >= 0.0 && sim_time > g_last_sim_time) {
            double d_ms = (sim_time - g_last_sim_time) * 1000.0;
            if (d_ms > 0.0 && d_ms < 2000.0) g_pending_phys_ms += static_cast<uint32_t>(d_ms + 0.5);
        }
        g_last_sim_time = sim_time;
    }
    return ret;
}

void __fastcall Detour_CtrltimerTick(void* ct, float dt, uint32_t arg3) {
    auto orig = reinterpret_cast<CtrltimerTick_t>(g_hk_ctrltimer_tick.trampoline);
    void* objman = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(ct) + 0x60);
    if (objman && !g_objman_hooked.exchange(true)) {
        hook::swap_vtable_slot(objman, OBJMAN_VT_SIM_TICK_MARK, reinterpret_cast<void*>(&Detour_SimTickMark),
                               reinterpret_cast<void**>(&g_orig_sim_tick), false);
    }
    orig(ct, dt, arg3);
    if (g_intereff) {
        trench::drain_local_sp_events(g_intereff);
        if (g_pending_phys_ms > 0) {
            uint32_t ms = g_pending_phys_ms;
            g_pending_phys_ms = 0;
            trench::tick_sim(g_intereff, ms);
        }
    }
}

void __fastcall Detour_InterfUpdate(void* intereff, float dt) {
    g_intereff = intereff;
    float vp[16] = {};
    if (seh_read_vp(intereff, vp)) {
        std::lock_guard<std::mutex> lk(g_cam_mtx);
        memcpy(g_view_proj, vp, sizeof(vp));
        g_has_cam = true;
    }
    HWND fg = GetForegroundWindow();
    DWORD fg_pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &fg_pid);
    bool focused = (fg_pid == GetCurrentProcessId());
    cb_frame_update(intereff, g_battle_started.load(), false, false, focused);
    reinterpret_cast<InterfUpdate_t>(g_hk_interf_update.trampoline)(intereff, dt);
}

void install_standalone(HMODULE h_interf, HMODULE h_game, HMODULE h_main, HMODULE h_rend) {
    if (!h_interf || !h_game || !h_main || !h_rend) return;
    trench::set_module_bases(reinterpret_cast<uintptr_t>(h_game));
    trench::reset_battle_state();
    static const uint8_t kExpectedInterfUpdate[18] = {0x48,0x8B,0xC4, 0x48,0x89,0x58,0x10, 0x55,0x56,0x57,
                                                      0x41,0x54, 0x41,0x55, 0x41,0x56, 0x41,0x57};
    static const uint8_t kExpectedCtrltimerTick[16] = {0x48,0x8B,0xC4, 0x44,0x89,0x40,0x18,
                                                       0xF3,0x0F,0x11,0x48,0x10, 0x48,0x89,0x48,0x08};
    bool ok1 = hook::install_inline_or_chain(
        g_hk_interf_update,
        reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(h_interf) + RVA_INTERF_FRAME_UPDATE),
        reinterpret_cast<void*>(&Detour_InterfUpdate), 18,
        kExpectedInterfUpdate, sizeof(kExpectedInterfUpdate));
    bool ok2 = hook::install_inline_or_chain(
        g_hk_ctrltimer_tick,
        reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(h_main) + RVA_MAIN_CTRLTIMER_TICK),
        reinterpret_cast<void*>(&Detour_CtrltimerTick), 16,
        kExpectedCtrltimerTick, sizeof(kExpectedCtrltimerTick));
    auto* pre_present_target = reinterpret_cast<uint8_t*>(h_rend) + RVA_BASIC_RENDER_PRESENT;
    static const uint8_t kExpectedPrePresent[11] = {0x48,0x8B,0xC4, 0x57, 0x48,0x81,0xEC,0x90,0x03,0x00,0x00};
    bool ok3 = hook::install_inline_or_chain(
        g_hk_pre_present, pre_present_target,
        reinterpret_cast<void*>(&Detour_PrePresent), 18,
        kExpectedPrePresent, sizeof(kExpectedPrePresent));
    if (!ok3) {
        LOG_WARN("Standalone D3D11 overlay skipped: basic_render+0x868A0 prologue mismatch");
    }
    g_standalone_hooks.store(ok1 || ok2 || ok3);
    LOG_INFO("gtmf-trench-dig installed in STANDALONE SP mode (interf=%d chained=%d, ct=%d chained=%d, present=%d chained=%d)",
             ok1 ? 1 : 0, g_hk_interf_update.chained ? 1 : 0,
             ok2 ? 1 : 0, g_hk_ctrltimer_tick.chained ? 1 : 0,
             ok3 ? 1 : 0, g_hk_pre_present.chained ? 1 : 0);
}

void remove_standalone() {
    if (!g_standalone_hooks.exchange(false)) return;
    hook::remove_inline(g_hk_pre_present);
    hook::remove_inline(g_hk_ctrltimer_tick);
    hook::remove_inline(g_hk_interf_update);
    release_d3d();
}

} // namespace sp

bool try_attach_coop() {
    HMODULE h_di = GetModuleHandleA("dinput8.dll");
    if (!h_di) return false;
    auto get_api = reinterpret_cast<GtmfCoopGetPluginApiFn>(GetProcAddress(h_di, "gtmf_coop_get_plugin_api"));
    if (!get_api) return false;
    const GtmfCoopHostApiV1* api = get_api();
    if (!api || api->abi_version != GTMF_PLUGIN_ABI_V1 || !api->register_plugin) return false;

    g_coop_api = api;
    trench::set_coop_bridge(api->is_lockstep_active, api->emit_lockstep_event);
    GtmfPluginCallbacksV1 cb{};
    cb.abi_version             = GTMF_PLUGIN_ABI_V1;
    cb.event_magic             = trench::TRENCH_EVENT_MAGIC;
    cb.name                    = "Trench Digging";
    cb.on_battle_init          = &cb_battle_init;
    cb.on_frame_update         = &cb_frame_update;
    cb.on_sim_tick             = &cb_sim_tick;
    cb.on_committed_event      = &cb_committed_event;
    cb.on_render_world_overlay = &render_trench_world_overlay;
    cb.on_render_battle_tab    = nullptr;
    if (api->register_plugin(&cb)) {
        g_attached_coop.store(true);
        LOG_INFO("gtmf-trench-dig attached to gtmf-coop Host ABI v1 (silent lockstep sync active)");
        return true;
    }
    return false;
}

DWORD WINAPI init_thread(LPVOID) {
    gtmf::log::init("trench", 0);
    LOG_INFO("gtmf-trench-dig loaded (PID=%lu)", GetCurrentProcessId());
    load_trench_config();

    // Wait for game codelibs to load (up to 15s)
    HMODULE h_interf = nullptr, h_game = nullptr, h_main = nullptr, h_rend = nullptr;
    for (int i = 0; i < 300; ++i) {
        if (try_attach_coop()) return 0; // Attached cleanly to gtmf-coop!
        h_interf = GetModuleHandleA("adv_interf.codelib");
        h_game   = GetModuleHandleA("adv_game.codelib");
        h_main   = GetModuleHandleA("base_main.codelib");
        h_rend   = GetModuleHandleA("basic_render.codelib");
        if (h_interf && h_game && h_main && h_rend) {
            // Brief grace wait so dinput8.dll (if present) finishes loading before falling back to standalone
            for (int w = 0; w < 10; ++w) {
                if (try_attach_coop()) return 0;
                Sleep(30);
            }
            // Fixed RVAs: patching any other build overwrites unrelated code and crashes the game.
            if (const auto gb = game_build::check_loaded(); !gb.ok) {
                LOG_ERROR("gtmf-trench-dig DISABLED: this game build is not supported (%s stamp %08X, need %s). "
                          "No hooks installed; the game runs without this mod.",
                          gb.module, gb.found, game_build::kSupportedBuild);
                return 0;
            }
            sp::install_standalone(h_interf, h_game, h_main, h_rend);
            return 0;
        }
        Sleep(50);
    }
    return 0;
}

} // namespace

void start() {
    HANDLE ht = CreateThread(nullptr, 0, &init_thread, nullptr, 0, nullptr);
    if (ht) CloseHandle(ht);
}

void stop() {
    sp::remove_standalone();
    gtmf::log::shutdown();
}

} // namespace gtmf::trench_runtime
