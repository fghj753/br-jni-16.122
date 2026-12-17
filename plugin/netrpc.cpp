#include "game/crash_guard.h"
// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist

#include "netrpc.h"
#include "xorstr.h"

#include "plugin.h"
#include "common.h"
#include "../client_config.h"
#include "netgame.h"
#include "game/chat.h"
#include "text_encoding.h"
#include "textdraw_protocol.h"
#include "vendor/RakNet/StringCompressor.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <android/log.h>

extern RakClientInterface* pRakClient;

namespace
{
    void OrBlockedRpc(RPCParameters* p)
    {
        static unsigned int logged = 0;
        if (logged < 64u) {
            ++logged;
        }
    }

#if !defined(__aarch64__)
    
    struct GameRpcPair { uintptr_t arm64; uintptr_t arm32; };
    const GameRpcPair kGameRpc32[] = {
        {0xB1A500, 0xDE16FD}, 
        {0x174388C, 0xDE1C59}, 
        {0x174396C, 0xDE1D8D}, 
        {0x1743B08, 0xDE1E1D}, 
        {0x1743CD0, 0xDE1F5D}, 
        {0x1743CD0, 0xDE1F81}, 
        {0x1743DFC, 0xDE22F1}, 
        {0x1744354, 0xDE2551}, 
        {0x174565C, 0xDE3B71}, 
        {0x1746568, 0xDE47C1}, // WorldVehicleRemove (нативный обработчик: читает u16 и вызывает CNetVehiclePool::Delete)
        {0x1746628, 0xDE4849}, 
        {0xB03660, 0xDE4905}, 
        {0x17468B8, 0xDE499D}, 
        {0x17468B8, 0xDE4A25}, 
        {0x1746B04, 0xDE4BAD}, 
        {0x1746C58, 0xDE4C35}, 
        {0x1746C58, 0xDE4CC1}, 
        {0x1746E74, 0xDE4E3D}, 
        {0x1746E74, 0xDE4EB1}, 
        {0x1747218, 0xDE4FFD}, 
        {0x1747358, 0xDE50E1}, 
        {0x17473F0, 0xDE5151}, 
        {0x17478A0, 0xDE5521}, 
        {0x1747B1C, 0xDE57E5}, 
        {0x1747CB4, 0xDE5861}, 
        {0x1747D88, 0xDE5921}, 
        {0x1747E34, 0xDE5A49}, 
        {0x1748094, 0xDE5B4D}, 
        {0x1748188, 0xDE5BED}, 
        {0x1748188, 0xDE5C7D}, 
        {0x174832C, 0xDE5D51}, 
        {0x1748A48, 0xDE63CD}, 
        {0x1748A48, 0xDE63F9}, 
        {0x1748A48, 0xDE6489}, 
        {0x17488B8, 0xDE64FD}, 
        {0x1748DEC, 0xDE6571}, 
        {0x1748DEC, 0xDE65FD}, 
        {0x17488B8, 0xDE6675}, 
        {0x17488B8, 0xDE6689}, 
        {0x1749024, 0xDE6721}, 
        {0x1749024, 0xDE678D}, 
        {0x17491BC, 0xDE6821}, 
        {0x1749300, 0xDE68E5}, 
        {0x1749444, 0xDE698D}, 
        {0x1749444, 0xDE6A2D}, 
        {0x1749600, 0xDE6AD5}, 
        {0x17496A0, 0xDE6C91}, 
        {0x17496A0, 0xDE6D09}, 
        {0x1749A1C, 0xDE6D7D}, 
        {0x1749A1C, 0xDE6E0D}, 
        {0x1749C54, 0xDE6EE5}, 
        {0x1749A30, 0xDE6FF9}, 
        {0x1749A30, 0xDE7069}, 
        {0x1749F14, 0xDE7101}, 
        {0x174A06C, 0xDE7191}, 
        {0x174A16C, 0xDE7295}, 
        {0xBB3250, 0xDE73BD}, 
        {0xB755B4, 0xDE7469}, 
        {0x174A4F0, 0xDE757D}, 
        {0x174A4F0, 0xDE765D}, 
        {0x174A4F0, 0xDE7701}, 
        {0x174A4F0, 0xDE77E5}, 
        {0x174A4F0, 0xDE7891}, 
        {0x174BC24, 0xDE8A61}, 
        {0x174BC24, 0xDE8C71}, 
        {0x174BC24, 0xDE8D49}, 
        {0x174BC24, 0xDE8DD1}, 
        {0x163CE90, 0xDE985D}, 
        {0x163CF64, 0xDE98DD}, 
        {0x163D074, 0xDE998D}, 
        {0x163D184, 0xDE9A3D}, 
        {0x163D28C, 0xDE9AE9}, 
        {0x174D904, 0xDE9FA5}, 
        {0x174E28C, 0xDEA6ED}, 
        {0x174E454, 0xDEA7D1}, 
        {0x174E608, 0xDEA981}, 
        {0xBD9C70, 0xDEAF01}, 
        {0x163F41C, 0xDEB36D}, 
        {0x163F564, 0xDEB455}, 
        {0x163FA84, 0xDEB831}, 
        {0x163FBA4, 0xDEB8FD}, 
        {0x163FD60, 0xDEBA31}, 
        {0x163FDD4, 0xDEBA81}, 
        {0x1640004, 0xDEBBF1}, 
        {0x1640078, 0xDEBC41}, 
        {0x164026C, 0xDEBD81}, 
        {0x1640364, 0xDEBE31}, 
        {0x1641204, 0xDECC21}, 
        {0x1641354, 0xDECD0D}, 
        {0x1641D58, 0xDED459}, 
        {0x16423A8, 0xDED961}, 
        {0x17568C8, 0xDF1411}, 
        {0x1756B78, 0xDF1671}, 
        {0x1756EC0, 0xDF17E1}, 
        {0x1756EC0, 0xDF18B1}, 
        {0x1756FF0, 0xDF192D}, 
        {0x1756FF0, 0xDF19B9}, 
        {0x1756FF0, 0xDF1A35}, 
        {0x17573E0, 0xDF1B71}, 
        {0x1757430, 0xDF1C41}, 
        {0x1757654, 0xDF1CD9}, 
        {0x1757654, 0xDF1D61}, 
        {0x1757654, 0xDF1E05}, 
    };
#endif

    uintptr_t OrGameRpc(uintptr_t offset)
    {
#if !defined(__aarch64__)
        uintptr_t mapped = 0;
        for (const GameRpcPair& pair : kGameRpc32) {
            if (pair.arm64 == offset) { mapped = pair.arm32; break; }
        }
        offset = mapped;
#endif
        return offset ? CGameAPI::m_address + offset : reinterpret_cast<uintptr_t>(&OrBlockedRpc);
    }

    bool RecodeText8(RakNet::BitStream& in, RakNet::BitStream& out)
    {
        uint8_t length = 0;
        char buffer[256];
        if (!in.Read(length) || !in.Read(buffer, length)) {
            return false;
        }
        const std::string utf = TextEncoding::ToUtf8(buffer, length);
        const size_t utfLength = TextEncoding::Utf8PrefixBytes(utf, 255);
        out.Write(static_cast<uint8_t>(utfLength));
        out.Write(utf.data(), static_cast<int>(utfLength));
        return true;
    }

    bool RecodeCompressedText(RakNet::BitStream& in, RakNet::BitStream& out, int maxChars)
    {
        char text[8193];
        if (maxChars > 8192) maxChars = 8192;
        text[0] = '\0';
        if (!StringCompressor::Instance()->DecodeString(text, maxChars, &in)) {
            return false;
        }
        const std::string utf = TextEncoding::ToUtf8(text, std::strlen(text));
        const size_t utfLength = TextEncoding::Utf8PrefixBytes(utf, 16384u);
        out.Write(static_cast<uint32_t>(utfLength));
        out.Write(utf.data(), static_cast<int>(utfLength));
        return true;
    }

    void CallWithPayload(RPCParameters* p, RakNet::BitStream& out, uintptr_t offset)
    {
        RPCParameters converted = *p;
        converted.input = out.GetData();
        converted.numberOfBitsOfData = out.GetNumberOfBitsUsed();
        reinterpret_cast<void(*)(RPCParameters*)>(OrGameRpc(offset))(&converted);
    }

    void DialogToNewClient(RPCParameters* p, uintptr_t offset)
    {
        if (!p || !p->input || p->numberOfBitsOfData < 40u) {
            return;
        }
        RakNet::BitStream in(p->input, (p->numberOfBitsOfData + 7u) / 8u, false);
        RakNet::BitStream out;
        uint16_t dialogId = 0;
        uint8_t style = 0;
        if (!in.Read(dialogId) || !in.Read(style)) {
            return;
        }
        out.Write(dialogId);
        out.Write(style);
        for (int i = 0; i < 3; ++i) {
            if (!RecodeText8(in, out)) {
                return;
            }
        }
        bool textOk = false;
        if (in.GetNumberOfUnreadBits() >= 32) {
            const int savedOffset = in.GetReadOffset();
            uint32_t rawLength = 0;
            if (in.Read(rawLength) && rawLength <= 8192u && rawLength * 8u <= static_cast<uint32_t>(in.GetNumberOfUnreadBits())) {
                char rawText[8193] = {};
                if (in.Read(rawText, static_cast<int>(rawLength))) {
                    const std::string utf = TextEncoding::ToUtf8(rawText, rawLength);
                    out.Write(static_cast<uint32_t>(utf.size()));
                    out.Write(utf.data(), static_cast<int>(utf.size()));
                    textOk = true;
                }
            }
            if (!textOk) {
                in.SetReadOffset(savedOffset);
            }
        }
        if (!textOk && !RecodeCompressedText(in, out, 8192)) {
            return;
        }
        CallWithPayload(p, out, offset);
    }

    void ClientMessageNew(RPCParameters* p)
    {
        if (!p || !p->input || p->numberOfBitsOfData < 64u) {
            return;
        }
        RakNet::BitStream in(p->input, (p->numberOfBitsOfData + 7u) / 8u, false);
        uint32_t color = 0, length = 0;
        char text[4097];
        if (!in.Read(color) || !in.Read(length) || length > 4096u || !in.Read(text, static_cast<int>(length))) {
            return;
        }
        const std::string utf = TextEncoding::ToUtf8(text, length);
        RakNet::BitStream out;
        out.Write(color);
        out.Write(static_cast<uint32_t>(utf.size()));
        out.Write(utf.data(), static_cast<int>(utf.size()));
        CallWithPayload(p, out, 0x179A27C);
    }

    void ChatBubbleNew(RPCParameters* p)
    {
        constexpr unsigned int kFixedBytes = 14u;
        if (!p || !p->input || p->numberOfBitsOfData < (kFixedBytes + 1u) * 8u) {
            return;
        }
        RakNet::BitStream in(p->input, (p->numberOfBitsOfData + 7u) / 8u, false);
        RakNet::BitStream out;
        out.Write(reinterpret_cast<const char*>(p->input), kFixedBytes);
        in.SetReadOffset(kFixedBytes * 8u);
        if (!RecodeText8(in, out)) {
            return;
        }
        CallWithPayload(p, out, 0x17A5974);
    }

    void GameTextNew(RPCParameters* p)
    {
        if (!p || !p->input || p->numberOfBitsOfData < 96u) {
            return;
        }
        RakNet::BitStream in(p->input, (p->numberOfBitsOfData + 7u) / 8u, false);
        int32_t style = 0, time = 0;
        uint32_t length = 0;
        char text[1025];
        if (!in.Read(style) || !in.Read(time) || !in.Read(length) || length > 1024u ||
            !in.Read(text, static_cast<int>(length))) {
            return;
        }
        const std::string utf = TextEncoding::ToUtf8(text, length);
        RakNet::BitStream out;
        out.Write(style);
        out.Write(time);
        out.Write(static_cast<uint32_t>(utf.size()));
        out.Write(utf.data(), static_cast<int>(utf.size()));
        CallWithPayload(p, out, 0x17A17F4);
    }

    void ShowDialogNew(RPCParameters* p) {
        CrashGuard::FullLog("DIALOG SAMP received bits=%u", p ? p->numberOfBitsOfData : 0u);
        DialogToNewClient(p, 0x17A5AB8);
    }
    void ShowDialogExNew(RPCParameters* p) {
        CrashGuard::FullLog("DIALOG EX received bits=%u", p ? p->numberOfBitsOfData : 0u);
        DialogToNewClient(p, 0x17A61F0);
    }

    void Create3DTextLabelNew(RPCParameters* p)
    {
        constexpr unsigned int kFixedBytes = 27u;
        RakNet::BitStream in(p->input, (p->numberOfBitsOfData + 7u) / 8u, false);
        RakNet::BitStream out;
        out.Write(reinterpret_cast<const char*>(p->input), kFixedBytes);
        in.SetReadOffset(kFixedBytes * 8u);
        if (!RecodeCompressedText(in, out, 1024)) {
            return;
        }
        CallWithPayload(p, out, 0x179E684);
    }
}

namespace
{
    uint16_t ReadLE16(const unsigned char* data)
    {
        return static_cast<uint16_t>(data[0]) |
            static_cast<uint16_t>(static_cast<uint16_t>(data[1]) << 8u);
    }

    void SafeCreate3DTextLabel(RPCParameters* p)
    {
        constexpr unsigned int kFixedBits = 216u;
        constexpr unsigned int kMaxPacketBytes = 8192u;
        constexpr uint16_t kMaxLabelId = 3551u;
        constexpr uint16_t kMaxPlayerId = 1503u;
        constexpr uint16_t kMaxVehicleId = 1999u;
        constexpr uint16_t kInvalidId = 0xFFFFu;

        const unsigned int bits = p ? p->numberOfBitsOfData : 0u;
        const uint64_t bytes64 = (static_cast<uint64_t>(bits) + 7u) / 8u;
        if (!p || !p->input || bits <= kFixedBits || bytes64 > kMaxPacketBytes) {
            return;
        }
        const unsigned int bytes = static_cast<unsigned int>(bytes64);

        const uint16_t labelId = ReadLE16(p->input);
        const uint8_t useLOS = p->input[22];
        const uint16_t attachedPlayer = ReadLE16(p->input + 23);
        const uint16_t attachedVehicle = ReadLE16(p->input + 25);
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float drawDistance = 0.0f;
        std::memcpy(&x, p->input + 6, sizeof(x));
        std::memcpy(&y, p->input + 10, sizeof(y));
        std::memcpy(&z, p->input + 14, sizeof(z));
        std::memcpy(&drawDistance, p->input + 18, sizeof(drawDistance));

        const bool validPlayer = attachedPlayer == kInvalidId || attachedPlayer <= kMaxPlayerId;
        const bool validVehicle = attachedVehicle == kInvalidId || attachedVehicle <= kMaxVehicleId;
        if (labelId > kMaxLabelId || useLOS > 1u || !validPlayer || !validVehicle ||
            !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
            !std::isfinite(drawDistance)) {
            return;
        }

        RakNet::BitStream check(p->input, bytes, false);
        check.SetWriteOffset(bits);
        check.SetReadOffset(kFixedBits);
        uint16_t encodedTextBits = 0;
        if (!check.ReadCompressed(encodedTextBits) ||
            check.GetNumberOfUnreadBits() < static_cast<int>(encodedTextBits)) {
            return;
        }

        Create3DTextLabelNew(p);
    }

    // Удаление транспорта (DestroyVehicle на сервере -> RPC 165). Раньше RPC блокировался, и выгруженное ТС
    // оставалось у клиента. Теперь вызывается нативный обработчик игры (arm64 0x1746568 / arm32 0xDE47C0):
    // он читает u16 id и вызывает CNetVehiclePool::Delete(pool, id). Вызов под защитой от краша,
    // во входной буфер добавляется запасной байт (нативный BitStream создаётся с byteCount+1).
    void SafeWorldVehicleRemove(RPCParameters* p)
    {
        const unsigned int bits = p ? p->numberOfBitsOfData : 0;
        const unsigned int bytes = (bits + 7u) / 8u;
        if (!p || !p->input || bytes < 2u || bytes > 64u) {
            return;
        }
        const uint16_t vehicleId = static_cast<uint16_t>(p->input[0]) |
            static_cast<uint16_t>(static_cast<uint16_t>(p->input[1]) << 8u);
        if (vehicleId == 0 || vehicleId >= 2000u) {
            return;
        }
        struct Ctx { RPCParameters params; unsigned char buf[72]; } ctx;
        std::memset(ctx.buf, 0, sizeof(ctx.buf));
        std::memcpy(ctx.buf, p->input, bytes);
        ctx.params = *p;
        ctx.params.input = ctx.buf;
        ctx.params.numberOfBitsOfData = bits;
        const uintptr_t handler = OrGameRpc(0x0);
        if (!handler || handler == reinterpret_cast<uintptr_t>(&OrBlockedRpc)) {
            return;
        }
        struct Run { static void Do(void* a) {
            Ctx* c = static_cast<Ctx*>(a);
            reinterpret_cast<void(*)(RPCParameters*)>(OrGameRpc(0x0))(&c->params);
        } };
        if (!CrashGuard::RunGuarded(&Run::Do, &ctx)) {
            CrashGuard::BRLog(ANDROID_LOG_ERROR, "BRPlugin", "WorldVehicleRemove(%u): сбой подавлен", (unsigned)vehicleId);
        }
    }

    // ---- Проба id кнопки взаимодействия ----
    // 16.116: видимость HUD-кнопок задаёт 64-битная маска (singleton+0x400), нативная ветка RPC 168/подтип 2 выставляет бит id
    // (0x1753BF0). Биты, которые реально читает код HUD: 1,3,4,8,11,18,22,23,25,26,30; 18 = радио (проверено на устройстве).
    // Режим пробы по очереди показывает кандидатов и пишет id в чат - по нему определяется id кнопки взаимодействия.
    const uint8_t kProbeIds[] = { 1, 3, 4, 8, 11, 22, 23, 25, 26, 30 };
    struct ProbeState { bool active = false; int idx = -1; int64_t nextMs = 0; RPCParameters params; } g_probe;

    int64_t ProbeNowMs() { timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return int64_t(ts.tv_sec) * 1000 + ts.tv_nsec / 1000000; }

    void SendInteractionList(const RPCParameters& tmpl, int id, bool show)
    {
        uint8_t buf[3] = { 2, 1, static_cast<uint8_t>(show ? (id & 0x7F) : -(id & 0x7F)) };
        RPCParameters q = tmpl;
        q.input = buf;
        q.numberOfBitsOfData = 24u;
        reinterpret_cast<void(*)(RPCParameters*)>(OrGameRpc(0x17A9F00))(&q);
    }

    // RPC 168 (ScrCommonStuff): sub 2 = окно/кнопка взаимодействия (кнопка NPC), обрабатывает нативный клиент (0x16423A8).
    // 16.116: нативный разбор подтипа 2 = [u8 count][count x u8 item]; item - знаковый байт: +id показать кнопку id, -id скрыть
    // (0x1753BF0), после списка показывается окно HUD. Короткая форма 16.65 {2, toggle} без списка кнопку не создаёт
    // (toggle=1 - пустое окно, toggle=0 вообще ничего не делает). Поэтому короткую форму превращаем в {2, 1, +-id}.
    void CommonStuffLogged(RPCParameters* p)
    {
        auto native = reinterpret_cast<void(*)(RPCParameters*)>(OrGameRpc(0x17A9F00));
        if (p && p->input && p->numberOfBitsOfData == 16u && p->input[0] == 2) {
            const unsigned toggle = p->input[1];
            static unsigned int s_logged = 0;
            if (s_logged < 100u) {
                ++s_logged;
                CrashGuard::BRLog(ANDROID_LOG_INFO, "BRPlugin", "HUD: RPC168 окно взаимодействия toggle=%u%s", toggle,
                                  ClientConfig::InteractionConvertShortForm ? " -> список кнопок" : "");
            }
            if (ClientConfig::InteractionConvertShortForm) {
                if (ClientConfig::InteractionProbe) {
                    if (toggle) {
                        g_probe.params = *p;
                        g_probe.active = true;
                        g_probe.idx = -1;
                        g_probe.nextMs = 0;
                        CChat::AddDebugMessage("[HUD] проба кнопки взаимодействия: стойте у NPC, id меняется раз в 3 с");
                    } else if (g_probe.active) {
                        if (g_probe.idx >= 0) SendInteractionList(g_probe.params, kProbeIds[g_probe.idx], false);
                        g_probe.active = false;
                    }
                    return;
                }
                const int id = static_cast<int>(ClientConfig::InteractionButtonId) & 0x7F;
                uint8_t buf[3] = { 2, 1, static_cast<uint8_t>(toggle ? id : -id) };
                RPCParameters q = *p;
                q.input = buf;
                q.numberOfBitsOfData = 24u;
                native(&q);
                return;
            }
        }
        native(p);
    }

    void SafeWorldPlayerRemove(RPCParameters* p)
    {
        const unsigned int bits = p ? p->numberOfBitsOfData : 0;
        const unsigned int bytes = (bits + 7u) / 8u;
        if (!p || !p->input || bytes < 2u) {
            return;
        }

        const uint16_t playerId = static_cast<uint16_t>(p->input[0]) |
            static_cast<uint16_t>(static_cast<uint16_t>(p->input[1]) << 8u);
        if (playerId >= 1504u) {
            return;
        }

        CPlayerPool* pool = CNetGame::GetPlayerPool();
        CRemotePlayer* remotePlayer = pool ? pool->GetAt(playerId) : nullptr;
        if (pool && !remotePlayer) {
            return;
        }
        if (remotePlayer && !remotePlayer->m_pPlayerPed) {
            return;
        }

        reinterpret_cast<void(*)(RPCParameters*)>(OrGameRpc(0x179A85C))(p);
    }
}

namespace
{
    void TraceAndCall(const char* name, uintptr_t offset, RPCParameters* params)
    {
        (void)name;
        reinterpret_cast<void(*)(RPCParameters*)>(OrGameRpc(offset))(params);
    }

    void InitGameNew(RPCParameters* p)
    {
        using Handler = void(*)(RPCParameters*);
        const Handler handler = reinterpret_cast<Handler>(OrGameRpc(0x17998B4u));
        if (!p || !handler) {
            return;
        }

        CChat::AddDebugMessage("[TD] InitGame RPC received, bits=%u",
            p ? p->numberOfBitsOfData : 0u);
        CrashGuard::BRLog(ANDROID_LOG_INFO, "BRTextDraw", "InitGame RPC received");
        FixBrokenRPC(RPC_InitGame, p, handler);
    }

    void TraceAddGangZone(RPCParameters* p)    { TraceAndCall("AddGangZone", 0x17AF7B8, p); }
    void TraceFlashGangZone(RPCParameters* p)  { TraceAndCall("FlashGangZone", 0x17AF9C0, p); }
    void TraceWorldVehicleAdd(RPCParameters* p)
    {
        reinterpret_cast<void(*)(RPCParameters*)>(OrGameRpc(0x179CDD4))(p);
    }

}

namespace
{
    using TextDrawConverter = bool (*)(const std::uint8_t*, std::uint32_t, std::vector<std::uint8_t>&);

    void AdaptTextDraw(const char* operation, uintptr_t offset, RPCParameters* params,
                       TextDrawConverter convert)
    {
        std::vector<std::uint8_t> payload;
        if (!params || !convert(params->input, params->numberOfBitsOfData, payload)) {
            static unsigned int rejected = 0;
            if (rejected++ < 16u)
                CrashGuard::BRLog(ANDROID_LOG_WARN, "BRTextDraw", "Reject %s: bits=%u",
                    operation, params ? params->numberOfBitsOfData : 0u);
            return;
        }
        const uintptr_t handler = OrGameRpc(offset);
        if (!handler) return;
        const auto logicalBits = static_cast<unsigned int>(payload.size() * 8u);
        payload.push_back(0); // guard for the native BitStream's byteCount+1 constructor
        RPCParameters converted = *params;
        converted.input = payload.data();
        converted.numberOfBitsOfData = logicalBits;
        reinterpret_cast<void (*)(RPCParameters*)>(handler)(&converted);
    }

    void ShowTextDrawSamp(RPCParameters* p) {
        AdaptTextDraw("show", 0x179EF58u, p, TextDrawProtocol::Show);
    }
    void HideTextDrawSamp(RPCParameters* p) {
        AdaptTextDraw("hide", 0x179F25Cu, p, TextDrawProtocol::Hide);
    }
    void EditTextDrawSamp(RPCParameters* p) {
        AdaptTextDraw("edit", 0x179F328u, p, TextDrawProtocol::Edit);
    }
    void SelectTextDrawSamp(RPCParameters* p) {
        AdaptTextDraw("select", 0x179F438u, p, TextDrawProtocol::Select);
    }
}

namespace
{
    int g_rpcMaxHealth = 210;            
    int g_rpcMaxArmour = 211;            
    int g_rpcVehicleNitro = 217;         
    int g_rpcEntityOutline = 212;        
    int g_rpcRadioStream = 213;          
    int g_rpcUpdateLabel = 214;          
    int g_rpcActorAttachedObject = 215;  
    int g_rpcDialogEx = 216;
    int g_rpcInitGameBR = BR_RPC_InitGame;

    uintptr_t GameHandler(uintptr_t arm32_thumb, uintptr_t arm64)
    {
        (void)arm32_thumb;
        return OrGameRpc(arm64);
    }
    
    void DamageVehicleToGame(RPCParameters* p)
    {
        if (!p || !p->input || p->numberOfBitsOfData < 96u) {
            return;
        }
        RakNet::BitStream in(p->input, (p->numberOfBitsOfData + 7u) / 8u, false);
        uint16_t vehicle = 0;
        uint32_t panels = 0, doors = 0;
        uint8_t lights = 0, tires = 0;
        if (!in.Read(vehicle) || !in.Read(panels) || !in.Read(doors) || !in.Read(lights) || !in.Read(tires)) {
            return;
        }
        RakNet::BitStream out;
        out.Write(vehicle);
        out.Write(panels);
        out.Write(doors);
        out.Write(static_cast<uint16_t>(lights));
        out.Write(static_cast<uint16_t>(tires));
        RPCParameters converted = *p;
        converted.input = out.GetData();
        converted.numberOfBitsOfData = out.GetNumberOfBitsUsed();
        reinterpret_cast<void(*)(RPCParameters*)>(GameHandler(0x0, 0x17A10FC))(&converted);
    }

    void SetPlayerAttachedObjectToGame(RPCParameters* p)
    {
        if (!p || !p->input || p->numberOfBitsOfData < 49u) {
            return;
        }
        RakNet::BitStream in(p->input, (p->numberOfBitsOfData + 7u) / 8u, false);
        uint16_t playerId = 0;
        uint32_t slot = 0;
        bool create = false;
        if (!in.Read(playerId) || !in.Read(slot) || !in.Read(create) || playerId >= 1504u || slot >= 10u) {
            return;
        }
        uint32_t model = 0, bone = 0;
        float values[9] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f};
        if (create) {
            if (!in.Read(model) || !in.Read(bone)) {
                return;
            }
            for (float& value : values) {
                if (!in.Read(value) || !std::isfinite(value)) {
                    return;
                }
            }
        }
        RakNet::BitStream out;
        out.Write(playerId);
        out.Write(slot);
        out.Write(create);
        out.Write(model);
        out.Write(bone);
        for (float value : values) {
            out.Write(value);
        }
        out.Write(static_cast<uint8_t>(0));
        RPCParameters converted = *p;
        converted.input = out.GetData();
        converted.numberOfBitsOfData = out.GetNumberOfBitsUsed();
        reinterpret_cast<void(*)(RPCParameters*)>(GameHandler(0x0, 0x0))(&converted);
    }

    void ScmEventToGame(RPCParameters* p)
    {
        // Нитро (компоненты 1008-1010): родной обработчик ставит не ту деталь (спойлер / снятие бампера / капот),
        // потому что в таблице компонентов эти id заняты кузовными деталями BR. Как в 16.65: нитро ставим
        // нативным ядром (RPC 217), а родной обработчик для него НЕ вызываем.
        if (p && p->input && p->numberOfBitsOfData >= 144u) {
            RakNet::BitStream in(p->input, (p->numberOfBitsOfData + 7u) / 8u, false);
            uint16_t player = 0;
            uint32_t event = 0, vehicle = 0, component = 0;
            if (in.Read(player) && in.Read(event) && in.Read(vehicle) && in.Read(component) &&
                event == 2u && vehicle != 0u && vehicle < 2000u) {
                const uint8_t level = OrNitroLevelFromComponent(component);
                if (level) {
                    OrApplyVehicleNitro(p, static_cast<uint16_t>(vehicle), level);
                    return;
                }
            }
        }
        reinterpret_cast<void(*)(RPCParameters*)>(OrGameRpc(0x17AFD58))(p);
    }

    void RemoveComponentToGame(RPCParameters* p)
    {
        // Снятие нитро (1008-1010) тоже обходит родной обработчик - он снял бы кузовную деталь с тем же индексом.
        if (p && p->input && p->numberOfBitsOfData >= 32u) {
            RakNet::BitStream in(p->input, (p->numberOfBitsOfData + 7u) / 8u, false);
            uint16_t vehicle = 0, component = 0;
            if (in.Read(vehicle) && in.Read(component) && vehicle != 0u && vehicle < 2000u &&
                OrNitroLevelFromComponent(component)) {
                OrApplyVehicleNitro(p, vehicle, 0);
                return;
            }
        }
        reinterpret_cast<void(*)(RPCParameters*)>(GameHandler(0x0, 0x0))(p);
    }

    void RegisterGameExtraRPCs(RakClientInterface* pInterface)
    {
        using Handler = void (*)(RPCParameters*);
        pInterface->RegisterAsRemoteProcedureCall(&g_rpcMaxHealth, reinterpret_cast<Handler>(GameHandler(0x0, 0x17B0060)));
        pInterface->RegisterAsRemoteProcedureCall(&g_rpcMaxArmour, reinterpret_cast<Handler>(GameHandler(0x0, 0x17B0060)));
        pInterface->RegisterAsRemoteProcedureCall(&g_rpcVehicleNitro, reinterpret_cast<Handler>(GameHandler(0x0, 0x0)));
        pInterface->RegisterAsRemoteProcedureCall(&g_rpcEntityOutline, reinterpret_cast<Handler>(GameHandler(0x0, 0x0)));
        pInterface->RegisterAsRemoteProcedureCall(&g_rpcRadioStream, reinterpret_cast<Handler>(GameHandler(0x0, 0x0)));
        pInterface->RegisterAsRemoteProcedureCall(&g_rpcUpdateLabel, reinterpret_cast<Handler>(GameHandler(0x331009, 0x0)));
        pInterface->RegisterAsRemoteProcedureCall(&g_rpcActorAttachedObject, reinterpret_cast<Handler>(GameHandler(0x3358E9, 0x0)));
        pInterface->RegisterAsRemoteProcedureCall(&g_rpcDialogEx, ShowDialogExNew);
        
        pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetObjectPos, reinterpret_cast<Handler>(GameHandler(0x0, 0x17A366C)));
        pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrRemoveComponent, RemoveComponentToGame);
        pInterface->RegisterAsRemoteProcedureCall(&RPC_DamageVehicle, DamageVehicleToGame);
    }
}

uint8_t OrNitroLevelFromComponent(uint32_t componentId)
{
    switch (componentId) {
        case 1009: return 1;   
        case 1008: return 2;   
        case 1010: return 3;   
    }
    return 0;
}

void OrApplyVehicleNitro(const RPCParameters* tmpl, uint16_t vehicleId, uint8_t level)
{
    if (vehicleId == 0 || vehicleId >= 2000 || level > 3) {
        return;
    }
    const uintptr_t handler = GameHandler(0x0, 0x0);
    if (!handler) {
        return;
    }
    RakNet::BitStream out;
    out.Write(vehicleId);
    out.Write(level);
    RPCParameters params {};
    if (tmpl) {
        params = *tmpl;
    }
    params.input = out.GetData();
    params.numberOfBitsOfData = out.GetNumberOfBitsUsed();
    params.replyToSender = nullptr;
    reinterpret_cast<void(*)(RPCParameters*)>(handler)(&params);
}

void RegisterRPCs(RakClientInterface* pInterface)
{
  CChat::AddDebugMessage("[TD] RegisterRPCs started");
  if (!pInterface) {
      CChat::AddDebugMessage("[TD] RegisterRPCs: RakClientInterface is NULL");
      return;
  }
  
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrMoveObject, ((void (*)(RPCParameters*))(OrGameRpc(0x17AFB70))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetVehicleZAngle, ((void (*)(RPCParameters*))(OrGameRpc(0x17A0A58))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerColor, ((void (*)(RPCParameters*))(OrGameRpc(0x17A1C20))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetCameraPos, ((void (*)(RPCParameters*))(OrGameRpc(0x179F70C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_SetRaceCheckpoint, ((void (*)(RPCParameters*))(OrGameRpc(0x17A7914))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_StopAudioStream, OrBlockedRpc);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetCameraLookAt, ((void (*)(RPCParameters*))(OrGameRpc(0x179F80C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrVehicleParams, ((void (*)(RPCParameters*))(OrGameRpc(0x17A4740))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrAddGangZone, TraceAddGangZone);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerSkin, ((void (*)(RPCParameters*))(OrGameRpc(0x179F9E8))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_UpdateScoresPingsIPs, ((void (*)(RPCParameters*))(OrGameRpc(0x17A8D48))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrResetPlayerWeapons, OrBlockedRpc);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrDetachTrailerFromVehicle, ((void (*)(RPCParameters*))(OrGameRpc(0x17AFF90))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrFlashGangZone, TraceFlashGangZone);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ConnectionRejected, ((void (*)(RPCParameters*))(OrGameRpc(0x179AB44))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ServerQuit, ((void (*)(RPCParameters*))(OrGameRpc(0x179A1A0))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetVehicleVelocity, ((void (*)(RPCParameters*))(OrGameRpc(0x17A0B4C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_Weather, ((void (*)(RPCParameters*))(OrGameRpc(0x17A0E88))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrResetMoney, ((void (*)(RPCParameters*))(OrGameRpc(0x17A059C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerHealth, ((void (*)(RPCParameters*))(OrGameRpc(0x17A025C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrStopObject, ((void (*)(RPCParameters*))(OrGameRpc(0x17A37B8))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetVehiclePos, ((void (*)(RPCParameters*))(OrGameRpc(0x17A083C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetVehicleHealth, ((void (*)(RPCParameters*))(OrGameRpc(0x17A0754))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrClearPlayerAnimations, ((void (*)(RPCParameters*))(OrGameRpc(0x17A6F1C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_SetActorFacingAngle, ((void (*)(RPCParameters*))(OrGameRpc(0x17A166C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerArmour, ((void (*)(RPCParameters*))(OrGameRpc(0x17A0324))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrDisableMapIcon, ((void (*)(RPCParameters*))(OrGameRpc(0x17A7DAC))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScmEvent, ScmEventToGame);   
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrApplyPlayerAnimation, ((void (*)(RPCParameters*))(OrGameRpc(0x17A68F8))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_WorldPlayerDeath, ((void (*)(RPCParameters*))(OrGameRpc(0x179DF1C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_SetCheckpoint, ((void (*)(RPCParameters*))(OrGameRpc(0x17A76E4))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrClearActorAnimations, ((void (*)(RPCParameters*))(OrGameRpc(0x17A75C4))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrRemovePlayerFromVehicle, ((void (*)(RPCParameters*))(OrGameRpc(0x17A06A0))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrTogglePlayerSpectating, ((void (*)(RPCParameters*))(OrGameRpc(0x17A444C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrStopFlashGangZone, ((void (*)(RPCParameters*))(OrGameRpc(0x17AFAA4))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_EnterVehicle, ((void (*)(RPCParameters*))(OrGameRpc(0x179DD0C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ShowActor, ((void (*)(RPCParameters*))(OrGameRpc(0x17A1240))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetObjectRotation, ((void (*)(RPCParameters*))(OrGameRpc(0x17A3888))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerPosFindZ, ((void (*)(RPCParameters*))(OrGameRpc(0x17A1FF4))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrInterpolateCamera, ((void (*)(RPCParameters*))(OrGameRpc(0x17AF578))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_SetActorHealth, ((void (*)(RPCParameters*))(OrGameRpc(0x17A148C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_InitGame, InitGameNew);
  pInterface->RegisterAsRemoteProcedureCall(&g_rpcInitGameBR, InitGameNew);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrGivePlayerWeapon, ((void (*)(RPCParameters*))(OrGameRpc(0x179E210))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrAttachTrailerToVehicle, ((void (*)(RPCParameters*))(OrGameRpc(0x17AFEA8))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_SetTimeEx, ((void (*)(RPCParameters*))(OrGameRpc(0x17A1014))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetWeaponAmmo, ((void (*)(RPCParameters*))(OrGameRpc(0x179E2F0))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrHaveSomeMoney, ((void (*)(RPCParameters*))(OrGameRpc(0x17A04D0))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerWantedLevel, ((void (*)(RPCParameters*))(OrGameRpc(0x17A1E9C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrDialogBox, ShowDialogNew);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerVelocity, ((void (*)(RPCParameters*))(OrGameRpc(0x17A0C60))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetMapIcon, ((void (*)(RPCParameters*))(OrGameRpc(0x17A7BB8))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_WorldVehicleAdd, TraceWorldVehicleAdd);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrDestroyObject, ((void (*)(RPCParameters*))(OrGameRpc(0x17A342C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrLinkVehicle, ((void (*)(RPCParameters*))(OrGameRpc(0x17A05B8))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ClientMessage, ClientMessageNew);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerFacingAngle, ((void (*)(RPCParameters*))(OrGameRpc(0x179F908))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_DisableCheckpoint, ((void (*)(RPCParameters*))(OrGameRpc(0x17A78A0))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrShowTextDraw, ShowTextDrawSamp);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_WorldTime, ((void (*)(RPCParameters*))(OrGameRpc(0x17A0F50))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_PlayAudioStream, ((void (*)(RPCParameters*))(OrGameRpc(0x17A8E98))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_SetArmedWeapon, OrBlockedRpc);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_WorldVehicleRemove, SafeWorldVehicleRemove);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrApplyActorAnimation, ((void (*)(RPCParameters*))(OrGameRpc(0x17A7070))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_WorldPlayerRemove, SafeWorldPlayerRemove);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ExitVehicle, ((void (*)(RPCParameters*))(OrGameRpc(0x179DE28))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_DisableRaceCheckpoint, ((void (*)(RPCParameters*))(OrGameRpc(0x17A7B44))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_Pickup, ((void (*)(RPCParameters*))(OrGameRpc(0x179E3D4))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSelectTextDraw, SelectTextDrawSamp);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ChatBubble, ChatBubbleNew);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetInterior, ((void (*)(RPCParameters*))(OrGameRpc(0x17A0178))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrHideTextDraw, HideTextDrawSamp);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrCreateExplosion, ((void (*)(RPCParameters*))(OrGameRpc(0x17A1974))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_SetActorPos, ((void (*)(RPCParameters*))(OrGameRpc(0x17A157C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_HideActor, ((void (*)(RPCParameters*))(OrGameRpc(0x17A13D0))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrPlayerSpectatePlayer, ((void (*)(RPCParameters*))(OrGameRpc(0x17A4520))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrEditTextDraw, EditTextDrawSamp);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrPutPlayerInVehicle, ((void (*)(RPCParameters*))(OrGameRpc(0x17A03EC))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrCreate3DTextLabel, SafeCreate3DTextLabel);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetSpawnInfo, ((void (*)(RPCParameters*))(OrGameRpc(0x179F5CC))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetCameraBehindPlayer, ((void (*)(RPCParameters*))(OrGameRpc(0x17A0140))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerPos, ((void (*)(RPCParameters*))(OrGameRpc(0x179DFEC))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_DestroyPickup, ((void (*)(RPCParameters*))(OrGameRpc(0x179E5BC))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrVehicleParamsEx, ((void (*)(RPCParameters*))(OrGameRpc(0x17A4848))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrTogglePlayerControllable, ((void (*)(RPCParameters*))(OrGameRpc(0x17A1AA0))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrPlayerSpectateVehicle, ((void (*)(RPCParameters*))(OrGameRpc(0x17A4630))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ServerJoin, ((void (*)(RPCParameters*))(OrGameRpc(0x1799FBC))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrRemoveGangZone, ((void (*)(RPCParameters*))(OrGameRpc(0x17AF8F4))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_WorldPlayerAdd, ((void (*)(RPCParameters*))(OrGameRpc(0x179A450))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_RequestSpawn, ((void (*)(RPCParameters*))(OrGameRpc(0x179A42C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrDisplayGameText, GameTextNew);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerName, ((void (*)(RPCParameters*))(OrGameRpc(0x17A1D98))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerAttachedObject, SetPlayerAttachedObjectToGame);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrCustomizeVehicle, ((void (*)(RPCParameters*))(OrGameRpc(0x17A98B0))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrCommonStuff, CommonStuffLogged);
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrCreateObject, ((void (*)(RPCParameters*))(OrGameRpc(0x17A210C))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrCreateWayPoint, (void (*)(RPCParameters*))((OrGameRpc(0x179E858))));
  pInterface->RegisterAsRemoteProcedureCall(&RPC_ScrDestroyWayPoint, (void (*)(RPCParameters*))((OrGameRpc(0x179E9B8))));
  RegisterGameExtraRPCs(pInterface);
}

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist




// Вызывается каждый кадр из игрового потока (ProcessNetwork): переключает кандидатов в режиме пробы
void InteractionProbeTick()
{
    if (!g_probe.active) return;
    const int64_t now = ProbeNowMs();
    if (now < g_probe.nextMs) return;
    const int n = static_cast<int>(sizeof(kProbeIds));
    if (g_probe.idx >= 0) SendInteractionList(g_probe.params, kProbeIds[g_probe.idx], false);
    g_probe.idx = (g_probe.idx + 1) % n;
    SendInteractionList(g_probe.params, kProbeIds[g_probe.idx], true);
    CChat::AddDebugMessage("[HUD] проба: id=%u (%d/%d) - появилась кнопка взаимодействия?", (unsigned)kProbeIds[g_probe.idx], g_probe.idx + 1, n);
    g_probe.nextMs = now + 3000;
}
