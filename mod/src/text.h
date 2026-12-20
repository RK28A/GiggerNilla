#pragma once

#include "mathx.h"

namespace text {

bool init();
void* create(void* gameObject, float size);
void set(void* label, const char* value);
void setColor(void* label, Color color);

}
