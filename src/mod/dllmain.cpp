#include <windows.h>
#include <cstring>

void init_winmm_proxy();
void shutdown_winmm_proxy();

namespace gtmf::trench_runtime {
void start();
void stop();
}

static bool g_is_game_process = false;

BOOL APIENTRY DllMain(HMODULE hMod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hMod);
        init_winmm_proxy();

        // Only activate inside starter_x64.exe so companion tools in the game root
        // (e.g., Mod Manager or Co-op bridge) never trigger trench hooks or stray logs.
        char exe[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (strstr(exe, "starter_x64") != nullptr || strstr(exe, "STARTER_X64") != nullptr) {
            g_is_game_process = true;
            gtmf::trench_runtime::start();
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        if (g_is_game_process) {
            gtmf::trench_runtime::stop();
        }
        shutdown_winmm_proxy();
    }
    return TRUE;
}
