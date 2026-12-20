#include "input.h"

#include "il2cpp.h"
#include "log.h"

namespace {

struct XrDevice {
    uint64_t id;
    bool initialized;
};

struct Legacy {
    int state = 0;
    const MethodInfo* deviceAt;
    const MethodInfo* tryBool;
    const MethodInfo* tryVec3;
    const MethodInfo* tryQuat;
    void* primary;
    void* secondary;
    void* trigger;
    void* grip;
    void* position;
    void* rotation;
} legacy;

struct HandControls {
    void* device = nullptr;
    void* primary;
    void* secondary;
    void* trigger;
    void* grip;
    void* position;
    void* rotation;
};

struct Modern {
    int state = 0;
    const MethodInfo* rightHand;
    const MethodInfo* leftHand;
    const MethodInfo* child;
    const MethodInfo* pressed;
    const MethodInfo* readVec3;
    const MethodInfo* readQuat;
    Il2CppClass* button;
    Il2CppClass* vec3Control;
    Il2CppClass* quatControl;
    HandControls left;
    HandControls right;
} modern;

bool initLegacy() {
    if (legacy.state != 0) return legacy.state > 0;
    legacy.state = -1;
    Il2CppClass* devices = il2::klass("UnityEngine.XR", "InputDevices");
    Il2CppClass* device = il2::klass("UnityEngine.XR", "InputDevice");
    Il2CppClass* usages = il2::klass("UnityEngine.XR", "CommonUsages");
    if (!devices || !device || !usages) return false;
    legacy.deviceAt = il2::method(devices, "GetDeviceAtXRNode", 1);
    legacy.tryBool = il2::method(device, "TryGetFeatureValue", {"<System.Boolean>", "System.Boolean"});
    legacy.tryVec3 = il2::method(device, "TryGetFeatureValue", {"<UnityEngine.Vector3>", "UnityEngine.Vector3"});
    legacy.tryQuat = il2::method(device, "TryGetFeatureValue", {"<UnityEngine.Quaternion>", "UnityEngine.Quaternion"});
    if (!legacy.deviceAt || !legacy.tryBool || !legacy.tryVec3 || !legacy.tryQuat) return false;
    bool ok = il2::staticField(usages, "primaryButton", &legacy.primary);
    ok &= il2::staticField(usages, "secondaryButton", &legacy.secondary);
    ok &= il2::staticField(usages, "triggerButton", &legacy.trigger);
    ok &= il2::staticField(usages, "gripButton", &legacy.grip);
    ok &= il2::staticField(usages, "devicePosition", &legacy.position);
    ok &= il2::staticField(usages, "deviceRotation", &legacy.rotation);
    if (!ok) return false;
    legacy.state = 1;
    LOGI("input: UnityEngine.XR.InputDevices");
    return true;
}

bool legacyButton(XrDevice& device, void* usage) {
    bool value = false;
    return il2::call<bool, XrDevice*, void*, bool*>(legacy.tryBool, &device, usage, &value) && value;
}

bool pollLegacy(int node, Controller& out) {
    XrDevice device = il2::call<XrDevice, int>(legacy.deviceAt, node);
    Vec3 pos{};
    Quat rot{0, 0, 0, 1};
    if (!il2::call<bool, XrDevice*, void*, Vec3*>(legacy.tryVec3, &device, legacy.position, &pos)) return false;
    if (!il2::call<bool, XrDevice*, void*, Quat*>(legacy.tryQuat, &device, legacy.rotation, &rot)) return false;
    out.tracked = true;
    out.pos = pos;
    out.rot = rot;
    out.primary = legacyButton(device, legacy.primary);
    out.secondary = legacyButton(device, legacy.secondary);
    out.trigger = legacyButton(device, legacy.trigger);
    out.grip = legacyButton(device, legacy.grip);
    return true;
}

bool initModern() {
    if (modern.state != 0) return modern.state > 0;
    modern.state = -1;
    Il2CppClass* controller = il2::klass("UnityEngine.InputSystem.XR", "XRController");
    Il2CppClass* control = il2::klass("UnityEngine.InputSystem", "InputControl");
    modern.button = il2::klass("UnityEngine.InputSystem.Controls", "ButtonControl");
    modern.vec3Control = il2::klass("UnityEngine.InputSystem.Controls", "Vector3Control");
    modern.quatControl = il2::klass("UnityEngine.InputSystem.Controls", "QuaternionControl");
    if (!controller || !control || !modern.button || !modern.vec3Control || !modern.quatControl) return false;
    modern.rightHand = il2::method(controller, "get_rightHand", 0);
    modern.leftHand = il2::method(controller, "get_leftHand", 0);
    modern.child = il2::method(control, "TryGetChildControl", {"System.String"});
    modern.pressed = il2::method(modern.button, "get_isPressed", 0);
    modern.readVec3 = il2::method(modern.vec3Control, "ReadValue", 0);
    modern.readQuat = il2::method(modern.quatControl, "ReadValue", 0);
    if (!modern.rightHand || !modern.leftHand || !modern.child || !modern.pressed || !modern.readVec3 || !modern.readQuat) return false;
    modern.state = 1;
    LOGI("input: UnityEngine.InputSystem");
    return true;
}

void* childControl(void* device, const char* path, Il2CppClass* type) {
    void* control = il2::call<void*, void*, void*>(modern.child, device, il2::newString(path));
    return il2::isInstance(control, type) ? control : nullptr;
}

bool modernButton(void* control) { return control && il2::call<bool, void*>(modern.pressed, control); }

bool pollModern(const MethodInfo* getter, HandControls& hand, Controller& out) {
    void* device = il2::call<void*>(getter);
    if (!device) {
        hand.device = nullptr;
        return false;
    }
    if (device != hand.device) {
        hand.device = device;
        hand.primary = childControl(device, "primaryButton", modern.button);
        hand.secondary = childControl(device, "secondaryButton", modern.button);
        hand.trigger = childControl(device, "triggerPressed", modern.button);
        hand.grip = childControl(device, "gripPressed", modern.button);
        hand.position = childControl(device, "devicePosition", modern.vec3Control);
        hand.rotation = childControl(device, "deviceRotation", modern.quatControl);
    }
    if (!hand.position || !hand.rotation) return false;
    void* pos = il2::invoke(modern.readVec3, hand.position, nullptr);
    void* rot = il2::invoke(modern.readQuat, hand.rotation, nullptr);
    if (!pos || !rot) return false;
    out.tracked = true;
    out.pos = *static_cast<Vec3*>(il2::unbox(pos));
    out.rot = *static_cast<Quat*>(il2::unbox(rot));
    out.primary = modernButton(hand.primary);
    out.secondary = modernButton(hand.secondary);
    out.trigger = modernButton(hand.trigger);
    out.grip = modernButton(hand.grip);
    return true;
}

}

void input::poll(Controller& left, Controller& right) {
    left = {};
    right = {};
    if (initLegacy()) {
        pollLegacy(4, left);
        pollLegacy(5, right);
    }
    if ((!left.tracked || !right.tracked) && initModern()) {
        if (!left.tracked) pollModern(modern.leftHand, modern.left, left);
        if (!right.tracked) pollModern(modern.rightHand, modern.right, right);
    }
}
