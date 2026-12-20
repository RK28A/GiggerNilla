#include "fly.h"

#include <cstdio>

#include "il2cpp.h"
#include "log.h"
#include "menu.h"
#include "net.h"
#include "unity.h"

namespace {

constexpr float kMinSpeed = 2;
constexpr float kMaxSpeed = 40;
constexpr float kStep = 2;

bool enabled = false;
float speed = 8;
int resolved = 0;
Il2CppClass* bodyClass;
const MethodInfo* getGravity;
const MethodInfo* setGravity;
const MethodInfo* setVelocity;
Ref body;
bool hadGravity = true;

void resolve() {
    resolved = 1;
    bodyClass = il2::klass("UnityEngine", "Rigidbody");
    if (!bodyClass) return;
    getGravity = il2::method(bodyClass, "get_useGravity", 0);
    setGravity = il2::method(bodyClass, "set_useGravity", {"System.Boolean"});
    setVelocity = il2::method(bodyClass, "set_linearVelocity", {"UnityEngine.Vector3"});
    if (!setVelocity) setVelocity = il2::method(bodyClass, "set_velocity", {"UnityEngine.Vector3"});
}

void release() {
    if (void* rb = body.get()) {
        if (setGravity) il2::call<void, void*, bool>(setGravity, rb, hadGravity);
    }
    body.reset();
}

void setEnabled(bool value) {
    if (value && !net::allowed()) {
        LOGW("fly refuse: %s", net::status());
        return;
    }
    if (enabled && !value) release();
    enabled = value;
    LOGI("fly %s", enabled ? "ON" : "OFF");
}

void* findBody(void* camera) {
    if (void* rb = body.get()) return rb;
    if (!bodyClass || !setVelocity) return nullptr;
    void* rb = unity::componentInParent(camera, bodyClass);
    if (!rb) return nullptr;
    body.set(rb);
    hadGravity = getGravity ? il2::call<bool, void*>(getGravity, rb) : true;
    return rb;
}

}

void fly::setup() {
    menu::add({[] { return std::string("GIGGERNILLA"); }, nullptr, nullptr});
    menu::add({[] { return std::string(enabled ? "FLY  ON" : "FLY  OFF"); }, [] { setEnabled(!enabled); }, [] { return enabled; }});
    menu::add({[] {
                   char buffer[32];
                   snprintf(buffer, sizeof(buffer), "VITESSE +  (%d)", static_cast<int>(speed));
                   return std::string(buffer);
               },
               [] { speed = speed + kStep > kMaxSpeed ? kMaxSpeed : speed + kStep; }, nullptr});
    menu::add({[] { return std::string("VITESSE -"); }, [] { speed = speed - kStep < kMinSpeed ? kMinSpeed : speed - kStep; }, nullptr});
    menu::add({[] { return std::string(net::status()); }, nullptr, nullptr});
}

void fly::tick(const Tick& t) {
    if (!enabled) return;
    if (!net::allowed()) {
        setEnabled(false);
        return;
    }
    if (!resolved) resolve();

    Quat aim = t.rightTracked ? t.right.rot : t.head.rot;
    Vec3 velocity = t.rightTrigger ? (aim * Vec3{0, 0, 1}) * speed : Vec3{0, 0, 0};

    if (void* rb = findBody(t.camera)) {
        if (setGravity) il2::call<void, void*, bool>(setGravity, rb, false);
        il2::call<void, void*, Vec3>(setVelocity, rb, velocity);
        return;
    }
    void* root = unity::rootOf(unity::transformOf(t.camera));
    unity::setPosition(root, unity::position(root) + velocity * t.dt);
}
