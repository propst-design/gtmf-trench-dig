#pragma once
#include <cstdint>
#include <cstddef>

namespace gtmf::hook {

struct InlineHook {
    void*    target = nullptr;
    void*    trampoline = nullptr;
    uint8_t  orig_bytes[32] = {};
    size_t   stolen_len = 0;
    bool     installed = false;
    bool     chained = false;
    void*    chained_prev = nullptr;
    void*    chained_detour = nullptr;
};

// Installs a 14-byte x64 absolute detour (FF 25 00 00 00 00 <addr64>) at `target`.
// `stolen_len` MUST be >= 14 and end on an exact instruction boundary with NO RIP-relative
// instructions inside the stolen prologue (we verified every hooked prologue via dumpbin!).
bool install_inline(InlineHook& h, void* target, void* detour, size_t stolen_len);

// Installs a 14-byte x64 absolute detour OR chains onto an existing 14-byte absolute detour
// if another standalone mod already patched `target` with `FF 25 00 00 00 00 <prev>`.
// When not chained, verifies `expected_prologue` (if non-null) before patching.
bool install_inline_or_chain(InlineHook& h, void* target, void* detour, size_t stolen_len,
                             const uint8_t* expected_prologue = nullptr, size_t expected_len = 0);

void remove_inline(InlineHook& h);

// Safe virtual table slot swapper (no instruction patching required).
bool swap_vtable_slot(void* obj_or_vtable, size_t byte_offset, void* detour, void** orig_out, bool is_vtable_ptr = false);

} // namespace gtmf::hook
