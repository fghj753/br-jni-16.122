#include "chat.h"
#include "xorstr.h"

#include "plugin.h"
#include "text_encoding.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

void CChat::AddDebugMessage(const char* msg, ...)
{
{
    if (!msg) return;

    const uintptr_t address = CGameAPI::GetBase(xorstr("CChat::AddDebugMessage"));
    if (!address || !CGameAPI::IsEngineRange(address, 4u, true)) return;

    char buffer[1024] = {};
    va_list args;
    va_start(args, msg);
    vsnprintf(buffer, sizeof(buffer), msg, args);
    va_end(args);

    const std::string utf8 = TextEncoding::ToUtf8(buffer, std::strlen(buffer));
    using EngineChatFn = void(*)(const char*, ...);
    reinterpret_cast<EngineChatFn>(address)("%s", utf8.c_str());
}
}

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist