#include "il2cpp.h"

#include <cstring>

#include "log.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace {

void* (*domain_get)();
const void** (*domain_get_assemblies)(const void*, size_t*);
const void* (*assembly_get_image)(const void*);
Il2CppClass* (*class_from_name)(const void*, const char*, const char*);
Il2CppClass* (*class_get_parent)(Il2CppClass*);
const char* (*class_get_name)(Il2CppClass*);
const MethodInfo* (*class_get_methods)(Il2CppClass*, void**);
const char* (*method_get_name)(const MethodInfo*);
uint32_t (*method_get_param_count)(const MethodInfo*);
const Il2CppType* (*method_get_param)(const MethodInfo*, uint32_t);
bool (*method_is_generic)(const MethodInfo*);
char* (*type_get_name)(const Il2CppType*);
FieldInfo* (*class_get_field_from_name)(Il2CppClass*, const char*);
void (*field_static_get_value)(FieldInfo*, void*);
void (*runtime_class_init)(Il2CppClass*);
void* (*string_new)(const char*);
void* (*object_new)(Il2CppClass*);
const Il2CppType* (*class_get_type)(Il2CppClass*);
void* (*type_get_object)(const Il2CppType*);
void* (*runtime_invoke)(const MethodInfo*, void*, void**, void**);
void* (*object_unbox)(void*);
uintptr_t (*gchandle_new)(void*, bool);
void* (*gchandle_get_target)(uintptr_t);
void (*gchandle_free)(uintptr_t);
void* (*thread_attach)(void*);
void (*thread_detach)(void*);
bool (*is_vm_thread)(void*);
void (*mem_free)(void*);

template <typename T>
bool bind(void* handle, const char* symbol, T& out) {
#ifdef _WIN32
    out = reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(handle), symbol)));
#else
    out = reinterpret_cast<T>(dlsym(handle, symbol));
#endif
    if (!out) LOGE("symbole il2cpp manquant: %s", symbol);
    return out != nullptr;
}

bool paramsMatch(const MethodInfo* m, std::initializer_list<const char*> params) {
    if (method_get_param_count(m) != params.size()) return false;
    uint32_t i = 0;
    for (const char* want : params) {
        char* got = type_get_name(method_get_param(m, i++));
        bool ok = got && strstr(got, want);
        if (got) mem_free(got);
        if (!ok) return false;
    }
    return true;
}

}

bool il2::load(void* h) {
    bool ok = true;
    ok &= bind(h, "il2cpp_domain_get", domain_get);
    ok &= bind(h, "il2cpp_domain_get_assemblies", domain_get_assemblies);
    ok &= bind(h, "il2cpp_assembly_get_image", assembly_get_image);
    ok &= bind(h, "il2cpp_class_from_name", class_from_name);
    ok &= bind(h, "il2cpp_class_get_parent", class_get_parent);
    ok &= bind(h, "il2cpp_class_get_name", class_get_name);
    ok &= bind(h, "il2cpp_class_get_methods", class_get_methods);
    ok &= bind(h, "il2cpp_method_get_name", method_get_name);
    ok &= bind(h, "il2cpp_method_get_param_count", method_get_param_count);
    ok &= bind(h, "il2cpp_method_get_param", method_get_param);
    ok &= bind(h, "il2cpp_method_is_generic", method_is_generic);
    ok &= bind(h, "il2cpp_type_get_name", type_get_name);
    ok &= bind(h, "il2cpp_class_get_field_from_name", class_get_field_from_name);
    ok &= bind(h, "il2cpp_field_static_get_value", field_static_get_value);
    ok &= bind(h, "il2cpp_runtime_class_init", runtime_class_init);
    ok &= bind(h, "il2cpp_string_new", string_new);
    ok &= bind(h, "il2cpp_object_new", object_new);
    ok &= bind(h, "il2cpp_class_get_type", class_get_type);
    ok &= bind(h, "il2cpp_type_get_object", type_get_object);
    ok &= bind(h, "il2cpp_runtime_invoke", runtime_invoke);
    ok &= bind(h, "il2cpp_object_unbox", object_unbox);
    ok &= bind(h, "il2cpp_gchandle_new", gchandle_new);
    ok &= bind(h, "il2cpp_gchandle_get_target", gchandle_get_target);
    ok &= bind(h, "il2cpp_gchandle_free", gchandle_free);
    ok &= bind(h, "il2cpp_thread_attach", thread_attach);
    ok &= bind(h, "il2cpp_thread_detach", thread_detach);
    ok &= bind(h, "il2cpp_is_vm_thread", is_vm_thread);
    ok &= bind(h, "il2cpp_free", mem_free);
    return ok;
}

bool il2::vmReady() {
    if (!is_vm_thread(nullptr)) return false;
    size_t count = 0;
    domain_get_assemblies(domain_get(), &count);
    return count > 0;
}

void* il2::attach() { return thread_attach(domain_get()); }

void il2::detach(void* thread) { thread_detach(thread); }

Il2CppClass* il2::klass(const char* ns, const char* name) {
    size_t count = 0;
    const void** list = domain_get_assemblies(domain_get(), &count);
    for (size_t i = 0; i < count; i++) {
        if (Il2CppClass* k = class_from_name(assembly_get_image(list[i]), ns, name)) return k;
    }
    return nullptr;
}

Il2CppClass* il2::parent(Il2CppClass* k) { return class_get_parent(k); }

const char* il2::name(Il2CppClass* k) { return class_get_name(k); }

bool il2::isInstance(void* obj, Il2CppClass* k) {
    if (!obj || !k) return false;
    for (Il2CppClass* c = *static_cast<Il2CppClass**>(obj); c; c = class_get_parent(c)) {
        if (c == k) return true;
    }
    return false;
}

const MethodInfo* il2::method(Il2CppClass* k, const char* name, int argc) {
    for (Il2CppClass* c = k; c; c = class_get_parent(c)) {
        void* it = nullptr;
        while (const MethodInfo* m = class_get_methods(c, &it)) {
            if (strcmp(method_get_name(m), name) != 0) continue;
            if (method_is_generic(m) || !m->methodPointer) continue;
            if (static_cast<int>(method_get_param_count(m)) == argc) return m;
        }
    }
    return nullptr;
}

const MethodInfo* il2::method(Il2CppClass* k, const char* name, std::initializer_list<const char*> params) {
    for (Il2CppClass* c = k; c; c = class_get_parent(c)) {
        void* it = nullptr;
        while (const MethodInfo* m = class_get_methods(c, &it)) {
            if (strcmp(method_get_name(m), name) != 0) continue;
            if (method_is_generic(m) || !m->methodPointer) continue;
            if (paramsMatch(m, params)) return m;
        }
    }
    return nullptr;
}

const MethodInfo* il2::anyMethod(Il2CppClass* k, const char* name) {
    void* it = nullptr;
    while (const MethodInfo* m = class_get_methods(k, &it)) {
        if (strcmp(method_get_name(m), name) == 0 && !method_is_generic(m) && m->methodPointer) return m;
    }
    return nullptr;
}

bool il2::staticField(Il2CppClass* k, const char* name, void* out) {
    FieldInfo* field = class_get_field_from_name(k, name);
    if (!field) return false;
    runtime_class_init(k);
    field_static_get_value(field, out);
    return true;
}

void* il2::newString(const char* text) { return string_new(text); }

void* il2::newObject(Il2CppClass* k) { return object_new(k); }

void* il2::typeObject(Il2CppClass* k) { return type_get_object(class_get_type(k)); }

void* il2::invoke(const MethodInfo* m, void* self, void** args) {
    void* error = nullptr;
    void* result = runtime_invoke(m, self, args, &error);
    return error ? nullptr : result;
}

void* il2::unbox(void* boxed) { return object_unbox(boxed); }

uintptr_t il2::pin(void* obj) { return gchandle_new(obj, false); }

void* il2::target(uintptr_t handle) { return gchandle_get_target(handle); }

void il2::unpin(uintptr_t handle) { gchandle_free(handle); }
