#include "unity.h"

#include "log.h"

namespace {

struct Api {
    const MethodInfo* cameraMain;
    const MethodInfo* cameraAll;
    const MethodInfo* componentTransform;
    const MethodInfo* componentInParent;
    const MethodInfo* parent;
    const MethodInfo* root;
    const MethodInfo* position;
    const MethodInfo* rotation;
    const MethodInfo* setPosition;
    const MethodInfo* setRotation;
    const MethodInfo* setLocalScale;
    const MethodInfo* transformPoint;
    const MethodInfo* gameObjectCtor;
    const MethodInfo* addComponent;
    const MethodInfo* gameObjectTransform;
    const MethodInfo* setActive;
    const MethodInfo* dontDestroy;
    const MethodInfo* findAll;
    const MethodInfo* deltaTime;
    const MethodInfo* frameCount;
    Il2CppClass* gameObject;
} api;

bool ready = false;

const MethodInfo* need(bool& ok, Il2CppClass* k, const char* cls, const char* name, std::initializer_list<const char*> params) {
    const MethodInfo* m = k ? il2::method(k, name, params) : nullptr;
    if (!m) {
        LOGE("methode introuvable: %s.%s", cls, name);
        ok = false;
    }
    return m;
}

}

bool unity::init() {
    if (ready) return true;
    Il2CppClass* camera = il2::klass("UnityEngine", "Camera");
    Il2CppClass* component = il2::klass("UnityEngine", "Component");
    Il2CppClass* transform = il2::klass("UnityEngine", "Transform");
    Il2CppClass* gameObject = il2::klass("UnityEngine", "GameObject");
    Il2CppClass* object = il2::klass("UnityEngine", "Object");
    Il2CppClass* resources = il2::klass("UnityEngine", "Resources");
    Il2CppClass* time = il2::klass("UnityEngine", "Time");

    bool ok = true;
    api.gameObject = gameObject;
    api.cameraMain = need(ok, camera, "Camera", "get_main", {});
    api.cameraAll = camera ? il2::method(camera, "get_allCameras", 0) : nullptr;
    api.componentTransform = need(ok, component, "Component", "get_transform", {});
    api.componentInParent = need(ok, component, "Component", "GetComponentInParent", {"System.Type"});
    api.parent = need(ok, transform, "Transform", "get_parent", {});
    api.root = need(ok, transform, "Transform", "get_root", {});
    api.position = need(ok, transform, "Transform", "get_position", {});
    api.rotation = need(ok, transform, "Transform", "get_rotation", {});
    api.setPosition = need(ok, transform, "Transform", "set_position", {"UnityEngine.Vector3"});
    api.setRotation = need(ok, transform, "Transform", "set_rotation", {"UnityEngine.Quaternion"});
    api.setLocalScale = need(ok, transform, "Transform", "set_localScale", {"UnityEngine.Vector3"});
    api.transformPoint = need(ok, transform, "Transform", "TransformPoint", {"UnityEngine.Vector3"});
    api.gameObjectCtor = need(ok, gameObject, "GameObject", ".ctor", {"System.String"});
    api.addComponent = need(ok, gameObject, "GameObject", "AddComponent", {"System.Type"});
    api.gameObjectTransform = need(ok, gameObject, "GameObject", "get_transform", {});
    api.setActive = need(ok, gameObject, "GameObject", "SetActive", {"System.Boolean"});
    api.dontDestroy = need(ok, object, "Object", "DontDestroyOnLoad", {"UnityEngine.Object"});
    api.findAll = need(ok, resources, "Resources", "FindObjectsOfTypeAll", {"System.Type"});
    api.deltaTime = need(ok, time, "Time", "get_deltaTime", {});
    api.frameCount = need(ok, time, "Time", "get_frameCount", {});
    ready = ok;
    return ok;
}

void* unity::mainCamera() {
    if (void* cam = il2::call<void*>(api.cameraMain)) return cam;
    if (!api.cameraAll) return nullptr;
    auto* all = il2::call<Il2CppArray*>(api.cameraAll);
    return all && all->length > 0 ? all->items[0] : nullptr;
}

void* unity::transformOf(void* component) { return il2::call<void*, void*>(api.componentTransform, component); }

void* unity::componentInParent(void* component, Il2CppClass* type) {
    return il2::call<void*, void*, void*>(api.componentInParent, component, il2::typeObject(type));
}

void* unity::parentOf(void* transform) { return il2::call<void*, void*>(api.parent, transform); }

void* unity::rootOf(void* transform) { return il2::call<void*, void*>(api.root, transform); }

Vec3 unity::position(void* transform) { return il2::call<Vec3, void*>(api.position, transform); }

Quat unity::rotation(void* transform) { return il2::call<Quat, void*>(api.rotation, transform); }

void unity::setPosition(void* transform, Vec3 value) { il2::call<void, void*, Vec3>(api.setPosition, transform, value); }

void unity::setRotation(void* transform, Quat value) { il2::call<void, void*, Quat>(api.setRotation, transform, value); }

void unity::setLocalScale(void* transform, Vec3 value) { il2::call<void, void*, Vec3>(api.setLocalScale, transform, value); }

Vec3 unity::transformPoint(void* transform, Vec3 local) {
    return il2::call<Vec3, void*, Vec3>(api.transformPoint, transform, local);
}

void* unity::newGameObject(const char* name) {
    void* go = il2::newObject(api.gameObject);
    il2::call<void, void*, void*>(api.gameObjectCtor, go, il2::newString(name));
    return go;
}

void* unity::addComponent(void* gameObject, Il2CppClass* type) {
    return il2::call<void*, void*, void*>(api.addComponent, gameObject, il2::typeObject(type));
}

void* unity::gameObjectTransform(void* gameObject) { return il2::call<void*, void*>(api.gameObjectTransform, gameObject); }

void unity::setActive(void* gameObject, bool active) { il2::call<void, void*, bool>(api.setActive, gameObject, active); }

void unity::dontDestroyOnLoad(void* object) { il2::call<void, void*>(api.dontDestroy, object); }

Il2CppArray* unity::findAll(Il2CppClass* type) { return il2::call<Il2CppArray*, void*>(api.findAll, il2::typeObject(type)); }

float unity::deltaTime() { return il2::call<float>(api.deltaTime); }

int unity::frameCount() { return il2::call<int>(api.frameCount); }

bool unity::alive(void* object) {
    return object && *reinterpret_cast<void**>(static_cast<char*>(object) + 0x10) != nullptr;
}
