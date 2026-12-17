#include "hooks.h"
#include "hud_buttons.h"
#include <android/log.h>
#include <cstdio>
#include "../client_config.h"
#include "xorstr.h"
#include "plugin/netrpc.h"
#include "game/chat.h"
#include "text_encoding.h"
#include "game/crash_guard.h"
#include <android/log.h>

#include <atomic>
#include <ctime>
#include <time.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <unordered_set>
#include <vector>

extern bool g_bInitGameProcess;

RakClientInterface* pRakClient = RakNetworkFactory::GetRakClientInterface();

static void WriteBit(RakNet::BitStream& bs, bool value)
{
    unsigned char bit = value ? 1u : 0u;
    bs.WriteBits(&bit, 1);
}

namespace
{
std::atomic<bool> g_chatTyping {false};
std::atomic<bool> g_localChatAnimApplied {false};
std::atomic<int> g_chatAnimAttempts {0};

uint64_t ChatNowMs()
{
    timespec ts {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000ULL + static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL;
}

void* GetPlayerForChatAnim(uint16_t playerId)
{
    if (playerId >= 1504u) {
        return nullptr;
    }
    static uintptr_t getAt = 0;
    static uintptr_t poolAddr = 0;
    if (!getAt) {
        getAt = CGameAPI::GetBase(xorstr("Native::GetPlayerWithLocal"));
    }
    if (!poolAddr) {
        poolAddr = CGameAPI::GetBase(xorstr("CNetGame::m_pPlayerPool"));
    }
    if (!getAt || !poolAddr) {
        return nullptr;
    }
    void* pool = *reinterpret_cast<void**>(poolAddr);
    if (!pool) {
        return nullptr;
    }
    return reinterpret_cast<void*(*)(void*, uint16_t)>(getAt)(pool, playerId);
}

struct PedAnimDiag
{
    uint32_t state;
    uint8_t active;
    int32_t group;
    uint16_t animId;
    uint8_t sync;
};

PedAnimDiag ReadPedAnimDiag(void* ped)
{
    PedAnimDiag d {0, 0, 0, 0, 0};
    if (!ped) {
        return d;
    }
    const uint8_t* b = static_cast<const uint8_t*>(ped);
    std::memcpy(&d.state, b + 0x494, sizeof(d.state));
    d.active = b[0x705];
    std::memcpy(&d.group, b + 0x708, sizeof(d.group));
    std::memcpy(&d.animId, b + 0x718, sizeof(d.animId));
    d.sync = b[0x738];
    return d;
}
}

void ApplyPlayerChatAnimation(uint16_t playerId, bool show)
{
    if (!show) {
        RakNet::BitStream bs;
        bs.Write(playerId);
        RPCParameters params {};
        params.input = bs.GetData();
        params.numberOfBitsOfData = bs.GetNumberOfBitsUsed();
        uintptr_t handler = CGameAPI::GetBase(xorstr("Native::ClearPlayerAnimations"));
        if (handler) {
            reinterpret_cast<void(*)(RPCParameters*)>(handler)(&params);
        }
        return;
    }

    static const char kLib[] = "PED";
    static const char kName[] = "idle_chat";
    RakNet::BitStream bs;
    bs.Write(playerId);
    bs.Write(static_cast<uint8_t>(3));
    bs.Write(kLib, 3);
    bs.Write(static_cast<uint8_t>(9));
    bs.Write(kName, 9);
    bs.Write(4.0f);
    WriteBit(bs, true);
    WriteBit(bs, false);
    WriteBit(bs, false);
    WriteBit(bs, false);
    bs.Write(static_cast<uint32_t>(0));
    WriteBit(bs, false);
    RPCParameters params {};
    params.input = bs.GetData();
    params.numberOfBitsOfData = bs.GetNumberOfBitsUsed();
    uintptr_t handler = CGameAPI::GetBase(xorstr("Native::ApplyPlayerAnimation"));
    if (handler) {
        reinterpret_cast<void(*)(RPCParameters*)>(handler)(&params);
    }
}

void PlayLocalChatAnimation(bool show)
{
    g_chatTyping.store(show, std::memory_order_relaxed);
    CrashGuard::FullLog("CHAT ANIM request show=%d id=%u state=%d",
        show ? 1 : 0, (unsigned)CNetGame::m_nMyPlayerID.load(), CNetGame::GetGameState());
}

void ChatAnimationTick()
{
    static bool s_wasTyping = false;
    static bool s_gaveUp = false;
    static uint64_t s_lastAttemptMs = 0;

    const bool typing = g_chatTyping.load(std::memory_order_relaxed);
    const bool connected = CNetGame::GetGameState() == GAMESTATE_CONNECTED;
    const uint16_t playerId = CNetGame::m_nMyPlayerID.load(std::memory_order_relaxed);

    if (!typing || !connected || playerId >= 1504u) {
        if (connected && playerId < 1504u && (s_wasTyping || g_localChatAnimApplied.load(std::memory_order_relaxed))) {
            void* ped = GetPlayerForChatAnim(playerId);
            const PedAnimDiag before = ReadPedAnimDiag(ped);
            ApplyPlayerChatAnimation(playerId, false);
            const PedAnimDiag after = ReadPedAnimDiag(GetPlayerForChatAnim(playerId));
            CrashGuard::FullLog("CHAT ANIM local clear id=%u active=%u->%u state=%u->%u group=%d->%d anim=%u->%u",
                (unsigned)playerId, before.active, after.active, before.state, after.state,
                (int)before.group, (int)after.group, (unsigned)before.animId, (unsigned)after.animId);
        }
        s_wasTyping = false;
        s_gaveUp = false;
        g_localChatAnimApplied.store(false, std::memory_order_relaxed);
        g_chatAnimAttempts.store(0, std::memory_order_relaxed);
        s_lastAttemptMs = 0;
        return;
    }

    if (!s_wasTyping) {
        s_wasTyping = true;
        s_gaveUp = false;
        g_localChatAnimApplied.store(false, std::memory_order_relaxed);
        g_chatAnimAttempts.store(0, std::memory_order_relaxed);
        s_lastAttemptMs = 0;
        void* startPed = GetPlayerForChatAnim(playerId);
        const PedAnimDiag start = ReadPedAnimDiag(startPed);
        CrashGuard::FullLog("CHAT ANIM local start id=%u ped=%p state=%u active=%u group=%d anim=%u sync=%u",
            (unsigned)playerId, startPed, start.state, start.active, (int)start.group,
            (unsigned)start.animId, start.sync);
    }

    const uint64_t now = ChatNowMs();
    void* ped = GetPlayerForChatAnim(playerId);
    const PedAnimDiag cur = ReadPedAnimDiag(ped);
    if (g_localChatAnimApplied.load(std::memory_order_relaxed)) {
        if (cur.active != 0) {
            return;
        }
        if (now - s_lastAttemptMs < 1000) {
            return;
        }
        g_localChatAnimApplied.store(false, std::memory_order_relaxed);
    }

    const int attempts = g_chatAnimAttempts.load(std::memory_order_relaxed);
    if (s_gaveUp || attempts >= 20) {
        s_gaveUp = true;
        return;
    }
    if (s_lastAttemptMs != 0 && now - s_lastAttemptMs < 200) {
        return;
    }
    s_lastAttemptMs = now;
    g_chatAnimAttempts.store(attempts + 1, std::memory_order_relaxed);

    const PedAnimDiag before = ReadPedAnimDiag(ped);
    ApplyPlayerChatAnimation(playerId, true);
    const PedAnimDiag after = ReadPedAnimDiag(GetPlayerForChatAnim(playerId));
    const bool ok = after.active != 0;
    if (ok) {
        g_localChatAnimApplied.store(true, std::memory_order_relaxed);
    }
    CrashGuard::FullLog("CHAT ANIM local apply id=%u try=%d ok=%d ped=%p state=%u->%u active=%u->%u group=%d->%d anim=%u->%u sync=%u->%u",
        (unsigned)playerId, attempts + 1, ok ? 1 : 0, ped, before.state, after.state,
        before.active, after.active, (int)before.group, (int)after.group,
        (unsigned)before.animId, (unsigned)after.animId, before.sync, after.sync);
}

void (*orig_KeyboardVisibility)(JNIEnv* env, jclass clazz, jint visible) = nullptr;
void hook_KeyboardVisibility(JNIEnv* env, jclass clazz, jint visible)
{
    if (orig_KeyboardVisibility) {
        orig_KeyboardVisibility(env, clazz, visible);
    }
    CrashGuard::FullLog("KEYBOARD visible=%d", visible ? 1 : 0);
    PlayLocalChatAnimation(visible != 0);
}


void (*orig_CGame__Process)();
void hook_CGame_Process()
{
    if (orig_CGame__Process) orig_CGame__Process();
    hook_CNetGame__ProcessNetwork();
}

void (*orig_CNetGame__ProcessNetwork)();
void hook_CNetGame__ProcessNetwork()
{
    CrashGuard::Tick();
    {   // сообщаем в чат о каждом подавленном сбое (иначе его не видно, а он может быть причиной разрыва соединения)
        static uint32_t s_seenFaults = 0;
        const uint32_t f = CrashGuard::TotalFaults();
        if (f != s_seenFaults) { s_seenFaults = f; CChat::AddDebugMessage("[GUARD] подавлено сбоев: %u", f); }
    }
    struct L { static void Run(void*) { HideDebugCoords(); CNetGame::ProcessNetwork(); InteractionProbeTick(); ChatAnimationTick(); } };
    // Приём пакетов НЕЛЬЗЯ отключать предохранителем: без ProcessNetwork клиент перестаёт читать пакеты сервера,
    // RakNet ловит таймаут (ID_CONNECTION_LOST) и клиент уходит в "Переподключение через 15 секунд...".
    CrashGuard::RunGuarded(&L::Run, nullptr);
    struct R { static void Run(void*) { CNetGame::ReloadTick(); HudButtons::Tick(); } };
    CrashGuard::RunFeature(CrashGuard::FEAT_RELOAD, &R::Run, nullptr);
}

// Замена названия проекта на ClientConfig::ServerName без учёта регистра (Black Russia / BLACK RUSSIA / black russia / BlackRussia / Black_Russia)
static void ReplaceBrandName(std::string& text)
{
    static const char* const kNames[] = { "black russia", "black_russia", "black-russia", "blackrussia", "black  russia" };
    auto lower = [](unsigned char c) { return (char)((c >= 'A' && c <= 'Z') ? c + 32 : c); };
    for (const char* name : kNames) {
        const size_t nl = std::strlen(name);
        size_t i = 0;
        while (i + nl <= text.size()) {
            bool match = true;
            for (size_t k = 0; k < nl; ++k) {
                if (lower((unsigned char)text[i + k]) != name[k]) { match = false; break; }
            }
            if (match) {
                text.replace(i, nl, ClientConfig::ServerName);
                i += std::strlen(ClientConfig::ServerName);
            } else {
                ++i;
            }
        }
    }
}

void (*orig_CChat__AddDebugMessage)(const char* format, ...);
void hook_CChat__AddDebugMessage(const char* format, ...)
{
    if(!orig_CChat__AddDebugMessage) {
        return;
    }
    if(!format) {
        orig_CChat__AddDebugMessage("%s", "");
        return;
    }

    char formatted[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(formatted, sizeof(formatted), format, args);
    va_end(args);

    std::string text = formatted;
    ReplaceBrandName(text);

    const std::string rendered = TextEncoding::ToUtf8(text.data(), text.size());
    orig_CChat__AddDebugMessage("%s", rendered.c_str());
}


bool (*orig_RakClient__IsConnected)(uintptr_t thiz);
bool hook_RakClient__IsConnected(uintptr_t thiz)
{
    (void)thiz;
    return pRakClient && pRakClient->IsConnected();
}

static void SetEngineString(uint8_t* s, const char* text)
{
    const uint32_t len = static_cast<uint32_t>(std::strlen(text));
    if (len > 23) return;
    const uint32_t cap = *reinterpret_cast<uint32_t*>(s + 4) & 0xFFFFFFu;
    char* buf = s[7] ? reinterpret_cast<char*>(s + 8) : *reinterpret_cast<char**>(s + 8);
    if (buf && cap >= len) {
        std::memcpy(buf, text, len + 1);
        *reinterpret_cast<uint32_t*>(s) = len;
        return;
    }
    
    std::memcpy(s + 8, text, len + 1);
    *reinterpret_cast<uint32_t*>(s + 4) = (1u << 24) | 23u;
    *reinterpret_cast<uint32_t*>(s) = len;
}

void HideDebugCoords()
{
    // offset not verified for 16.122; disabled to avoid per-frame missing-offset spam
}

uintptr_t (*orig_ServerItem__FromJson)(const void* json, uint8_t* item);
uintptr_t hook_ServerItem__FromJson(const void* json, uint8_t* item)
{
    const uintptr_t r = orig_ServerItem__FromJson(json, item);
    if (item) SetEngineString(item + 0xE0, ClientConfig::ServerName);
    return r;
}

bool (*orig_RakClient__Connect)(uintptr_t thiz, const char* host, uint16_t serverPort, uint16_t clientPort, int depreciated, const char* password);
bool hook_RakClient__Connect(uintptr_t thiz, const char* host, uint16_t serverPort, uint16_t clientPort, int depreciated, const char* password)
{
    CrashGuard::FullLog("NET Connect hook called thiz=%p host=%s port=%u cport=%u dep=%d pRakClient=%p cfg=%s:%u",
        (void*)thiz, host ? host : "(null)", (unsigned)serverPort, (unsigned)clientPort, depreciated,
        (void*)pRakClient, ClientConfig::ServerHost, (unsigned)ClientConfig::ServerPort);
    if (!pRakClient) {
        CrashGuard::FullLog("NET Connect abort: pRakClient null");
        return false;
    }
    CNetGame::ResetGuiSession();
    CNetGame::SetServerEndpoint(ClientConfig::ServerHost, ClientConfig::ServerPort);
    const bool ok = pRakClient->Connect(ClientConfig::ServerHost, ClientConfig::ServerPort, 0, 0, 5);
    CrashGuard::FullLog("NET Connect result=%d", ok ? 1 : 0);
    return ok;
}

static bool RecodeOutgoingText(RakNet::BitStream* bitStream, bool wideLength, RakNet::BitStream& out)
{
    RakNet::BitStream in(bitStream->GetData(), bitStream->GetNumberOfBytesUsed(), false);
    uint32_t length = 0;
    if (wideLength) {
        if (!in.Read(length)) return false;
    } else {
        uint8_t shortLength = 0;
        if (!in.Read(shortLength)) return false;
        length = shortLength;
    }
    char text[1024];
    if (length > sizeof(text) || !in.Read(text, static_cast<int>(length))) return false;
    const std::string converted = TextEncoding::ToCp1251(text, length);
    const size_t outLength = wideLength ? converted.size() : std::min(converted.size(), size_t(255));
    if (wideLength) out.Write(static_cast<uint32_t>(outLength));
    else out.Write(static_cast<uint8_t>(outLength));
    out.Write(converted.data(), static_cast<int>(outLength));
    return true;
}

bool (*orig_RakClient__RPC)( uintptr_t thiz, int uniqueID, RakNet::BitStream *bitStream, PacketPriority priority, BRPacketReliability reliability, char orderingChannel );
static bool RakClientRpcImpl( uintptr_t thiz, int uniqueID, RakNet::BitStream *bitStream, PacketPriority priority, BRPacketReliability reliability, char orderingChannel )
{
    if (!pRakClient) {
        return false;
    }

    int sampRpcId = ConvertBRIDToSampID(static_cast<BRRpcIds>(uniqueID));
    if (uniqueID != 97) {
        CrashGuard::FullLog("RPC OUT raw=%d samp=%d bits=%d", uniqueID, sampRpcId,
            bitStream ? bitStream->GetNumberOfBitsUsed() : 0);
    }

    if(uniqueID == BR_RPC_ClientInfo) {
        sampRpcId = 97; 
    }
    // Родной клиент сам шлёт RPC 97 {u32 2} (анимация перезарядки на сервере) при взятии оружия/нажатии кнопки.
    // Режем его: наш RPC 97 уходит напрямую через pRakClient только после реальной локальной перезарядки.
    if(ClientConfig::ReloadSuppressNativeRpc && sampRpcId == 97 && bitStream &&
       bitStream->GetNumberOfBitsUsed() >= 32 && bitStream->GetNumberOfBitsUsed() <= 40) {
        uint32_t action = 0;
        memcpy(&action, bitStream->GetData(), 4);
        if(action == 2) {
            HudButtons::OnNativeReloadRpc();      // любой HUD: локально добираем обойму
            if(ClientConfig::ReloadSuppressNativeRpc) return true;
        }
    }
    if(sampRpcId == 97 && bitStream && bitStream->GetNumberOfBitsUsed() >= 32) {
        // диагностика кнопок HUD (в т.ч. кнопка взаимодействия с NPC = action 18): что реально уходит на сервер
        static unsigned int s_actLogged = 0;
        if (s_actLogged < 300u) {
            ++s_actLogged;
            uint32_t action = 0;
            memcpy(&action, bitStream->GetData(), 4);
            CrashGuard::BRLog(ANDROID_LOG_INFO, "BRPlugin", "HUD: отправлено действие RPC97 action=%u (bits=%d)", (unsigned)action, (int)bitStream->GetNumberOfBitsUsed());
        }
    }
    if(sampRpcId == -1) {
        static unsigned int logged = 0;
        if (logged < 64u) {
            ++logged;
        }
    }

    if(sampRpcId != -1) {
        if(sampRpcId == RPC_RequestClass && g_bInitGameProcess) {
            return false;
        }
        
        if ((sampRpcId == RPC_Chat || sampRpcId == RPC_ServerCommand) && bitStream) {
            RakNet::BitStream converted;
            if (RecodeOutgoingText(bitStream, sampRpcId == RPC_ServerCommand, converted)) {
                return pRakClient->RPC(&sampRpcId, &converted, priority, ConvertBRToSampReliability(reliability), orderingChannel, false, UNASSIGNED_NETWORK_ID, nullptr);
            }
        }
        return pRakClient->RPC(&sampRpcId, bitStream, priority, ConvertBRToSampReliability(reliability), orderingChannel, false, UNASSIGNED_NETWORK_ID, nullptr);
    }
    
    return false;
}

bool (*orig_RakClient__Send)( uintptr_t thiz, RakNet::BitStream* bitStream, PacketPriority priority, BRPacketReliability reliability, char orderingChannel );
static bool RakClientSendImpl( uintptr_t thiz, RakNet::BitStream* bitStream, PacketPriority priority, BRPacketReliability reliability, char orderingChannel )
{
    if (!pRakClient || !bitStream) {
        return false;
    }

    const unsigned int bytesUsed = bitStream->GetNumberOfBytesUsed();
    const int bitsUsed = bitStream->GetNumberOfBitsUsed();
    const unsigned char* streamData = bitStream->GetData();
    if (!streamData || bytesUsed == 0 || bitsUsed <= 0) {
        return false;
    }

    RakNet::BitStream bsCopy(const_cast<unsigned char*>(streamData), bytesUsed, false);
    bsCopy.SetWriteOffset(bitsUsed);

    uint8_t pktId = 0;
    if (!bsCopy.Read(pktId)) {
        return false;
    }

    if(pktId == BR_ID_USER_INTERFACE_SYNC) {
        uint16_t guiId = 0;
        uint32_t jsonLen = 0;
        if (!bsCopy.Read(guiId) || !bsCopy.Read(jsonLen)) {
            return false;
        }
        CrashGuard::FullLog("SEND UI SYNC gui=%u len=%u", (unsigned)guiId, (unsigned)jsonLen);

        if (jsonLen == 0) {
            return guiId != 10 && CNetGame::QueueJsonData(guiId, nullptr, 0);
        }
        if(jsonLen > 0) {
            bool queued = false;
            const uint32_t kMaxJsonSize = 1u << 20;
            if (jsonLen > kMaxJsonSize) {
                return false;
            }

            char* buff = new (std::nothrow) char[jsonLen + 1];
            if (!buff) {
                return false;
            }
            if (!bsCopy.Read(buff, jsonLen)) {
                delete[] buff;
                return false;
            }
            buff[jsonLen] = '\0';


            if(guiId == 10) {
                size_t utfCap = static_cast<size_t>(jsonLen) * 3 + 1;
                char* buffGUI = new (std::nothrow) char[utfCap];
                if (!buffGUI) {
                    delete[] buff;
                    return false;
                }
                cp1251_to_utf8(buffGUI, buff, jsonLen);

                const char* dialogJson = nullptr;
                if (nlohmann::json::accept(buff)) {
                    dialogJson = buff;
                } else if (nlohmann::json::accept(buffGUI)) {
                    dialogJson = buffGUI;
                }

                if (dialogJson) {
                    nlohmann::json jsonObj = nlohmann::json::parse(dialogJson, nullptr, false);
                    if (!jsonObj.is_discarded() && jsonObj.is_object()) {
                        const auto btnIt = jsonObj.find("r");
                        const auto listIt = jsonObj.find("l");
                        const auto inputIt = jsonObj.find("i");

                        if (btnIt != jsonObj.end() && btnIt->is_number_integer() &&
                            listIt != jsonObj.end() && listIt->is_number_integer() &&
                            inputIt != jsonObj.end() && inputIt->is_string()) {
                            const int64_t btnValue = btnIt->get<int64_t>();
                            const int64_t listValue = listIt->get<int64_t>();
                            const std::string& input = inputIt->get_ref<const std::string&>();

                            if (btnValue >= 0 && btnValue <= 255 &&
                                listValue >= -32768 && listValue <= 32767 &&
                                input.size() <= 255) {
                                const uint8_t btn = static_cast<uint8_t>(btnValue);
                                const int16_t listInput = static_cast<int16_t>(listValue);
                                const uint8_t inputLen = static_cast<uint8_t>(input.size());
                                RakNet::BitStream bsSend;
                                const uint16_t dialogId = CNetGame::m_nLastSAMPDialogID.load();
                                bsSend.WriteBits((const unsigned char *)&dialogId, 16);
                                bsSend.WriteBits((const unsigned char *)&btn, 8);
                                bsSend.WriteBits((const unsigned char *)&listInput, 16);
                                bsSend.WriteBits((const unsigned char *)&inputLen, 8);
                                bsSend.Write(input.c_str(), inputLen);
                                queued = CNetGame::QueueDialogResponse(bsSend);
                            }
                        }
                    }
                }
                delete[] buffGUI;
            } else {
                
                const bool queued = CNetGame::QueueJsonData(guiId, buff, jsonLen);
                delete[] buff;
                return queued;
            }
            delete[] buff;
            return queued;
        }
    }
	if(pktId == BR_ID_AIM_SYNC) {
		uint8_t pktAimSync = ID_AIM_SYNC;
	    uint8_t aimSyncBuffer[31] = {0};
		if (!bsCopy.ReadBits(aimSyncBuffer, 31 * 8)) {
			return false;
		}
		RakNet::BitStream bsSend;
	    bsSend.WriteBits(&pktAimSync, 8);
	    bsSend.WriteBits(aimSyncBuffer, 31 * 8);
	    return pRakClient->Send(&bsSend, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
	}
	if(pktId == BR_ID_BULLET_SYNC) {
		uint8_t pktBltSync = ID_BULLET_SYNC;
	    uint8_t bltSyncBuffer[40] = {0};
		if (!bsCopy.ReadBits(bltSyncBuffer, 40 * 8)) {
			return false;
		}
		RakNet::BitStream bsSend;
	    bsSend.WriteBits(&pktBltSync, 8);
	    bsSend.WriteBits(bltSyncBuffer, 40 * 8);
	    return pRakClient->Send(&bsSend, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
	}
	if(pktId == BR_ID_PLAYER_SYNC) {
		uint8_t pktPlayerSync = ID_PLAYER_SYNC;
	    BROnFootSyncData data = {};
	    // Основная часть пакета обязательна, хвост (скорость, поверхность, анимация) читаем мягко, как в 16.65:
	    // если хвост короче - поля остаются нулевыми, а пакет НЕ отбрасывается (иначе сервер перестаёт получать
	    // синхронизацию и игрок "уходит в AFK").
	    if (!bsCopy.ReadBits((unsigned char *)&data.lrAnalogLeftStick, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.udAnalogLeftStick, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.wKeys, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.vecPos, 96) ||
			!bsCopy.ReadBits((unsigned char *)&data.quatw, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.quatx, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.quaty, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.quatz, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.health, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.armour, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.byteCurrentWeapon, 8) ||
			!bsCopy.ReadBits((unsigned char *)&data.byteSpecialAction, 8)) {
			return false;
		}
		bsCopy.ReadBits((unsigned char *)&data.vecMoveSpeed, 96);
		bsCopy.ReadBits((unsigned char *)&data.vecSurfOffsets, 96);
		bsCopy.ReadBits((unsigned char *)&data.wSurfInfo, 16);
		bsCopy.ReadBits((unsigned char *)&data.dwAnimation, 32);
		{
			static bool s_chatSyncLogged = false;
			const bool chatTyping = g_chatTyping.load(std::memory_order_relaxed) &&
				CNetGame::GetGameState() == GAMESTATE_CONNECTED;
			if (chatTyping) {
				data.dwAnimation = kChatAnimMagic;
				if (!s_chatSyncLogged) {
					s_chatSyncLogged = true;
					CrashGuard::FullLog("CHAT ANIM outgoing sync magic=%08x", kChatAnimMagic);
				}
			} else if (s_chatSyncLogged) {
				s_chatSyncLogged = false;
				CrashGuard::FullLog("CHAT ANIM outgoing sync restored");
			}
		}
		// "Руки за спиной" (наручники, special action 24) и прочие одиночные скачки special action - фильтр из 16.65
		data.byteSpecialAction = SanitizeSpecialAction(data.byteSpecialAction, true, 0);
	    RakNet::BitStream bsSend;
	    bsSend.WriteBits(&pktPlayerSync, 8);
	    ConvertBROnFootSyncToSampSync(&bsSend, data);
	    return pRakClient->Send(&bsSend, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
	}
	if(pktId == BR_ID_VEHICLE_SYNC) {
		uint8_t pktVehicleSync = ID_VEHICLE_SYNC;
	    BRInCarSyncData data = {};
	    if (!bsCopy.ReadBits((unsigned char *)&data.VehicleID, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.lrAnalogLeftStick, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.udAnalogLeftStick, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.wKeys, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.quatw, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.quatx, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.quaty, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.quatz, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.vecPos.x, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.vecPos.y, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.vecPos.z, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.vecMoveSpeed.x, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.vecMoveSpeed.y, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.vecMoveSpeed.z, 32) ||
			!bsCopy.ReadBits((unsigned char *)&data.fCarHealth, 32)) {
			return false;
		}
		// хвост (здоровье/броня игрока, оружие, сирена, шасси, прицеп) - мягко, как в 16.65
		bsCopy.ReadBits((unsigned char *)&data.playerHealth, 16);
		bsCopy.ReadBits((unsigned char *)&data.playerArmour, 16);
		bsCopy.ReadBits((unsigned char *)&data.byteCurrentWeapon, 8);
		bsCopy.ReadBits((unsigned char *)&data.byteSirenOn, 8);
		bsCopy.ReadBits((unsigned char *)&data.byteLandingGearState, 8);
		bsCopy.ReadBits((unsigned char *)&data.TrailerID, 16);
		CNetGame::SetCurrentVehicle(data.VehicleID);
		static float lastHealth[2000] = {0};
    	if(data.VehicleID < 2000) {
			if(lastHealth[data.VehicleID] != data.fCarHealth) {
				lastHealth[data.VehicleID] = data.fCarHealth;
			}
    	}

        RakNet::BitStream bsSend;
        bsSend.WriteBits(&pktVehicleSync, 8);
        ConvertBRInCarSyncToSampSync(&bsSend, data);
        return pRakClient->Send(&bsSend, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
    }
	// 27 байт с неизвестным id - это passenger-sync со сдвинутым id (как в 16.65)
	const bool brKnownId = (pktId == BR_ID_USER_INTERFACE_SYNC || pktId == BR_ID_AIM_SYNC ||
	                        pktId == BR_ID_BULLET_SYNC || pktId == BR_ID_PLAYER_SYNC ||
	                        pktId == BR_ID_VEHICLE_SYNC || pktId == BR_ID_PASSENGER_SYNC);
	if(pktId == BR_ID_PASSENGER_SYNC || (!brKnownId && bytesUsed == 27)) {
		uint8_t pktPassengerSync = ID_PASSENGER_SYNC;
		BRPassengerSyncData data = {};
		if (!bsCopy.ReadBits((unsigned char *)&data.VehicleID, 16)) {
			return false;
		}
		uint8_t seatAndDriveBy = 0;
		if (!bsCopy.ReadBits((unsigned char *)&seatAndDriveBy, 8)) {
			return false;
		}
		CNetGame::SetCurrentVehicle(data.VehicleID);
		data.byteSeatFlags = (seatAndDriveBy & 0x7F);
		data.byteDriveBy = ((seatAndDriveBy >> 7) & 0x01);
		{
			// Фикс из 16.65: пока клиент ещё не определил место (seat flags == 0), пакеты не шлём (до 45 штук),
			// потом принудительно ставим 1. Иначе сервер видит игрока в машине без места - "AFK"/пустая поза.
			static int s_zeroCnt = 0; static int s_zeroVeh = -1;
			if (data.byteSeatFlags == 0) {
				if (s_zeroVeh != (int)data.VehicleID) { s_zeroVeh = data.VehicleID; s_zeroCnt = 0; }
				if (s_zeroCnt < 45) { s_zeroCnt++; return false; }
				data.byteSeatFlags = 1;
			} else { s_zeroCnt = 0; s_zeroVeh = -1; }
		}
		if (!bsCopy.ReadBits((unsigned char *)&data.byteCurrentWeapon, 8) ||
			!bsCopy.ReadBits((unsigned char *)&data.playerHealth, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.playerArmour, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.lrAnalog, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.udAnalog, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.wKeys, 16) ||
			!bsCopy.ReadBits((unsigned char *)&data.vecPos, 96)) {
			return false;
		}
		RakNet::BitStream bsSend;
	    bsSend.WriteBits(&pktPassengerSync, 8);
	    ConvertBRPassengerSyncToSampSync(&bsSend, data);
	    return pRakClient->Send(&bsSend, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
	}
	if(pktId == BR_ID_UNOCCUPIED_SYNC) {
		constexpr unsigned int kPacketBytes = 68;
		constexpr int kPacketBits = kPacketBytes * 8;
		constexpr uint16_t kMaxVehicleId = 1999;
		if (bytesUsed != kPacketBytes || bitsUsed != kPacketBits) {
			return false;
		}

		BRUnoccupiedSyncData data = {};
		if (!bsCopy.Read(data.VehicleID) || !bsCopy.Read(data.byteSeatID) ||
			!bsCopy.Read(data.vecRoll.x) || !bsCopy.Read(data.vecRoll.y) || !bsCopy.Read(data.vecRoll.z) ||
			!bsCopy.Read(data.vecDirection.x) || !bsCopy.Read(data.vecDirection.y) || !bsCopy.Read(data.vecDirection.z) ||
			!bsCopy.Read(data.vecPos.x) || !bsCopy.Read(data.vecPos.y) || !bsCopy.Read(data.vecPos.z) ||
			!bsCopy.Read(data.vecMoveSpeed.x) || !bsCopy.Read(data.vecMoveSpeed.y) || !bsCopy.Read(data.vecMoveSpeed.z) ||
			!bsCopy.Read(data.vecTurnSpeed.x) || !bsCopy.Read(data.vecTurnSpeed.y) || !bsCopy.Read(data.vecTurnSpeed.z) ||
			!bsCopy.Read(data.fHealth)) {
			return false;
		}

		const auto finiteVector = [](const CVector& vec) {
			return std::isfinite(vec.x) && std::isfinite(vec.y) && std::isfinite(vec.z);
		};
		if (data.VehicleID == 0 || data.VehicleID > kMaxVehicleId || data.byteSeatID > 7 ||
			!finiteVector(data.vecRoll) || !finiteVector(data.vecDirection) ||
			!finiteVector(data.vecPos) || !finiteVector(data.vecMoveSpeed) ||
			!finiteVector(data.vecTurnSpeed) || !std::isfinite(data.fHealth)) {
			return false;
		}

		const uint8_t packetId = ID_UNOCCUPIED_SYNC;
		RakNet::BitStream bsSend;
		bsSend.Write(packetId);
		bsSend.Write(data.VehicleID);
		bsSend.Write(data.byteSeatID);
		bsSend.Write(data.vecRoll.x); bsSend.Write(data.vecRoll.y); bsSend.Write(data.vecRoll.z);
		bsSend.Write(data.vecDirection.x); bsSend.Write(data.vecDirection.y); bsSend.Write(data.vecDirection.z);
		bsSend.Write(data.vecPos.x); bsSend.Write(data.vecPos.y); bsSend.Write(data.vecPos.z);
		bsSend.Write(data.vecMoveSpeed.x); bsSend.Write(data.vecMoveSpeed.y); bsSend.Write(data.vecMoveSpeed.z);
		bsSend.Write(data.vecTurnSpeed.x); bsSend.Write(data.vecTurnSpeed.y); bsSend.Write(data.vecTurnSpeed.z);
		bsSend.Write(data.fHealth);
		return pRakClient->Send(&bsSend, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
	}
	
	if(pktId == BR_ID_TRAILER_SYNC || pktId == BR_ID_SPECTATOR_SYNC || pktId == BR_ID_WEAPONS_UPDATE) {
		const unsigned int payload = bytesUsed - 1;
		uint8_t sampId = ID_TRAILER_SYNC;
		bool valid = bitsUsed == static_cast<int>(bytesUsed * 8);
		if(pktId == BR_ID_TRAILER_SYNC) {
			valid = valid && payload == 54;
		} else if(pktId == BR_ID_SPECTATOR_SYNC) {
			sampId = ID_SPECTATOR_SYNC;
			valid = valid && payload == 18;
		} else {
			sampId = ID_WEAPONS_UPDATE;
			valid = valid && payload >= 4 && (payload - 4) % 4 == 0 && (payload - 4) / 4 <= 13;
		}
		if(!valid) {
			return false;
		}
		if(pktId == BR_ID_TRAILER_SYNC) {
			float values[13] = {};
			std::memcpy(values, streamData + 3, sizeof(values));
			for(float value : values) {
				if(!std::isfinite(value)) return false;
			}
		}
		RakNet::BitStream bsSend;
		bsSend.Write(sampId);
		bsSend.Write(reinterpret_cast<const char*>(streamData + 1), payload);
		return pRakClient->Send(&bsSend, HIGH_PRIORITY,
			pktId == BR_ID_WEAPONS_UPDATE ? RELIABLE : UNRELIABLE_SEQUENCED, 0);
	}

	static uint8_t reported[256] = {};
	if (!reported[pktId]) {
		reported[pktId] = 1;
	}
	return false;
}


namespace {
struct NetCall { uintptr_t thiz; int id; RakNet::BitStream* bs; PacketPriority pr; BRPacketReliability rel; char ch; bool result; };
void RpcRun(void* a)  { auto* c = static_cast<NetCall*>(a);
    if (HudButtons::DebugWindowActive() && c->bs) {
        const unsigned n = c->bs->GetNumberOfBytesUsed() < 48 ? c->bs->GetNumberOfBytesUsed() : 48;
        char hex[48 * 3 + 1] = {};
        const unsigned char* d = c->bs->GetData();
        for (unsigned i = 0; i < n; ++i) snprintf(hex + i * 3, 4, "%02X ", d[i]);
        CrashGuard::BRLog(ANDROID_LOG_INFO, "BRPlugin", "HudRpc: br=%d samp=%d bits=%u bytes=%s", c->id,
                            ConvertBRIDToSampID(static_cast<BRRpcIds>(c->id)), (unsigned)c->bs->GetNumberOfBitsUsed(), hex);
    }
    c->result = RakClientRpcImpl(c->thiz, c->id, c->bs, c->pr, c->rel, c->ch); }
void SendRun(void* a) { auto* c = static_cast<NetCall*>(a); c->result = RakClientSendImpl(c->thiz, c->bs, c->pr, c->rel, c->ch); }
}

bool hook_RakClient__RPC( uintptr_t thiz, int uniqueID, RakNet::BitStream *bitStream, PacketPriority priority, BRPacketReliability reliability, char orderingChannel )
{
    NetCall c { thiz, uniqueID, bitStream, priority, reliability, orderingChannel, false };
    CrashGuard::RunGuarded(RpcRun, &c);
    return c.result;
}

bool hook_RakClient__Send( uintptr_t thiz, RakNet::BitStream* bitStream, PacketPriority priority, BRPacketReliability reliability, char orderingChannel )
{
    NetCall c { thiz, 0, bitStream, priority, reliability, orderingChannel, false };
    CrashGuard::RunGuarded(SendRun, &c);
    return c.result;
}
