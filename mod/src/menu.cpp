#include "menu.h"

#include <vector>

#include "log.h"
#include "net.h"
#include "text.h"
#include "unity.h"

namespace {

constexpr float kScale = 0.1f;
constexpr float kFontSize = 1.6f;
constexpr float kSpacing = 0.035f;
constexpr float kHalfWidth = 0.11f;
constexpr float kDepth = 0.04f;
constexpr float kCooldown = 0.3f;
constexpr Color kIdle{1, 1, 1, 1};
constexpr Color kHover{1, 0.85f, 0.2f, 1};
constexpr Color kLit{0.3f, 1, 0.4f, 1};
constexpr Color kInfo{0.6f, 0.8f, 1, 1};

struct Row {
    Ref gameObject;
    Ref transform;
    Ref label;
    std::string shown;
    int tint = -1;
};

std::vector<MenuItem> items;
std::vector<Row> rows;
bool open = false;
bool previousA = false;
int hovered = -1;
float cooldown = 0;

bool build() {
    for (Row& row : rows) {
        row.gameObject.reset();
        row.transform.reset();
        row.label.reset();
    }
    rows.clear();
    rows.resize(items.size());
    for (size_t i = 0; i < items.size(); i++) {
        void* go = unity::newGameObject("GiggerNillaRow");
        unity::dontDestroyOnLoad(go);
        void* label = text::create(go, kFontSize);
        if (!label) return false;
        void* transform = unity::gameObjectTransform(go);
        unity::setLocalScale(transform, {kScale, kScale, kScale});
        rows[i].gameObject.set(go);
        rows[i].transform.set(transform);
        rows[i].label.set(label);
    }
    LOGI("menu construit: %d lignes", static_cast<int>(rows.size()));
    return true;
}

bool intact() {
    if (rows.size() != items.size()) return false;
    for (const Row& row : rows) {
        if (!row.gameObject.get() || !row.transform.get() || !row.label.get()) return false;
    }
    return true;
}

void show(bool visible) {
    for (const Row& row : rows) {
        if (void* go = row.gameObject.get()) unity::setActive(go, visible);
    }
}

Color tintColor(int tint) {
    switch (tint) {
        case 1: return kHover;
        case 2: return kLit;
        case 3: return kInfo;
        default: return kIdle;
    }
}

}

void menu::add(MenuItem item) { items.push_back(std::move(item)); }

void menu::tick(const Tick& t) {
    bool pressedA = t.a && !previousA;
    previousA = t.a;
    cooldown -= t.dt;

    if (!text::init()) {
        if (pressedA) {
            for (const MenuItem& item : items) {
                if (item.press) {
                    item.press();
                    break;
                }
            }
        }
        return;
    }

    if (pressedA) {
        open = !open;
        hovered = -1;
        if (!open) show(false);
    }
    if (!open) return;
    if (!intact() && !build()) {
        open = false;
        return;
    }
    if (pressedA) show(true);

    Vec3 center = t.leftTracked ? t.left.pos + Vec3{0, 0.14f, 0} : t.head.pos + t.head.rot * Vec3{0, -0.1f, 0.45f};
    Quat facing = lookRotation(center - t.head.pos, {0, 1, 0});
    float top = (static_cast<float>(items.size()) - 1) * kSpacing * 0.5f;

    int hit = -1;
    if (t.rightTracked) {
        Vec3 pointer = t.right.pos + t.right.rot * Vec3{0, 0, 0.06f};
        Vec3 local = conj(facing) * (pointer - center);
        if (std::fabs(local.x) < kHalfWidth && std::fabs(local.z) < kDepth) {
            for (size_t i = 0; i < items.size(); i++) {
                float y = top - static_cast<float>(i) * kSpacing;
                if (items[i].press && std::fabs(local.y - y) < kSpacing * 0.5f) hit = static_cast<int>(i);
            }
        }
    }
    if (hit != hovered) {
        hovered = hit;
        if (hit >= 0 && cooldown <= 0) {
            cooldown = kCooldown;
            items[hit].press();
        }
    }

    for (size_t i = 0; i < items.size(); i++) {
        Row& row = rows[i];
        float y = top - static_cast<float>(i) * kSpacing;
        void* transform = row.transform.get();
        unity::setPosition(transform, center + facing * Vec3{0, y, 0});
        unity::setRotation(transform, facing);

        std::string value = items[i].label();
        if (value != row.shown) {
            row.shown = value;
            text::set(row.label.get(), value.c_str());
        }
        int tint = !items[i].press ? 3 : static_cast<int>(i) == hovered ? 1 : items[i].lit && items[i].lit() ? 2 : 0;
        if (tint != row.tint) {
            row.tint = tint;
            text::setColor(row.label.get(), tintColor(tint));
        }
    }
}
