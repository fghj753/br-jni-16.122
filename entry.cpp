// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist

#include "entry.h"
#include "xorstr.h"
#include "api_patch.h"
#include "game/crash_guard.h"
#include "game/hud_buttons.h"
#include "game/gui_event_logger.h"

#include <array>
#include <cstdint>
#include <cstring>

JavaVM* g_jvm = nullptr;
jclass g_jsonTransportClass = nullptr;
jmethodID g_errorDialogMethod = nullptr;
jmethodID g_onJsonDataMethod = nullptr; // onJsonDataIncoming(I[B)V — регистрация гуи-пакетов в Java, как в jni 16.65
jclass g_jniLibClass = nullptr;
jmethodID g_deliverJsonMethod = nullptr;
jclass g_jsonObjectClass = nullptr;
jmethodID g_jsonObjectCtor = nullptr;

namespace
{
void StartupError(const char* message)
{
    CrashGuard::FullLog("STARTUP ERROR: %s", message ? message : "(null)");
    if (!g_jvm || !g_jsonTransportClass || !g_errorDialogMethod) return;
    JNIEnv* env = nullptr;
    bool attached = false;
    if (g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
        attached = true;
    }
    if (env) {
        jstring text = env->NewStringUTF(message);
        if (text) {
            env->CallStaticVoidMethod(g_jsonTransportClass, g_errorDialogMethod, text);
            env->DeleteLocalRef(text);
        }
        if (env->ExceptionCheck()) env->ExceptionClear();
    }
    if (attached) g_jvm->DetachCurrentThread();
}
}

extern "C"
jint JNI_OnLoad(JavaVM* vm, void* reserved)
{
    g_jvm = vm;
    JNIEnv* env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK)
        return JNI_ERR;

    jclass transport = env->FindClass("com/blackhub/bronline/game/core/JNIJSONTransport");
    if (transport) {
        g_errorDialogMethod = env->GetStaticMethodID(transport, "showErrorDialog", "(Ljava/lang/String;)V");
        // Регистрируем приём гуи-данных в Java, как в jni 16.65:
        // Java-приложение открывает экраны по guiId (77 = Marketplace, 45 = FamilySystem).
        g_onJsonDataMethod = env->GetStaticMethodID(transport, "onJsonDataIncoming", "(I[B)V");
        if (g_errorDialogMethod || g_onJsonDataMethod) {
            g_jsonTransportClass = static_cast<jclass>(env->NewGlobalRef(transport));
        }
        env->DeleteLocalRef(transport);
    }
    if (env->ExceptionCheck()) env->ExceptionClear();

    jclass jniLib = env->FindClass("com/blackhub/bronline/game/core/JNILib");
    if (jniLib) {
        g_deliverJsonMethod = env->GetStaticMethodID(jniLib, "deliverJson", "(ILorg/json/JSONObject;)V");
        if (g_deliverJsonMethod) g_jniLibClass = static_cast<jclass>(env->NewGlobalRef(jniLib));
        env->DeleteLocalRef(jniLib);
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    jclass jsonObj = env->FindClass("org/json/JSONObject");
    if (jsonObj) {
        g_jsonObjectCtor = env->GetMethodID(jsonObj, "<init>", "(Ljava/lang/String;)V");
        if (g_jsonObjectCtor) g_jsonObjectClass = static_cast<jclass>(env->NewGlobalRef(jsonObj));
        env->DeleteLocalRef(jsonObj);
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    CrashGuard::FullLog("JNILib bridge init deliver=%p jsonCtor=%p", reinterpret_cast<void*>(g_deliverJsonMethod), reinterpret_cast<void*>(g_jsonObjectCtor));

    CrashGuard::FullLog("=== JNI_OnLoad start: initializing offsets ===");
    CApp::Initialise(eAppInit::APP_INIT_OFFSETS);
    CrashGuard::FullLog("=== JNI_OnLoad offsets initialized ===");
    
    pthread_t ptid;
    if (pthread_create(&ptid, NULL, hack_thread, NULL) != 0) {
        return JNI_ERR;
    }
    pthread_detach(ptid);

    
    return JNI_VERSION_1_6;
}

extern RakClientInterface* pRakClient;

void* hack_thread(void* args)
{
	while(!CGameAPI::GetBase()) {
        usleep(10000);
    }

    if (!CGameAPI::ValidateEngineBuild()) {
        StartupError("ONLINE RUSSIA: incompatible game library. Use the tested Black Russia APK.");
        return nullptr;
    }

    CrashGuard::Install();
    CrashGuard::FullLog("CrashGuard installed");
    CrashGuard::FullLog("ApiPatch.Apply -> %d", ApiPatch::Apply());
    RegisterRPCs(pRakClient);
    CrashGuard::FullLog("RegisterRPCs done; pRakClient=%p", reinterpret_cast<void*>(pRakClient));
    CrashGuard::FullLog("Skip HideDebugCoords (offset not verified)");

    static void* thunkOriginals[4] = {};
    void* targets[] = {
        reinterpret_cast<void*>(CGameAPI::GetBase(xorstr("RakClient::Connect"))),
        reinterpret_cast<void*>(CGameAPI::GetBase(xorstr("RakClient::Send"))),
        reinterpret_cast<void*>(CGameAPI::GetBase(xorstr("RakClient::RPC"))),
        reinterpret_cast<void*>(CGameAPI::GetBase(xorstr("CGame::Process"))),
        reinterpret_cast<void*>(CGameAPI::GetBase(xorstr("RakClientInterface::Connect"))),
        reinterpret_cast<void*>(CGameAPI::GetBase(xorstr("RakClientInterface::Send"))),
        reinterpret_cast<void*>(CGameAPI::GetBase(xorstr("RakClientInterface::RPC"))),
        reinterpret_cast<void*>(CGameAPI::GetBase(xorstr("RakClient::IsConnected"))),
        reinterpret_cast<void*>(CGameAPI::GetBase(xorstr("RakClientInterface::IsConnected")))
    };
    void* replacements[] = {
        reinterpret_cast<void*>(&hook_RakClient__Connect),
        reinterpret_cast<void*>(&hook_RakClient__Send),
        reinterpret_cast<void*>(&hook_RakClient__RPC),
        reinterpret_cast<void*>(&hook_CGame_Process),
        reinterpret_cast<void*>(&hook_RakClient__Connect),
        reinterpret_cast<void*>(&hook_RakClient__Send),
        reinterpret_cast<void*>(&hook_RakClient__RPC),
        reinterpret_cast<void*>(&hook_RakClient__IsConnected),
        reinterpret_cast<void*>(&hook_RakClient__IsConnected)
    };
    void** originals[] = {
        reinterpret_cast<void**>(&orig_RakClient__Connect),
        reinterpret_cast<void**>(&orig_RakClient__Send),
        reinterpret_cast<void**>(&orig_RakClient__RPC),
        reinterpret_cast<void**>(&orig_CGame__Process),
        &thunkOriginals[0],
        &thunkOriginals[1],
        &thunkOriginals[2],
        reinterpret_cast<void**>(&orig_RakClient__IsConnected),
        &thunkOriginals[3]
    };
    
    const size_t kRequiredHooks = 9;
    for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); ++i) {
        const uintptr_t address = reinterpret_cast<uintptr_t>(targets[i]);
        CrashGuard::FullLog("HOOK target[%zu]=%p range_ok=%d", i, reinterpret_cast<void*>(address), address ? (int)CGameAPI::IsEngineRange(address, 4, true) : 0);
        if (!address && i >= kRequiredHooks) continue;
        if (!address || !CGameAPI::IsEngineRange(address, 4, true)) {
            StartupError("ONLINE RUSSIA: hook target is outside game executable memory.");
            return nullptr;
        }
    }
    for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); ++i) {
        if (!targets[i] && i >= kRequiredHooks) continue;
        const int status = DobbyHook(targets[i], replacements[i], originals[i]);
        CrashGuard::FullLog("HOOK DobbyHook[%zu] target=%p status=%d orig=%p", i, targets[i], status, originals[i] ? *originals[i] : nullptr);
        if (status != RS_SUCCESS || !*originals[i]) {
            StartupError("ONLINE RUSSIA: network hooks failed. Restart with the tested APK.");
            return nullptr;
        }
    }

    {   // Нативные сообщения клиента ("Соединение с BLACK RUSSIA...", и т.п.): название проекта -> ClientConfig::ServerName
        const uintptr_t chatFn = CGameAPI::GetBase(xorstr("CChat::AddDebugMessage"));
        CrashGuard::FullLog("CChat::AddDebugMessage=%p range_ok=%d", reinterpret_cast<void*>(chatFn), chatFn ? (int)CGameAPI::IsEngineRange(chatFn, 4, true) : 0);
        if (chatFn && CGameAPI::IsEngineRange(chatFn, 4, true)) {
            if (DobbyHook(reinterpret_cast<void*>(chatFn), reinterpret_cast<void*>(&hook_CChat__AddDebugMessage),
                          reinterpret_cast<void**>(&orig_CChat__AddDebugMessage)) != RS_SUCCESS)
                orig_CChat__AddDebugMessage = nullptr;
        }
    }
    {
        const uintptr_t kbFn = CGameAPI::GetBase(xorstr("Java_com_blackhub_bronline_game_core_keyboardHelper_SoftwareKeyboardBridge_nativeOnSetVisible"));
        if (kbFn && CGameAPI::IsEngineRange(kbFn, 4, true)) {
            const int kbStatus = DobbyHook(reinterpret_cast<void*>(kbFn),
                reinterpret_cast<void*>(&hook_KeyboardVisibility),
                reinterpret_cast<void**>(&orig_KeyboardVisibility));
            CrashGuard::FullLog("KEYBOARD hook=%p status=%d", (void*)kbFn, kbStatus);
        } else {
            CrashGuard::FullLog("KEYBOARD hook target invalid=%p", (void*)kbFn);
        }
    }
    CrashGuard::FullLog("Skip optional HudButtons/GuiEventLogger hooks until offset verification");

	pthread_exit(nullptr);
    return nullptr;
}

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist