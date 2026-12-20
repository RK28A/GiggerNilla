#pragma once

#include "il2cpp.h"
#include "mathx.h"

namespace unity {

bool init();

void* mainCamera();
void* transformOf(void* component);
void* componentInParent(void* component, Il2CppClass* type);

void* parentOf(void* transform);
void* rootOf(void* transform);
Vec3 position(void* transform);
Quat rotation(void* transform);
void setPosition(void* transform, Vec3 value);
void setRotation(void* transform, Quat value);
void setLocalScale(void* transform, Vec3 value);
Vec3 transformPoint(void* transform, Vec3 local);

void* newGameObject(const char* name);
void* addComponent(void* gameObject, Il2CppClass* type);
void* gameObjectTransform(void* gameObject);
void setActive(void* gameObject, bool active);
void dontDestroyOnLoad(void* object);
Il2CppArray* findAll(Il2CppClass* type);

float deltaTime();
int frameCount();
bool alive(void* object);

}

struct Ref {
    uintptr_t handle = 0;

    void set(void* object) {
        reset();
        if (object) handle = il2::pin(object);
    }

    void* get() const {
        if (!handle) return nullptr;
        void* object = il2::target(handle);
        return unity::alive(object) ? object : nullptr;
    }

    void reset() {
        if (handle) il2::unpin(handle);
        handle = 0;
    }
};
