#include "frame.h"

#include <atomic>

#include "il2cpp.h"
#include "log.h"

namespace {

using Fn = void (*)(void*, void*, void*, void*, void*, void*, void*, void*);

void (*callback)();
thread_local bool inside = false;

void run() {
    if (inside || !callback) return;
    inside = true;
    try {
        callback();
    } catch (...) {
        static std::atomic<int> failures{0};
        LOGE("exception dans le tick");
        if (++failures >= 20) {
            callback = nullptr;
            LOGE("mod desactive apres trop d'erreurs");
        }
    }
    inside = false;
}

template <int N>
struct Slot {
    static inline Fn original = nullptr;

    static void entry(void* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h) {
        run();
        original(a, b, c, d, e, f, g, h);
    }
};

struct Target {
    const char* ns;
    const char* cls;
    const char* method;
};

const Target targets[] = {
    {"UnityEngine.Rendering", "RenderPipelineManager", "DoRenderLoop_Internal"},
    {"UnityEngine", "Application", "InvokeOnBeforeRender"},
    {"UnityEngine", "Canvas", "SendWillRenderCanvases"},
    {"UnityEngineInternal.Input", "NativeInputSystem", "NotifyBeforeUpdate"},
};

template <int N>
bool hook(const Target& target) {
    Il2CppClass* k = il2::klass(target.ns, target.cls);
    if (!k) return false;
    auto* m = const_cast<MethodInfo*>(il2::anyMethod(k, target.method));
    if (!m) return false;
    void* previous = m->methodPointer;
    Slot<N>::original = reinterpret_cast<Fn>(previous);
    void* replacement = reinterpret_cast<void*>(&Slot<N>::entry);
    if (m->second == previous) m->second = replacement;
    m->methodPointer = replacement;
    LOGI("tick: %s.%s", target.cls, target.method);
    return true;
}

}

int frame::install(void (*cb)()) {
    callback = cb;
    int count = 0;
    count += hook<0>(targets[0]);
    count += hook<1>(targets[1]);
    count += hook<2>(targets[2]);
    count += hook<3>(targets[3]);
    return count;
}
