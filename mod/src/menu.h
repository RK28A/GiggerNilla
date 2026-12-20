#pragma once

#include <functional>
#include <string>

#include "mod.h"

struct MenuItem {
    std::function<std::string()> label;
    std::function<void()> press;
    std::function<bool()> lit;
};

namespace menu {

void add(MenuItem item);
void tick(const Tick& t);

}
