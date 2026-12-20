#pragma once

#include "mathx.h"

struct Tick {
    void* camera;
    float dt;
    Pose head;
    Pose left;
    Pose right;
    bool leftTracked;
    bool rightTracked;
    bool a;
    bool b;
    bool rightTrigger;
    bool rightGrip;
};

namespace mod {

void tick();

}
