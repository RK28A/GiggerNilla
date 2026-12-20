#include "mod.h"

#include "fly.h"
#include "input.h"
#include "log.h"
#include "menu.h"
#include "net.h"
#include "unity.h"

namespace {

int lastFrame = -1;
int attempts = 0;
int skipped = 0;
bool ready = false;
bool announced = false;

bool prepare() {
    if (ready) return true;
    if (attempts >= 30) return false;
    if (skipped++ % 120 != 0) return false;
    attempts++;
    if (!unity::init()) return false;
    fly::setup();
    ready = true;
    LOGI("mod pret");
    return true;
}

Pose toWorld(void* origin, const Controller& c) {
    if (!origin) return {c.pos, c.rot};
    return {unity::transformPoint(origin, c.pos), unity::rotation(origin) * c.rot};
}

}

void mod::tick() {
    if (!prepare()) return;
    int frame = unity::frameCount();
    if (frame == lastFrame) return;
    lastFrame = frame;

    void* camera = unity::mainCamera();
    if (!camera) return;
    void* cameraTransform = unity::transformOf(camera);
    void* origin = unity::parentOf(cameraTransform);

    Controller left, right;
    input::poll(left, right);

    Tick t{};
    t.camera = camera;
    t.dt = unity::deltaTime();
    t.head = {unity::position(cameraTransform), unity::rotation(cameraTransform)};
    t.left = toWorld(origin, left);
    t.right = toWorld(origin, right);
    t.leftTracked = left.tracked;
    t.rightTracked = right.tracked;
    t.a = right.primary;
    t.b = right.secondary;
    t.rightTrigger = right.trigger;
    t.rightGrip = right.grip;

    if (!announced && right.tracked) {
        announced = true;
        LOGI("manette droite detectee");
    }

    net::update(t.dt);
    menu::tick(t);
    fly::tick(t);
}
