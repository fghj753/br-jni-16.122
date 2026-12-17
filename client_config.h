// Авторы слива: @usup_dev and 
//@timemorantezz это переписанная
//версия с 16.116 на 16.118

#pragma once
#include <cstdint>

namespace ClientConfig
{
    inline constexpr char ServerHost[] = "178.130.53.117:";
    inline constexpr uint16_t ServerPort = 1565;
    inline constexpr char ServerName[] = "DEVELOPER TAMIK";

    inline constexpr char ApiBaseUrl[] = "https://Developer_tamik/";
    inline constexpr char ApiBackupUrl[] = "";

    inline constexpr uint32_t HudNitroId  = 32;
    inline constexpr uint32_t HudReloadId = 46;
    inline constexpr bool     HudLogAllButtons = false;
    inline constexpr bool     HudNitroSendCustomRpc  = true;
    inline constexpr bool     HudReloadSendCustomRpc = true;
    inline constexpr bool     HudLogToChat = false;
    inline constexpr bool     HudLogAllToChat = false;
    inline constexpr uint32_t HudReloadIdAlt = 0;
    inline constexpr bool     WeaponTotalIncludesClip = true;
    inline constexpr bool     HudLogNativeRpc = false;
    inline constexpr bool     NetLogToChat = true;
    inline constexpr bool     IgnoreCrashes = true;
    inline constexpr bool     GuiRouteToJava = true;
    inline constexpr uint16_t NativeGuiIds[] = { 22, 50 };
    inline constexpr bool     NoAutoReloadWhileClip = true;
    inline constexpr bool     InteractionConvertShortForm = true;
    inline constexpr uint32_t InteractionButtonId = 11;
    inline constexpr bool     InteractionProbe = false;
    inline constexpr bool     WriteRemoteNameToStruct = false;
    inline constexpr bool     ReloadSuppressNativeRpc = true;
}