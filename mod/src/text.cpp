#include "text.h"

#include "il2cpp.h"
#include "log.h"
#include "unity.h"

namespace {

Il2CppClass* labelClass;
Il2CppClass* fontClass;
const MethodInfo* setText;
const MethodInfo* setFontSize;
const MethodInfo* setColorMethod;
const MethodInfo* setAlignment;
const MethodInfo* getFont;
const MethodInfo* setFont;
int state = 0;
Ref fallbackFont;

void* findFont() {
    if (void* font = fallbackFont.get()) return font;
    if (!fontClass) return nullptr;
    Il2CppArray* fonts = unity::findAll(fontClass);
    if (!fonts || fonts->length == 0) return nullptr;
    fallbackFont.set(fonts->items[0]);
    return fonts->items[0];
}

}

bool text::init() {
    if (state != 0) return state > 0;
    labelClass = il2::klass("TMPro", "TextMeshPro");
    fontClass = il2::klass("TMPro", "TMP_FontAsset");
    if (labelClass) {
        setText = il2::method(labelClass, "set_text", {"System.String"});
        setFontSize = il2::method(labelClass, "set_fontSize", {"System.Single"});
        setColorMethod = il2::method(labelClass, "set_color", {"UnityEngine.Color"});
        setAlignment = il2::method(labelClass, "set_alignment", {"TextAlignmentOptions"});
        getFont = il2::method(labelClass, "get_font", 0);
        setFont = il2::method(labelClass, "set_font", {"TMP_FontAsset"});
    }
    bool ok = labelClass && setText && setFontSize && setColorMethod;
    state = ok ? 1 : -1;
    if (!ok) LOGW("TextMeshPro indisponible, menu sans affichage");
    return ok;
}

void* text::create(void* gameObject, float size) {
    void* label = unity::addComponent(gameObject, labelClass);
    if (!label) return nullptr;
    if (getFont && setFont && !il2::call<void*, void*>(getFont, label)) {
        if (void* font = findFont()) il2::call<void, void*, void*>(setFont, label, font);
    }
    il2::call<void, void*, float>(setFontSize, label, size);
    if (setAlignment) il2::call<void, void*, int>(setAlignment, label, 514);
    return label;
}

void text::set(void* label, const char* value) { il2::call<void, void*, void*>(setText, label, il2::newString(value)); }

void text::setColor(void* label, Color color) { il2::call<void, void*, Color>(setColorMethod, label, color); }
