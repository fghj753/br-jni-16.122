// Авторы слива: @usup_dev and 
//@timemorantezz это переписанная
//версия с 16.116 на 16.118

#include "game/crash_guard.h"
#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <cstring>
#include <cstdint>
#include <unistd.h>
#include <thread>
#include <link.h>

#include "vendor/Dobby/include/dobby.h"

#define LOG_TAG "BLACK RUSSIA 16.106"

typedef bool (*tConnect)(void*, const char*, uint16_t, uint16_t, uint32_t, int);
static tConnect orig_Connect = nullptr;

// Тут Коннект
bool hook_Connect(void* _this, const char* host, uint16_t port, uint16_t cPort, uint32_t dep, int sleep) {
    return orig_Connect(_this, "178.130.53.117", 1565, cPort, dep, sleep);
}

using CURL = void*;
using tCurlEasySetopt = int (*)(CURL, int, uintptr_t);

// Тут ссылку на servers.json, Пример: https://your.web/servers.json, можно закинуть ссылку на дропбокс, и важно что бы был https, а не www или http:
static constexpr const char* kServersUrl = "https://developer_tamik/servers.json";
static tCurlEasySetopt orig_callsite = nullptr;
static constexpr int CURLOPT_URL = 10002;
static constexpr uintptr_t SERVERS_URL_CALL = 0x129D5A0;

static int hook_servers_setopt(CURL curl, int option, uintptr_t value)
{
    if (option == CURLOPT_URL && value != 0) {
        const char* oldUrl = reinterpret_cast<const char*>(value);
        CrashGuard::BRLog(ANDROID_LOG_INFO, LOG_TAG,
                            "servers callsite: %s -> %s",
                            oldUrl, kServersUrl);
        return orig_callsite(curl, CURLOPT_URL,
                             reinterpret_cast<uintptr_t>(kServersUrl));
    }
    return orig_callsite(curl, option, value);
}

static uintptr_t g_client_base = 0;
static uintptr_t g_br_base = 0;

static uintptr_t findLibraryBase(const char* name)
{
    uintptr_t base = 0;
    dl_iterate_phdr([](dl_phdr_info* info, size_t, void* data) -> int {
        if (info->dlpi_name && strstr(info->dlpi_name, (const char*)data)) {
        }
        return 0;
    }, (void*)name);
    struct Ctx { const char* name; uintptr_t base; } ctx{ name, 0 };
    dl_iterate_phdr([](dl_phdr_info* info, size_t, void* data) -> int {
        Ctx* c = (Ctx*)data;
        if (info->dlpi_name && strstr(info->dlpi_name, c->name)) {
            c->base = (uintptr_t)info->dlpi_addr;
            return 1;
        }
        return 0;
    }, &ctx);
    return ctx.base;
}

static void InitializeHooks()
{
    while ((g_client_base = findLibraryBase("libblackrussia-client.so")) == 0) {
        usleep(100000);
    }

    void* url_target = reinterpret_cast<void*>(g_client_base + SERVERS_URL_CALL);

    CrashGuard::BRLog(ANDROID_LOG_INFO, LOG_TAG,
                        "client base=%p, servers BL=%p",
                        reinterpret_cast<void*>(g_client_base), url_target);

    int rc = DobbyHook(url_target,
                       reinterpret_cast<void*>(hook_servers_setopt),
                       reinterpret_cast<void**>(&orig_callsite));
    if (rc == 0) {
        CrashGuard::BRLog(ANDROID_LOG_INFO, LOG_TAG,
                            "single-callsite servers hook installed");
    } else {
        CrashGuard::BRLog(ANDROID_LOG_ERROR, LOG_TAG,
                            "URL DobbyHook failed rc=%d", rc);
    }

    while ((g_br_base = findLibraryBase("libbrbcbtodinnnnnnn.so")) == 0) {
        usleep(100000);
    }

    uintptr_t rakClient = 0;
    while (!(rakClient = *(uintptr_t*)(g_br_base + 0x131200))) {
        usleep(100000);
    }

    uintptr_t vtable = *(uintptr_t*)rakClient;
    void* connect_target = (void*)*(uintptr_t*)(vtable + 16);

    CrashGuard::BRLog(ANDROID_LOG_INFO, LOG_TAG,
                        "br base=%p, rakClient=%p, connect=%p",
                        reinterpret_cast<void*>(g_br_base),
                        reinterpret_cast<void*>(rakClient),
                        connect_target);

    rc = DobbyHook(connect_target,
                   (void*)hook_Connect,
                   (void**)&orig_Connect);
    if (rc == 0) {
        CrashGuard::BRLog(ANDROID_LOG_INFO, LOG_TAG,
                            "connect hook installed");
    } else {
        CrashGuard::BRLog(ANDROID_LOG_ERROR, LOG_TAG,
                            "Connect DobbyHook failed rc=%d", rc);
    }
}

JNIEXPORT jint JNI_OnLoad(JavaVM*, void*)
{
    std::thread(InitializeHooks).detach();
    return JNI_VERSION_1_6;
}
