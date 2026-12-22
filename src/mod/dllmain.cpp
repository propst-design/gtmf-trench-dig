#include <windows.h>

void init_winmm_proxy();
void shutdown_winmm_proxy();

namespace gtmf::trench_runtime {
void start();
void stop();
}

BOOL APIENTRY DllMain(HMODULE hMod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hMod);
        init_winmm_proxy();
        gtmf::trench_runtime::start();
    } else if (reason == DLL_PROCESS_DETACH) {
        gtmf::trench_runtime::stop();
        shutdown_winmm_proxy();
    }
    return TRUE;
}
