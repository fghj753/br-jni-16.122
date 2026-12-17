#include "gui_event_logger.h"
#include "game/crash_guard.h"
#include "plugin.h"
#include "xorstr.h"
#include "vendor/Dobby/include/dobby.h"

#include <android/log.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdarg>

namespace GuiEventLogger
{
namespace {

constexpr const char* kTag = "packet_gui";

using DeliverNetworkUiEventsFn = bool (*)(uint32_t eventId, const char* json);
DeliverNetworkUiEventsFn orig_DeliverNetworkUiEvents = nullptr;

static void LogLine(const char* fmt, ...)
{
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    __android_log_print(ANDROID_LOG_INFO, kTag, "%s", buf);
    CrashGuard::BRLog(ANDROID_LOG_INFO, "BRPlugin", "[packet_gui] %s", buf);

    // отдельный файл в кеше — полный дамп GUI-событий
    char line[2100];
    const int n = snprintf(line, sizeof(line), "%s\n", buf);
    if (n > 0)
        CrashGuard::AppendToCache("gui_events.log", line, static_cast<size_t>(n < 2100 ? n : 2099), 4 * 1024 * 1024);
}

static void LogContent(const char* content, size_t length, bool truncated)
{
    constexpr size_t kChunkSize = 1800;

    if (!content || length == 0) {
        LogLine("CONTENT: <empty>");
        return;
    }

    for (size_t offset = 0; offset < length; offset += kChunkSize) {
        const size_t remaining = length - offset;
        const size_t chunkLength = remaining < kChunkSize ? remaining : kChunkSize;
        LogLine("CONTENT[%zu..%zu]: %.*s", offset, offset + chunkLength,
                static_cast<int>(chunkLength), content + offset);
    }

    if (truncated)
        LogLine("CONTENT: [truncated after %zu bytes]", length);
}

static bool hook_DeliverNetworkUiEvents(uint32_t eventId, const char* json)
{
    if (json) {
        constexpr size_t kMaxLoggedJson = 64 * 1024;
        const size_t jsonLen = strnlen(json, kMaxLoggedJson);
        LogLine(">>> GUI EVENT | ID: %u | Len: %zu", eventId, jsonLen);
        LogContent(json, jsonLen, jsonLen == kMaxLoggedJson);
    } else {
        LogLine(">>> GUI EVENT | ID: %u | CONTENT: <null>", eventId);
    }

    if (orig_DeliverNetworkUiEvents)
        return orig_DeliverNetworkUiEvents(eventId, json);
    return false;
}

} // namespace

void Install()
{
    const uintptr_t addr = CGameAPI::GetBase(xorstr("Gui::DeliverNetworkUiEvents"));
    if (!addr) {
        CrashGuard::BRLog(ANDROID_LOG_WARN, "BRPlugin",
            "GuiEventLogger: offset Gui::DeliverNetworkUiEvents not set — skip");
        return;
    }
    if (!CGameAPI::IsEngineRange(addr, 4, true)) {
        CrashGuard::BRLog(ANDROID_LOG_WARN, "BRPlugin",
            "GuiEventLogger: address 0x%llx outside engine range — skip (wrong SO build?)",
            static_cast<unsigned long long>(addr));
        return;
    }

    const int status = DobbyHook(
        reinterpret_cast<void*>(addr),
        reinterpret_cast<void*>(&hook_DeliverNetworkUiEvents),
        reinterpret_cast<void**>(&orig_DeliverNetworkUiEvents));

    if (status != 0 || !orig_DeliverNetworkUiEvents) {
        CrashGuard::BRLog(ANDROID_LOG_ERROR, "BRPlugin",
            "GuiEventLogger: DobbyHook failed at 0x%llx (status=%d)",
            static_cast<unsigned long long>(addr), status);
        orig_DeliverNetworkUiEvents = nullptr;
        return;
    }

    CrashGuard::BRLog(ANDROID_LOG_INFO, "BRPlugin",
        "GuiEventLogger: hooked DeliverNetworkUiEvents at 0x%llx — logs: cache/gui_events.log",
        static_cast<unsigned long long>(addr));
}

} // namespace GuiEventLogger
