#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>

#include "frame.h"
#include "il2cpp.h"
#include "log.h"
#include "mod.h"

extern "C" __attribute__((visibility("default"))) int gnm_anchor = 1;

namespace {

void* worker(void*) {
    void* handle = nullptr;
    while (!(handle = dlopen("libil2cpp.so", RTLD_NOW | RTLD_NOLOAD))) usleep(100000);
    if (!il2::load(handle)) return nullptr;
    while (!il2::vmReady()) usleep(200000);
    sleep(3);
    void* thread = il2::attach();
    int hooks = frame::install(mod::tick);
    il2::detach(thread);
    if (hooks == 0) LOGE("aucun point d'accroche par frame trouve");
    return nullptr;
}

__attribute__((constructor)) void start() {
    LOGI("charge");
    pthread_t thread;
    if (pthread_create(&thread, nullptr, worker, nullptr) == 0) pthread_detach(thread);
}

}
