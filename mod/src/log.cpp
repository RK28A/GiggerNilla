#include "log.h"

#include <cstdarg>
#include <cstdio>

#ifdef _WIN32

#include <windows.h>

namespace {

const char* logPath() {
    static char path[MAX_PATH] = "";
    if (!path[0]) {
        char base[MAX_PATH];
        DWORD length = GetEnvironmentVariableA("LOCALAPPDATA", base, sizeof(base));
        if (length == 0 || length >= sizeof(base)) return "";
        snprintf(path, sizeof(path), "%s\\GiggerNilla", base);
        CreateDirectoryA(path, nullptr);
        snprintf(path, sizeof(path), "%s\\GiggerNilla\\mod.log", base);
    }
    return path;
}

}

void logLine(char level, const char* format, ...) {
    char message[512];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    OutputDebugStringA(message);
    FILE* file = fopen(logPath(), "a");
    if (!file) return;
    fprintf(file, "%c %s\n", level, message);
    fclose(file);
}

#else

#include <android/log.h>

void logLine(char level, const char* format, ...) {
    int priority = level == 'E' ? ANDROID_LOG_ERROR : level == 'W' ? ANDROID_LOG_WARN : ANDROID_LOG_INFO;
    va_list args;
    va_start(args, format);
    __android_log_vprint(priority, "GiggerNilla", format, args);
    va_end(args);
}

#endif
