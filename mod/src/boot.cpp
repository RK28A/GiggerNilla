#include "frame.h"
#include "il2cpp.h"
#include "log.h"
#include "mod.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>
#endif

namespace {

#ifdef _WIN32
constexpr int kSettleMs = 500;
void pauseMs(int ms) { Sleep(ms); }
void* findRuntime() { return GetModuleHandleA("GameAssembly.dll"); }
#else
constexpr int kSettleMs = 3000;
void pauseMs(int ms) { usleep(ms * 1000); }
void* findRuntime() { return dlopen("libil2cpp.so", RTLD_NOW | RTLD_NOLOAD); }
#endif

void boot() {
    LOGI("charge");
    void* handle = nullptr;
    while (!(handle = findRuntime())) pauseMs(100);
    if (!il2::load(handle)) return;
    while (!il2::vmReady()) pauseMs(200);
    pauseMs(kSettleMs);
    void* thread = il2::attach();
    int hooks = frame::install(mod::tick);
    il2::detach(thread);
    if (hooks == 0) LOGE("aucun point d'accroche par frame trouve");
}

}

#ifdef _WIN32

namespace {

DWORD WINAPI worker(LPVOID) {
    boot();
    return 0;
}

}

extern "C" BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        if (HANDLE thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr)) CloseHandle(thread);
    }
    return TRUE;
}

#else

extern "C" __attribute__((visibility("default"))) int gnm_anchor = 1;

namespace {

void* worker(void*) {
    boot();
    return nullptr;
}

__attribute__((constructor)) void start() {
    pthread_t thread;
    if (pthread_create(&thread, nullptr, worker, nullptr) == 0) pthread_detach(thread);
}

}

#endif
