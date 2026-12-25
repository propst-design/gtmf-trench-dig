#include "hook.h"
#include "log.h"
#include <windows.h>
#include <cstring>

namespace gtmf::hook {

static void write_abs_jmp14(uint8_t* dst, void* target_addr) {
    // jmp qword ptr [rip+0] ; dq target_addr
    dst[0] = 0xFF;
    dst[1] = 0x25;
    dst[2] = 0x00;
    dst[3] = 0x00;
    dst[4] = 0x00;
    dst[5] = 0x00;
    uint64_t addr = reinterpret_cast<uint64_t>(target_addr);
    memcpy(dst + 6, &addr, 8);
}

static bool is_abs_jmp14(const uint8_t* p) {
    return p[0] == 0xFF && p[1] == 0x25 && p[2] == 0x00 && p[3] == 0x00 && p[4] == 0x00 && p[5] == 0x00;
}

bool install_inline_or_chain(InlineHook& h, void* target, void* detour, size_t stolen_len,
                             const uint8_t* expected_prologue, size_t expected_len) {
    if (h.installed) return true;
    if (!target || !detour || stolen_len < 14 || stolen_len > sizeof(h.orig_bytes)) {
        LOG_ERROR("install_inline_or_chain: invalid args target=%p detour=%p len=%zu", target, detour, stolen_len);
        return false;
    }

    auto* dst = static_cast<uint8_t*>(target);

    // Case 1: Already hooked with FF 25 00 00 00 00 <prev> by another standalone mod/plugin
    if (is_abs_jmp14(dst)) {
        void* prev = nullptr;
        memcpy(&prev, dst + 6, sizeof(prev));
        if (!prev) {
            LOG_ERROR("install_inline_or_chain: chained target=%p has null detour pointer", target);
            return false;
        }
        DWORD old_prot = 0;
        if (!VirtualProtect(dst + 6, sizeof(void*), PAGE_EXECUTE_READWRITE, &old_prot)) {
            LOG_ERROR("install_inline_or_chain: VirtualProtect (chain) failed (%lu)", GetLastError());
            return false;
        }
        uint64_t addr = reinterpret_cast<uint64_t>(detour);
        memcpy(dst + 6, &addr, sizeof(addr));
        DWORD dummy = 0;
        VirtualProtect(dst + 6, sizeof(void*), old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), dst, 14);

        h.target         = target;
        h.trampoline     = prev;
        h.stolen_len     = 14;
        h.installed      = true;
        h.chained        = true;
        h.chained_prev   = prev;
        h.chained_detour = detour;
        return true;
    }

    // Case 2: Fresh target — verify prologue if requested
    if (expected_prologue && expected_len > 0) {
        if (memcmp(dst, expected_prologue, expected_len) != 0) {
            LOG_WARN("install_inline_or_chain: prologue mismatch at %p", target);
            return false;
        }
    }

    // Allocate executable trampoline (stolen_len + 14 bytes jmp back)
    uint8_t* tramp = static_cast<uint8_t*>(
        VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!tramp) {
        LOG_ERROR("install_inline_or_chain: VirtualAlloc failed (%lu)", GetLastError());
        return false;
    }

    memcpy(h.orig_bytes, dst, stolen_len);
    memcpy(tramp, dst, stolen_len);
    write_abs_jmp14(tramp + stolen_len, dst + stolen_len);
    FlushInstructionCache(GetCurrentProcess(), tramp, 64);

    DWORD old_prot = 0;
    if (!VirtualProtect(dst, stolen_len, PAGE_EXECUTE_READWRITE, &old_prot)) {
        LOG_ERROR("install_inline_or_chain: VirtualProtect failed (%lu)", GetLastError());
        VirtualFree(tramp, 0, MEM_RELEASE);
        return false;
    }

    write_abs_jmp14(dst, detour);
    for (size_t i = 14; i < stolen_len; ++i) {
        dst[i] = 0x90; // NOP pad
    }

    DWORD dummy = 0;
    VirtualProtect(dst, stolen_len, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), dst, stolen_len);

    h.target         = target;
    h.trampoline     = tramp;
    h.stolen_len     = stolen_len;
    h.installed      = true;
    h.chained        = false;
    h.chained_prev   = nullptr;
    h.chained_detour = nullptr;
    return true;
}

bool install_inline(InlineHook& h, void* target, void* detour, size_t stolen_len) {
    return install_inline_or_chain(h, target, detour, stolen_len, nullptr, 0);
}

void remove_inline(InlineHook& h) {
    if (!h.installed || !h.target) return;
    auto* dst = static_cast<uint8_t*>(h.target);

    if (h.chained) {
        if (is_abs_jmp14(dst)) {
            void* cur = nullptr;
            memcpy(&cur, dst + 6, sizeof(cur));
            if (cur == h.chained_detour) {
                DWORD old_prot = 0;
                if (VirtualProtect(dst + 6, sizeof(void*), PAGE_EXECUTE_READWRITE, &old_prot)) {
                    uint64_t prev = reinterpret_cast<uint64_t>(h.chained_prev);
                    memcpy(dst + 6, &prev, sizeof(prev));
                    DWORD dummy = 0;
                    VirtualProtect(dst + 6, sizeof(void*), old_prot, &dummy);
                    FlushInstructionCache(GetCurrentProcess(), dst, 14);
                }
            }
        }
        h.trampoline = nullptr;
        h.chained = false;
        h.chained_prev = nullptr;
        h.chained_detour = nullptr;
        h.installed = false;
        return;
    }

    DWORD old_prot = 0;
    if (VirtualProtect(dst, h.stolen_len, PAGE_EXECUTE_READWRITE, &old_prot)) {
        memcpy(dst, h.orig_bytes, h.stolen_len);
        DWORD dummy = 0;
        VirtualProtect(dst, h.stolen_len, old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), dst, h.stolen_len);
    }
    if (h.trampoline) {
        VirtualFree(h.trampoline, 0, MEM_RELEASE);
        h.trampoline = nullptr;
    }
    h.installed = false;
}

bool swap_vtable_slot(void* obj_or_vtable, size_t byte_offset, void* detour, void** orig_out, bool is_vtable_ptr) {
    if (!obj_or_vtable || !detour) return false;
    uint8_t* vtable = is_vtable_ptr
        ? static_cast<uint8_t*>(obj_or_vtable)
        : *reinterpret_cast<uint8_t**>(obj_or_vtable);
    if (!vtable) return false;

    void** slot = reinterpret_cast<void**>(vtable + byte_offset);
    if (*slot == detour) return true;

    DWORD old_prot = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old_prot)) {
        LOG_ERROR("swap_vtable_slot: VirtualProtect failed at %p (%lu)", slot, GetLastError());
        return false;
    }
    if (orig_out && !*orig_out) {
        *orig_out = *slot;
    }
    *slot = detour;
    DWORD dummy = 0;
    VirtualProtect(slot, sizeof(void*), old_prot, &dummy);
    return true;
}

} // namespace gtmf::hook
