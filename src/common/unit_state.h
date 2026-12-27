#pragma once
#include <cstddef>
#include <cstdint>

// Type and health checks shared by i_techn (vehicles, crewed guns) and i_soldier objects.
// Verified in adv_physic.codelib (Dec 27 2026 build), vtables +0x1D91E8 (techn) and +0x1D3A08 (soldier).
//
// vt[0xD0] / vt[0xD8] are constant TYPE checks ("is soldier" / "is vehicle"), NOT "is alive".
// vt[0x180] is the engine's effectiveness value: 0.0 when destroyed, abandoned or incapacitated.
namespace gtmf::unit_state {

constexpr size_t VT_IS_VEHICLE    = 0xD8;
constexpr size_t VT_EFFECTIVENESS = 0x180;

constexpr size_t DIVUNIT_OFF_VEHICLE = 0x40;  // vehicle/gun of the unit, null for pure infantry
constexpr size_t DIVUNIT_OFF_LEAD    = 0x3B0; // lead element: a SOLDIER for squads, the vehicle for vehicle units

inline bool is_vehicle(void* obj) {
    using Fn = uint8_t(__fastcall*)(void*);
    return reinterpret_cast<Fn>((*reinterpret_cast<void***>(obj))[VT_IS_VEHICLE / 8])(obj) != 0;
}

inline bool is_effective(void* obj) {
    using Fn = float(__fastcall*)(void*);
    return reinterpret_cast<Fn>((*reinterpret_cast<void***>(obj))[VT_EFFECTIVENESS / 8])(obj) > 0.0f;
}

// Vehicle or crewed gun of a div_unit, or null for infantry. Caller holds SEH.
inline void* unit_vehicle(const uint8_t* du) {
    if (void* v = *reinterpret_cast<void* const*>(du + DIVUNIT_OFF_VEHICLE)) return v;
    void* lead = *reinterpret_cast<void* const*>(du + DIVUNIT_OFF_LEAD);
    return (lead && is_vehicle(lead)) ? lead : nullptr;
}

} // namespace gtmf::unit_state
