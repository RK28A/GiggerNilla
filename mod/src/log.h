#pragma once

void logLine(char level, const char* format, ...) __attribute__((format(printf, 2, 3)));

#define LOGI(...) logLine('I', __VA_ARGS__)
#define LOGW(...) logLine('W', __VA_ARGS__)
#define LOGE(...) logLine('E', __VA_ARGS__)
