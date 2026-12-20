#include "net.h"

#include <cstring>

#include "il2cpp.h"
#include "log.h"

namespace {

enum class State { Offline, Alone, PrivateRoom, PublicRoom, Online };

struct Pun {
    const MethodInfo* inRoom;
    const MethodInfo* currentRoom;
    const MethodInfo* visible;
    const MethodInfo* playerCount;
    bool present = false;
} pun;

struct Fusion {
    const MethodInfo* instances;
    const MethodInfo* running;
    const MethodInfo* gameMode;
    const MethodInfo* session;
    const MethodInfo* valid;
    const MethodInfo* visible;
    const MethodInfo* playerCount;
    bool present = false;
} fusion;

struct Netcode {
    const MethodInfo* singleton;
    const MethodInfo* listening;
    bool present = false;
} netcode;

struct Mirror {
    const MethodInfo* active;
    bool present = false;
} mirror;

bool resolved = false;
State state = State::Offline;
float timer = 0;

void resolve() {
    resolved = true;
    if (Il2CppClass* k = il2::klass("Photon.Pun", "PhotonNetwork")) {
        Il2CppClass* room = il2::klass("Photon.Realtime", "Room");
        pun.inRoom = il2::method(k, "get_InRoom", 0);
        pun.currentRoom = il2::method(k, "get_CurrentRoom", 0);
        pun.visible = room ? il2::method(room, "get_IsVisible", 0) : nullptr;
        pun.playerCount = room ? il2::method(room, "get_PlayerCount", 0) : nullptr;
        pun.present = true;
        LOGI("reseau: Photon PUN");
    }
    if (Il2CppClass* k = il2::klass("Fusion", "NetworkRunner")) {
        Il2CppClass* info = il2::klass("Fusion", "SessionInfo");
        fusion.instances = il2::method(k, "get_Instances", 0);
        fusion.running = il2::method(k, "get_IsRunning", 0);
        fusion.gameMode = il2::method(k, "get_GameMode", 0);
        fusion.session = il2::method(k, "get_SessionInfo", 0);
        fusion.valid = info ? il2::method(info, "get_IsValid", 0) : nullptr;
        fusion.visible = info ? il2::method(info, "get_IsVisible", 0) : nullptr;
        fusion.playerCount = info ? il2::method(info, "get_PlayerCount", 0) : nullptr;
        fusion.present = true;
        LOGI("reseau: Photon Fusion");
    }
    if (Il2CppClass* k = il2::klass("Unity.Netcode", "NetworkManager")) {
        netcode.singleton = il2::method(k, "get_Singleton", 0);
        netcode.listening = il2::method(k, "get_IsListening", 0);
        netcode.present = true;
        LOGI("reseau: Netcode for GameObjects");
    }
    if (Il2CppClass* k = il2::klass("Mirror", "NetworkClient")) {
        mirror.active = il2::method(k, "get_active", 0);
        mirror.present = true;
        LOGI("reseau: Mirror");
    }
    if (!pun.present && !fusion.present && !netcode.present && !mirror.present) LOGW("reseau: aucune lib connue detectee");
}

State classify(bool visible, int players) {
    if (players <= 1) return State::Alone;
    return visible ? State::PublicRoom : State::PrivateRoom;
}

State readPun() {
    if (!pun.inRoom || !pun.currentRoom || !pun.visible || !pun.playerCount) return State::Online;
    if (!il2::call<bool>(pun.inRoom)) return State::Offline;
    void* room = il2::call<void*>(pun.currentRoom);
    if (!room) return State::Offline;
    return classify(il2::call<bool, void*>(pun.visible, room), il2::call<uint8_t, void*>(pun.playerCount, room));
}

State readRunner(void* runner) {
    if (!il2::call<bool, void*>(fusion.running, runner)) return State::Offline;
    if (fusion.gameMode && il2::call<int, void*>(fusion.gameMode, runner) == 1) return State::Offline;
    if (!fusion.session || !fusion.valid || !fusion.visible || !fusion.playerCount) return State::Online;
    void* info = il2::call<void*, void*>(fusion.session, runner);
    if (!info || !il2::call<bool, void*>(fusion.valid, info)) return State::Online;
    return classify(il2::call<bool, void*>(fusion.visible, info), il2::call<int, void*>(fusion.playerCount, info));
}

State readFusion() {
    if (!fusion.instances || !fusion.running) return State::Online;
    void* list = il2::call<void*>(fusion.instances);
    if (!list) return State::Offline;
    if (strncmp(il2::name(*static_cast<Il2CppClass**>(list)), "List", 4) != 0) return State::Online;
    auto* items = *reinterpret_cast<Il2CppArray**>(static_cast<char*>(list) + 0x10);
    int size = *reinterpret_cast<int*>(static_cast<char*>(list) + 0x18);
    State worst = State::Offline;
    for (int i = 0; items && i < size; i++) {
        if (!items->items[i]) continue;
        State s = readRunner(items->items[i]);
        if (static_cast<int>(s) > static_cast<int>(worst)) worst = s;
    }
    return worst;
}

State readNetcode() {
    if (!netcode.singleton || !netcode.listening) return State::Online;
    void* manager = il2::call<void*>(netcode.singleton);
    if (!manager || !*reinterpret_cast<void**>(static_cast<char*>(manager) + 0x10)) return State::Offline;
    return il2::call<bool, void*>(netcode.listening, manager) ? State::Online : State::Offline;
}

State readMirror() {
    if (!mirror.active) return State::Online;
    return il2::call<bool>(mirror.active) ? State::Online : State::Offline;
}

State read() {
    State worst = State::Offline;
    auto merge = [&](State s) {
        if (static_cast<int>(s) > static_cast<int>(worst)) worst = s;
    };
    if (pun.present) merge(readPun());
    if (fusion.present) merge(readFusion());
    if (netcode.present) merge(readNetcode());
    if (mirror.present) merge(readMirror());
    return worst;
}

}

void net::update(float dt) {
    if (!resolved) resolve();
    timer -= dt;
    if (timer > 0) return;
    timer = 0.5f;
    State next = read();
    if (next != state) {
        state = next;
        LOGI("reseau: %s", status());
    }
}

bool net::allowed() { return state != State::PublicRoom && state != State::Online; }

const char* net::status() {
    switch (state) {
        case State::Offline: return "HORS LIGNE";
        case State::Alone: return "SEUL DANS LA SALLE";
        case State::PrivateRoom: return "SALLE PRIVEE";
        case State::PublicRoom: return "SALLE PUBLIQUE";
        case State::Online: return "EN LIGNE";
    }
    return "";
}
