#pragma once

#include "mathx.h"

struct Controller {
    bool tracked = false;
    Vec3 pos{};
    Quat rot{0, 0, 0, 1};
    bool primary = false;
    bool secondary = false;
    bool trigger = false;
    bool grip = false;
};

namespace input {

void poll(Controller& left, Controller& right);

}
