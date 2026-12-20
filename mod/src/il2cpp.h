#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>

struct Il2CppClass;
struct Il2CppType;
struct FieldInfo;

struct MethodInfo {
    void* methodPointer;
    void* second;
};

struct Il2CppArray {
    void* klass;
    void* monitor;
    void* bounds;
    uintptr_t length;
    void* items[1];
};

namespace il2 {

bool load(void* handle);
bool vmReady();
void* attach();
void detach(void* thread);

Il2CppClass* klass(const char* ns, const char* name);
Il2CppClass* parent(Il2CppClass* k);
const char* name(Il2CppClass* k);
bool isInstance(void* obj, Il2CppClass* k);

const MethodInfo* method(Il2CppClass* k, const char* name, int argc);
const MethodInfo* method(Il2CppClass* k, const char* name, std::initializer_list<const char*> params);
const MethodInfo* anyMethod(Il2CppClass* k, const char* name);
bool staticField(Il2CppClass* k, const char* name, void* out);

void* newString(const char* text);
void* newObject(Il2CppClass* k);
void* typeObject(Il2CppClass* k);
void* invoke(const MethodInfo* m, void* self, void** args);
void* unbox(void* boxed);

uintptr_t pin(void* obj);
void* target(uintptr_t handle);
void unpin(uintptr_t handle);

template <typename R, typename... A>
inline R call(const MethodInfo* m, A... a) {
    return reinterpret_cast<R (*)(A..., const MethodInfo*)>(m->methodPointer)(a..., m);
}

}
