#include "game/crash_guard.h"
#include "netgame.h"
#include "xorstr.h"
#include "plugin.h"
#include "../client_config.h"
#include <android/log.h>
#include "text_encoding.h"
#include "game/chat.h"
#include <cmath>
#include <cstdarg>
#include <unistd.h>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <new>
#include <pthread.h>
#include <atomic>
#include <string>
#include <vector>

#define NETGAME_VERSION 4057

extern RakClientInterface* pRakClient;
extern void ApplyPlayerChatAnimation(uint16_t playerId, bool show);

std::atomic<uint16_t> CNetGame::m_nLastSAMPDialogID {0};
std::atomic<uint16_t> CNetGame::m_nMyPlayerID {0};

static void CallDeliverNativeJson(int guiId, const char* jsonData);

namespace
{
constexpr uint16_t kPlayerPoolSize = 1504;
constexpr uint32_t kMaxPacketsPerProcessTick = 1024;
constexpr uint64_t kReconnectDelayMs = 15000;
constexpr uint32_t kMaxGuiPayloadSize = 1u << 20;
constexpr size_t kMaxPendingGuiMessages = 64;
constexpr size_t kMaxServerHostLength = 255;
constexpr const char* kMainServerHost = ClientConfig::ServerHost;
constexpr uint16_t kMainServerPort = ClientConfig::ServerPort;

bool gReconnectPending = false;
uint64_t gReconnectAtMs = 0;
char gServerHost[kMaxServerHostLength + 1] = {};
uint16_t gServerPort = kMainServerPort;
pthread_mutex_t gServerEndpointMutex = PTHREAD_MUTEX_INITIALIZER;

struct PendingGuiMessage
{
    int guiId = 0;
    char* data = nullptr;
    uint32_t length = 0;
};

PendingGuiMessage gPendingGuiMessages[kMaxPendingGuiMessages] {};
size_t gPendingGuiRead = 0;
size_t gPendingGuiWrite = 0;
size_t gPendingGuiCount = 0;
bool gGuiSessionActive = false;
bool gHelloPending = false;
pthread_mutex_t gPendingGuiMutex = PTHREAD_MUTEX_INITIALIZER;

bool QueueGuiMessage(int guiId, const char* data, uint32_t length)
{
    if (guiId < 0 || guiId > 0xFFFF || length > kMaxGuiPayloadSize ||
        (!data && length != 0)) {
        return false;
    }

    char* ownedData = nullptr;
    if (length != 0) {
        ownedData = new (std::nothrow) char[length];
        if (!ownedData) {
            return false;
        }
        std::memcpy(ownedData, data, length);
    }

    pthread_mutex_lock(&gPendingGuiMutex);
    if (!gGuiSessionActive || gPendingGuiCount == kMaxPendingGuiMessages) {
        pthread_mutex_unlock(&gPendingGuiMutex);
        delete[] ownedData;
        return false;
    }

    PendingGuiMessage& slot = gPendingGuiMessages[gPendingGuiWrite];
    slot.guiId = guiId;
    slot.data = ownedData;
    slot.length = length;
    gPendingGuiWrite = (gPendingGuiWrite + 1) % kMaxPendingGuiMessages;
    ++gPendingGuiCount;
    pthread_mutex_unlock(&gPendingGuiMutex);
    return true;
}

void FlushQueuedGuiMessages()
{
    for (size_t processed = 0; processed < kMaxPendingGuiMessages; ++processed) {
        PendingGuiMessage message;

        pthread_mutex_lock(&gPendingGuiMutex);
        if (gPendingGuiCount == 0) {
            pthread_mutex_unlock(&gPendingGuiMutex);
            return;
        }

        message = gPendingGuiMessages[gPendingGuiRead];
        gPendingGuiMessages[gPendingGuiRead] = PendingGuiMessage {};
        gPendingGuiRead = (gPendingGuiRead + 1) % kMaxPendingGuiMessages;
        --gPendingGuiCount;
        
        
        if (gGuiSessionActive && pRakClient) {
            if (message.guiId == 10) {
                RakNet::BitStream response(reinterpret_cast<unsigned char*>(message.data), message.length, false);
                pRakClient->RPC(&RPC_DialogResponse, &response, HIGH_PRIORITY,
                                      RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
            } else {
                CNetGame::SendJsonData(message.guiId, message.data, message.length);
            }
        }
        pthread_mutex_unlock(&gPendingGuiMutex);
        delete[] message.data;
    }
}

uint64_t GetMonotonicTimeMs()
{
    struct timespec ts {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000u +
           static_cast<uint64_t>(ts.tv_nsec) / 1000000u;
}

void CancelReconnect()
{
    gReconnectPending = false;
    gReconnectAtMs = 0;
}

void ScheduleReconnect(const char* why = "?")
{
    if (gReconnectPending) {
        return;
    }
    // Причина отключения - в чат и logcat, чтобы было видно, кто разорвал соединение (сервер, таймаут или плагин)
    CrashGuard::BRLog(ANDROID_LOG_ERROR, "BRPlugin", "NET: отключение: %s (подавлено сбоев: %u)", why, CrashGuard::TotalFaults());
    if (ClientConfig::NetLogToChat) CChat::AddDebugMessage("[NET] отключение: %s (сбоев подавлено: %u)", why, CrashGuard::TotalFaults());

    CNetGame::ResetGuiSession();
    gReconnectPending = true;
    gReconnectAtMs = GetMonotonicTimeMs() + kReconnectDelayMs;
    CChat::AddDebugMessage(xorstr("Переподключение через 15 секунд..."));

    CNetGame::SetGameState(GAMESTATE_DISCONNECTED);
    if (pRakClient) {
        
        
        pRakClient->Disconnect(100, 0);
    }
}

bool StoreServerEndpoint(const char* host, uint16_t port)
{
    if (!host || port == 0) {
        return false;
    }

    size_t length = 0;
    while (length <= kMaxServerHostLength && host[length] != '\0') {
        ++length;
    }
    if (length == 0 || length > kMaxServerHostLength) {
        return false;
    }

    const bool isMainServer =
        port == kMainServerPort && std::strcmp(host, kMainServerHost) == 0;
    if (!isMainServer) {
        return false;
    }

    pthread_mutex_lock(&gServerEndpointMutex);
    std::memcpy(gServerHost, host, length);
    gServerHost[length] = '\0';
    gServerPort = port;
    pthread_mutex_unlock(&gServerEndpointMutex);
    return true;
}

void CopyServerEndpoint(char* host, size_t capacity, uint16_t& port)
{
    pthread_mutex_lock(&gServerEndpointMutex);
    std::memcpy(host, gServerHost, capacity);
    host[capacity - 1] = '\0';
    port = gServerPort;
    pthread_mutex_unlock(&gServerEndpointMutex);
}

void ProcessReconnectTimer()
{
    if (!gReconnectPending) {
        return;
    }

    if (GetMonotonicTimeMs() < gReconnectAtMs) {
        
        if (CNetGame::GetGameState() != GAMESTATE_DISCONNECTED) {
            CNetGame::SetGameState(GAMESTATE_DISCONNECTED);
        }
        return;
    }

    CancelReconnect();
    if (!pRakClient) {
        ScheduleReconnect("нет pRakClient");
        return;
    }

    CNetGame::ResetGuiSession();
    CChat::AddDebugMessage("Соединение с %s", ClientConfig::ServerName);
    CNetGame::SetGameState(GAMESTATE_CONNECTING);
    // Переподключение ВСЕГДА идёт на наш сервер из ClientConfig (адрес от родного клиента/servers.json не используется)
    char serverHost[kMaxServerHostLength + 1] {};
    std::strncpy(serverHost, ClientConfig::ServerHost, kMaxServerHostLength);
    const uint16_t serverPort = ClientConfig::ServerPort;
    StoreServerEndpoint(serverHost, serverPort);
    if (ClientConfig::NetLogToChat) CChat::AddDebugMessage("[NET] подключение к %s:%u", serverHost, (unsigned)serverPort);
    const bool started = pRakClient->Connect(
        serverHost, serverPort, 0, 0, 5
    );

    if (!started) {
        CNetGame::SetGameState(GAMESTATE_DISCONNECTED);
        ScheduleReconnect("Connect() вернул false");
    }
}



#define OR_GAME_ADDRESS(cache, name) ((cache) ? (cache) : ((cache) = CGameAPI::GetBase(xorstr(name))))

struct NewGamePacket
{
    uint64_t sender;
    uint32_t length;
    uint32_t bitSize;
    unsigned char* data;
    uint64_t reserved[4];
};

static void CallGamePacketHandler(uintptr_t handler, const Packet* pkt)
{
    if (!handler || !pkt || !pkt->data) {
        return;
    }
    NewGamePacket game {};
    game.length = pkt->length;
    game.bitSize = pkt->bitSize;
    game.data = pkt->data;
    reinterpret_cast<void(*)(NewGamePacket*)>(handler)(&game);
}



std::atomic<uint64_t> gSpawnCloseAtMs {0};   
uint64_t gSpawnLastS2Ms = 0;
constexpr uint16_t kSpawnGuiId = 50;
constexpr uint64_t kSpawnCloseDelayMs = 2500;


bool JsonHasInt(const char* data, size_t length, const char* key, int value)
{
    if (!data || !key) return false;
    const size_t keyLen = std::strlen(key);
    for (size_t i = 0; i + keyLen + 2 < length; ++i) {
        if (data[i] != '"' || std::memcmp(data + i + 1, key, keyLen) != 0 || data[i + 1 + keyLen] != '"') continue;
        size_t p = i + keyLen + 2;
        while (p < length && (data[p] == ' ' || data[p] == '\t')) ++p;
        if (p >= length || data[p] != ':') continue;
        ++p;
        while (p < length && (data[p] == ' ' || data[p] == '\t')) ++p;
        bool neg = false;
        if (p < length && data[p] == '-') { neg = true; ++p; }
        if (p >= length || data[p] < '0' || data[p] > '9') continue;
        long v = 0;
        while (p < length && data[p] >= '0' && data[p] <= '9') { v = v * 10 + (data[p] - '0'); ++p; }
        if ((neg ? -v : v) == value) return true;
    }
    return false;
}

bool JsonHasKey(const char* data, size_t length, const char* key)
{
    if (!data || !key) return false;
    const size_t keyLen = std::strlen(key);
    for (size_t i = 0; i + keyLen + 2 <= length; ++i) {
        if (data[i] == '"' && std::memcmp(data + i + 1, key, keyLen) == 0 && data[i + 1 + keyLen] == '"') return true;
    }
    return false;
}

uint64_t NowMs()
{
    struct timespec ts {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000u + static_cast<uint64_t>(ts.tv_nsec) / 1000000u;
}


void InjectGuiPacket(uint16_t guiId, const char* json)
{
    if (!json) {
        return;
    }
    CallDeliverNativeJson(static_cast<int>(guiId), json);
}

void CloseSpawnWindow()
{
    gSpawnCloseAtMs.store(0);
    gSpawnLastS2Ms = NowMs();
    InjectGuiPacket(kSpawnGuiId, "{\"s\":2}");
}

size_t BoundedStringLength(const char* value, size_t capacity)
{
    if (!value) {
        return 0;
    }

    size_t length = 0;
    while (length < capacity && value[length] != '\0') {
        ++length;
    }
    return length;
}

inline CRemotePlayer* GetRemotePlayerForSync(uint16_t playerId)
{
    if (playerId >= kPlayerPoolSize) {
        return nullptr;
    }

    CPlayerPool* pool = CNetGame::GetPlayerPool();
    if (!pool) {
        return nullptr;
    }

    return pool->GetAt(playerId);
}
}

bool CNetGame::QueueDialogResponse(RakNet::BitStream& response)
{
    const bool accepted = QueueGuiMessage(10, reinterpret_cast<const char*>(response.GetData()),
                                          response.GetNumberOfBytesUsed());
    return accepted;
}

bool CNetGame::QueueJsonData(int guiId, const char* data, uint32_t length)
{
    if (guiId == kSpawnGuiId && data && length && JsonHasKey(data, length, "t")) {
        gSpawnCloseAtMs.store(NowMs() + kSpawnCloseDelayMs);   
    }
    return guiId != 10 && QueueGuiMessage(guiId, data, length);
}

void CNetGame::ResetGuiSession(bool active)
{
    pthread_mutex_lock(&gPendingGuiMutex);
    for (PendingGuiMessage& slot : gPendingGuiMessages) {
        delete[] slot.data;
        slot = PendingGuiMessage {};
    }
    gPendingGuiRead = gPendingGuiWrite = gPendingGuiCount = 0;
    gGuiSessionActive = active;
    gHelloPending = active;   
    pthread_mutex_unlock(&gPendingGuiMutex);
}

bool CNetGame::SetServerEndpoint(const char* host, uint16_t port)
{
    if (!StoreServerEndpoint(host, port)) {
        return false;
    }

    return true;
}

uint8_t GetPacketID(Packet *p)
{
	if(p == 0 || !p->data || p->length == 0) { return 255; }
	if ((uint8_t)p->data[0] == ID_TIMESTAMP) {
		if (p->length <= sizeof(uint8_t) + sizeof(RakNetTime)) {
			return 255;
		}
		return (uint8_t)p->data[sizeof(uint8_t) + sizeof(RakNetTime)];
	} else {
		return (uint8_t)p->data[0];
	}
}

static bool ReadSyncPacketHeader(RakNet::BitStream& bsData, const Packet* pkt, uint8_t& pktId, uint16_t& playerId)
{
    if (!pkt || !pkt->data || pkt->length == 0) {
        return false;
    }

    if (pkt->data[0] == ID_TIMESTAMP) {
        uint8_t timestampId = 0;
        RakNetTime timestamp = 0;
        if (!bsData.ReadBits(reinterpret_cast<unsigned char*>(&timestampId), 8)) {
            return false;
        }
        if (!bsData.ReadBits(reinterpret_cast<unsigned char*>(&timestamp), sizeof(RakNetTime) * 8)) {
            return false;
        }
    }

    return bsData.ReadBits(reinterpret_cast<unsigned char*>(&pktId), 8) &&
           bsData.ReadBits(reinterpret_cast<unsigned char*>(&playerId), 16);
}

CPlayerPool* CNetGame::GetPlayerPool()
{
    static uintptr_t addr = 0;
    if (!OR_GAME_ADDRESS(addr, "CNetGame::m_pPlayerPool")) {
        return nullptr;
    }
    return *(CPlayerPool **)(addr);
}


// ---- Приём синхронизации других игроков (16.116) -----------------------------------------
// Нативный ProcessNetwork не вызывается, поэтому пакеты ходьбы/машин разбираем сами:
// SA-MP wire-формат -> BR-структуры -> нативные Store-функции (CRemotePlayer::Store*).
namespace
{
struct NativeStoreCtx {
    uintptr_t getAt;
    uintptr_t store;
    void* pool;
    uint16_t playerId;
    alignas(16) unsigned char data[96];
};

void DoNativeStore(void* arg)
{
    NativeStoreCtx* c = static_cast<NativeStoreCtx*>(arg);
    void* player = reinterpret_cast<void*(*)(void*, uint16_t)>(c->getAt)(c->pool, c->playerId);
    if (!player) {
        return;
    }
    alignas(16) unsigned char ts[16] = {};
    reinterpret_cast<void(*)(void*, void*, void*)>(c->store)(player, c->data, ts);
}

void NativeStoreNow(uintptr_t store, uint16_t playerId, const void* src, size_t size)
{
    static uintptr_t getAt = 0;
    static uintptr_t poolAddr = 0;
    OR_GAME_ADDRESS(getAt, "Native::GetPlayerAt");
    OR_GAME_ADDRESS(poolAddr, "CNetGame::m_pPlayerPool");
    if (!getAt || !poolAddr || !store || size > sizeof(NativeStoreCtx::data) || playerId >= kPlayerPoolSize) {
        return;
    }
    NativeStoreCtx ctx {};
    ctx.getAt = getAt;
    ctx.store = store;
    ctx.pool = *reinterpret_cast<void**>(poolAddr);
    ctx.playerId = playerId;
    if (!ctx.pool) {
        return;
    }
    std::memcpy(ctx.data, src, size);
    CrashGuard::RunGuarded(&DoNativeStore, &ctx);
}

// "Мягкая" синхронизация: за один проход ProcessNetwork для каждого игрока и типа пакета
// применяется только самый свежий пакет (старые не дёргают модель назад), выстрелы идут сразу.
struct PendingSync {
    uintptr_t store;
    uint16_t playerId;
    uint8_t size;
    bool dirty;
    unsigned char data[96];
};
constexpr int kSoftKinds = 5;
PendingSync g_pending[kSoftKinds][kPlayerPoolSize];
std::vector<uint32_t> g_pendingList;

void NativeStoreSync(uintptr_t store, uint16_t playerId, const void* src, size_t size, int kind = -1)
{
    if (kind < 0 || kind >= kSoftKinds || playerId >= kPlayerPoolSize || size > sizeof(PendingSync::data) || !store) {
        NativeStoreNow(store, playerId, src, size);
        return;
    }
    PendingSync& e = g_pending[kind][playerId];
    e.store = store;
    e.playerId = playerId;
    e.size = static_cast<uint8_t>(size);
    std::memcpy(e.data, src, size);
    if (!e.dirty) {
        e.dirty = true;
        g_pendingList.push_back(static_cast<uint32_t>(kind) * kPlayerPoolSize + playerId);
    }
}

void FlushPendingSync()
{
    for (uint32_t idx : g_pendingList) {
        PendingSync& e = g_pending[idx / kPlayerPoolSize][idx % kPlayerPoolSize];
        e.dirty = false;
        NativeStoreNow(e.store, e.playerId, e.data, e.size);
    }
    g_pendingList.clear();
}

bool FiniteV(const CVector& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool FiniteQ(float w, float x, float y, float z) { return std::isfinite(w) && std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }

uint16_t DecodeNibble(uint8_t n)
{
    if (n == 0xF) return 100;
    return static_cast<uint16_t>(n * 7);
}

bool ReadFlag(RakNet::BitStream& bs)
{
    bool b = false;
    return bs.ReadCompressed(b) && b;
}
}

static void HandleSampPlayerSync(Packet* pkt)
{
    static uintptr_t store = 0;
    OR_GAME_ADDRESS(store, "Native::StoreOnFoot");
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t id = 0; uint16_t playerId = 0;
    if (!ReadSyncPacketHeader(bs, pkt, id, playerId) || playerId >= kPlayerPoolSize) return;

    BROnFootSyncData d {};
    if (ReadFlag(bs) && !bs.ReadBits(reinterpret_cast<unsigned char*>(&d.lrAnalogLeftStick), 16)) return;
    if (ReadFlag(bs) && !bs.ReadBits(reinterpret_cast<unsigned char*>(&d.udAnalogLeftStick), 16)) return;
    uint8_t hpAp = 0;
    float mx = 0, my = 0, mz = 0;
    if (!bs.ReadBits(reinterpret_cast<unsigned char*>(&d.wKeys), 16) || !bs.Read(reinterpret_cast<char*>(&d.vecPos), 12) ||
        !bs.ReadNormQuat<float>(d.quatw, d.quatx, d.quaty, d.quatz) ||
        !bs.ReadBits(&hpAp, 8) || !bs.ReadBits(&d.byteCurrentWeapon, 8) || !bs.ReadBits(&d.byteSpecialAction, 8) ||
        !bs.ReadVector<float>(mx, my, mz)) return;
    d.vecMoveSpeed = CVector(mx, my, mz);
    if (ReadFlag(bs)) {
        bs.ReadBits(reinterpret_cast<unsigned char*>(&d.wSurfInfo), 16);
        bs.ReadBits(reinterpret_cast<unsigned char*>(&d.vecSurfOffsets.x), 32);
        bs.ReadBits(reinterpret_cast<unsigned char*>(&d.vecSurfOffsets.y), 32);
        bs.ReadBits(reinterpret_cast<unsigned char*>(&d.vecSurfOffsets.z), 32);
    }
    bool chatAnim = false;
    if (bs.GetNumberOfUnreadBits() > 0 && ReadFlag(bs)) {
        uint32_t anim = 0;
        if (bs.ReadBits(reinterpret_cast<unsigned char*>(&anim), 32)) {
            chatAnim = anim == kChatAnimMagic;
            d.dwAnimation = chatAnim ? 0u : anim;
        }
    }
    if (!FiniteV(d.vecPos) || !FiniteQ(d.quatw, d.quatx, d.quaty, d.quatz) || !FiniteV(d.vecMoveSpeed) || !FiniteV(d.vecSurfOffsets)) return;
    d.health = DecodeNibble(hpAp >> 4);
    d.armour = DecodeNibble(hpAp & 0x0F);
    d.byteSpecialAction = SanitizeSpecialAction(d.byteSpecialAction, false, playerId);

    static bool s_remoteChatAnim[kPlayerPoolSize] = {};
    if (chatAnim != s_remoteChatAnim[playerId]) {
        s_remoteChatAnim[playerId] = chatAnim;
        CrashGuard::FullLog("CHAT ANIM remote id=%u show=%d", (unsigned)playerId, chatAnim ? 1 : 0);
        ApplyPlayerChatAnimation(playerId, chatAnim);
    }

    unsigned char buf[0x50] = {};
    std::memcpy(buf, &d, sizeof(d));
    buf[0x4c] = 0xFF;
    buf[0x4d] = d.byteCurrentWeapon ? 100 : 0;
    NativeStoreSync(store, playerId, buf, sizeof(buf), 0);
}

static void HandleSampVehicleSync(Packet* pkt)
{
    static uintptr_t store = 0;
    OR_GAME_ADDRESS(store, "Native::StoreInCar");
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t id = 0; uint16_t playerId = 0;
    if (!ReadSyncPacketHeader(bs, pkt, id, playerId) || playerId >= kPlayerPoolSize) return;

    BRInCarSyncData d {};
    uint16_t carHp = 0; uint8_t hpAp = 0, weapon = 0;
    if (!bs.ReadBits(reinterpret_cast<unsigned char*>(&d.VehicleID), 16) ||
        !bs.ReadBits(reinterpret_cast<unsigned char*>(&d.lrAnalogLeftStick), 16) ||
        !bs.ReadBits(reinterpret_cast<unsigned char*>(&d.udAnalogLeftStick), 16) ||
        !bs.ReadBits(reinterpret_cast<unsigned char*>(&d.wKeys), 16) ||
        !bs.ReadNormQuat<float>(d.quatw, d.quatx, d.quaty, d.quatz) ||
        !bs.ReadBits(reinterpret_cast<unsigned char*>(&d.vecPos), 96) ||
        !bs.ReadVector<float>(d.vecMoveSpeed.x, d.vecMoveSpeed.y, d.vecMoveSpeed.z) ||
        !bs.ReadBits(reinterpret_cast<unsigned char*>(&carHp), 16) || !bs.ReadBits(&hpAp, 8) || !bs.ReadBits(&weapon, 8)) return;
    d.fCarHealth = static_cast<float>(carHp);
    d.playerHealth = DecodeNibble(hpAp >> 4);
    d.playerArmour = DecodeNibble(hpAp & 0x0F);
    d.byteCurrentWeapon = weapon & 0x3F;
    if (ReadFlag(bs)) d.byteSirenOn = 1;
    if (ReadFlag(bs)) d.byteLandingGearState = 1;
    if (ReadFlag(bs)) { if (!bs.ReadBits(reinterpret_cast<unsigned char*>(&d.TrailerID), 16)) return; }
    if (d.VehicleID == 0 || d.VehicleID > 1999) return;
    if (!FiniteV(d.vecPos) || !FiniteQ(d.quatw, d.quatx, d.quaty, d.quatz) || !FiniteV(d.vecMoveSpeed) || !std::isfinite(d.fCarHealth)) return;
    NativeStoreSync(store, playerId, &d, sizeof(d), 1);
}

static void HandleSampPassengerSync(Packet* pkt)
{
    static uintptr_t store = 0;
    OR_GAME_ADDRESS(store, "Native::StorePassenger");
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t id = 0; uint16_t playerId = 0;
    if (!ReadSyncPacketHeader(bs, pkt, id, playerId) || playerId >= kPlayerPoolSize) return;
    unsigned char s[24] = {};
    if (bs.GetNumberOfUnreadBits() < 24 * 8 || !bs.ReadBits(s, 24 * 8)) return;
    BRPassengerSyncData d {};
    std::memcpy(&d.VehicleID, s, 2);
    d.byteSeatFlags = s[2] & 0x7F;
    d.byteDriveBy = (s[2] >> 7) & 1;
    d.byteCurrentWeapon = s[3];
    d.playerHealth = s[4];
    d.playerArmour = s[5];
    std::memcpy(&d.lrAnalog, s + 6, 2);
    std::memcpy(&d.udAnalog, s + 8, 2);
    std::memcpy(&d.wKeys, s + 10, 2);
    std::memcpy(&d.vecPos, s + 12, 12);
    if (d.VehicleID == 0 || d.VehicleID > 1999 || !FiniteV(d.vecPos)) return;
    NativeStoreSync(store, playerId, &d, sizeof(d), 2);
}

static void HandleSampAimSync(Packet* pkt)
{
    static uintptr_t store = 0;
    OR_GAME_ADDRESS(store, "Native::StoreAim");
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t id = 0; uint16_t playerId = 0;
    if (!ReadSyncPacketHeader(bs, pkt, id, playerId) || playerId >= kPlayerPoolSize) return;
    unsigned char s[31] = {};
    if (bs.GetNumberOfUnreadBits() < 31 * 8 || !bs.ReadBits(s, 31 * 8)) return;
    BRAimSyncData d {};
    d.byteCamMode = s[0];
    std::memcpy(&d.vecAimf1, s + 1, 12);
    std::memcpy(&d.vecAimPos, s + 13, 12);
    std::memcpy(&d.fAimZ, s + 25, 4);
    d.byteCamExtZoomAndWeaponState = s[29];
    d.byteAspectRatio = s[30];
    if (!FiniteV(d.vecAimf1) || !FiniteV(d.vecAimPos) || !std::isfinite(d.fAimZ)) return;
    NativeStoreSync(store, playerId, &d, sizeof(d), 3);
}

static void HandleSampBulletSync(Packet* pkt)
{
    static uintptr_t store = 0;
    OR_GAME_ADDRESS(store, "Native::StoreBullet");
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t id = 0; uint16_t playerId = 0;
    if (!ReadSyncPacketHeader(bs, pkt, id, playerId) || playerId >= kPlayerPoolSize) return;
    unsigned char s[40] = {};
    if (bs.GetNumberOfUnreadBits() < 40 * 8 || !bs.ReadBits(s, 40 * 8)) return;
    float f[9];
    std::memcpy(f, s + 3, sizeof(f));
    for (float v : f) { if (!std::isfinite(v)) return; }
    NativeStoreSync(store, playerId, s, sizeof(s));
}

static void HandleSampUnoccupiedSync(Packet* pkt)
{
    static uintptr_t store = 0;
    OR_GAME_ADDRESS(store, "Native::StoreUnoccupied");
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t id = 0; uint16_t playerId = 0;
    if (!ReadSyncPacketHeader(bs, pkt, id, playerId) || playerId >= kPlayerPoolSize) return;
    unsigned char s[67] = {};
    if (bs.GetNumberOfUnreadBits() < 67 * 8 || !bs.ReadBits(s, 67 * 8)) return;
    BRUnoccupiedSyncData d {};
    std::memcpy(&d.VehicleID, s, 2);
    d.byteSeatID = s[2];
    std::memcpy(&d.vecRoll, s + 3, 12);
    std::memcpy(&d.vecDirection, s + 15, 12);
    std::memcpy(&d.vecPos, s + 27, 12);
    std::memcpy(&d.vecMoveSpeed, s + 39, 12);
    std::memcpy(&d.vecTurnSpeed, s + 51, 12);
    std::memcpy(&d.fHealth, s + 63, 4);
    if (d.VehicleID == 0 || d.VehicleID > 1999 || !FiniteV(d.vecRoll) || !FiniteV(d.vecDirection) || !FiniteV(d.vecPos) ||
        !FiniteV(d.vecMoveSpeed) || !FiniteV(d.vecTurnSpeed) || !std::isfinite(d.fHealth)) return;
    NativeStoreSync(store, playerId, &d, sizeof(d), 4);
}

void CNetGame::ProcessNetwork()
{
	static bool s_firstTick = true;
	if(s_firstTick) { s_firstTick = false; CrashGuard::FullLog("NET ProcessNetwork first tick state=%d rak=%p", GetGameState(), (void*)pRakClient); }
	Packet* pkt = nullptr;
	uint8_t packetIdentifier;
    uint32_t processedPackets = 0;
	while((pkt = pRakClient->Receive()) != nullptr)
	{
		packetIdentifier = GetPacketID(pkt);
		{
			static unsigned int s_pktLog = 0;
			if(s_pktLog < 120u) { s_pktLog++; CrashGuard::FullLog("NET PKT id=%u len=%u state=%d", (unsigned)packetIdentifier, (unsigned)(pkt ? pkt->length : 0), GetGameState()); }
		}
		switch(packetIdentifier)
		{
			case ID_FAILED_INITIALIZE_ENCRIPTION:
				CChat::AddDebugMessage(xorstr("Failed to initialize encryption."));
				break;
			case ID_CONNECTION_ATTEMPT_FAILED:
				CChat::AddDebugMessage(xorstr("Сервер не отвечает."));
				ScheduleReconnect("ID_CONNECTION_ATTEMPT_FAILED (сервер не отвечает)");
				break;
			case ID_NO_FREE_INCOMING_CONNECTIONS:
				CChat::AddDebugMessage(xorstr("Сервер полон."));
				ScheduleReconnect("ID_NO_FREE_INCOMING_CONNECTIONS (сервер полон)");
				break;
			case ID_CONNECTION_BANNED:
                ResetGuiSession();
				CancelReconnect();
				SetGameState(GAMESTATE_DISCONNECTED);
				CChat::AddDebugMessage(xorstr("Вы были заблокированы на этом сервере."));
				break;
			case ID_INVALID_PASSWORD:
                ResetGuiSession();
                CancelReconnect();
                SetGameState(GAMESTATE_DISCONNECTED);
				CChat::AddDebugMessage(xorstr("Wrong server password."));
				pRakClient->Disconnect(0);
				break;
			case ID_AUTH_KEY:
				
				
				if (GetGameState() == GAMESTATE_CONNECTED && pkt && pkt->length == 4) {
					Packet_TurnLightsSync(pkt);
				} else {
					Packet_AuthKey(pkt);
				}
				break;
			case ID_CONNECTION_REQUEST_ACCEPTED:
				CancelReconnect();
				Packet_ConnectionSucceeded(pkt);
				break;
			case ID_CONNECTION_LOST:
				Packet_ConnectionLost(pkt);
				break;
			case ID_DISCONNECTION_NOTIFICATION:
				ScheduleReconnect("ID_DISCONNECTION_NOTIFICATION (сервер сам закрыл соединение: kick/Disconnect мода)");
				break;
				




			case ID_TRAILER_SYNC:
				Packet_TrailerSync(pkt);
				break;

			case ID_PLAYER_SYNC:
				if (GetGameState() == GAMESTATE_CONNECTED) HandleSampPlayerSync(pkt);
				break;
			case ID_VEHICLE_SYNC:
				if (GetGameState() == GAMESTATE_CONNECTED) HandleSampVehicleSync(pkt);
				break;
			case ID_PASSENGER_SYNC:
				if (GetGameState() == GAMESTATE_CONNECTED) HandleSampPassengerSync(pkt);
				break;
			case ID_AIM_SYNC:
				if (GetGameState() == GAMESTATE_CONNECTED) HandleSampAimSync(pkt);
				break;
			case ID_BULLET_SYNC:
				if (GetGameState() == GAMESTATE_CONNECTED) HandleSampBulletSync(pkt);
				break;
			case ID_UNOCCUPIED_SYNC:
				if (GetGameState() == GAMESTATE_CONNECTED) HandleSampUnoccupiedSync(pkt);
				break;

			
			case 252: 
			{
		       Packet_GUI(pkt);
   			 break;
			}
		}

		pRakClient->DeallocatePacket(pkt);

        if (++processedPackets >= kMaxPacketsPerProcessTick) {
            break;
        }
	}

	
	
	FlushPendingSync();
	ProcessReconnectTimer();
    FlushQueuedGuiMessages();

    const uint64_t closeAt = gSpawnCloseAtMs.load();
    if (closeAt && NowMs() >= closeAt && GetGameState() == GAMESTATE_CONNECTED) {
        CloseSpawnWindow();   
    }
}

int CNetGame::GetGameState()
{
    static uintptr_t addr = 0;
    if (!OR_GAME_ADDRESS(addr, "CNetGame::m_iGameState")) {
        return GAMESTATE_NONE;
    }
	return *(int *)(addr);
}

void CNetGame::SetGameState(int state)
{
    static uintptr_t addr = 0;
    if (!OR_GAME_ADDRESS(addr, "CNetGame::m_iGameState")) {
        return;
    }
	*(int *)(addr) = state;
}


extern char AuthKeyTable[512][2][128];
void CNetGame::Packet_AuthKey(Packet* pkt)
{
    if (!pkt || !pkt->data || pkt->length < 2 || !pRakClient) {
        return;
    }

    size_t idOffset = 0;
    if (pkt->data[0] == ID_TIMESTAMP) {
        idOffset = 1u + sizeof(RakNetTime);
    }
    if (pkt->length < idOffset + 2u ||
        pkt->data[idOffset] != static_cast<unsigned char>(ID_AUTH_KEY)) {
        return;
    }

    const uint8_t packetAuthLength = pkt->data[idOffset + 1u];
    const size_t authOffset = idOffset + 2u;
    if (packetAuthLength == 0 ||
        packetAuthLength > sizeof(AuthKeyTable[0][0]) ||
        pkt->length < authOffset + static_cast<unsigned int>(packetAuthLength)) {
        return;
    }

    char incomingAuth[sizeof(AuthKeyTable[0][0]) + 1] = {};
    std::memcpy(incomingAuth, pkt->data + authOffset, packetAuthLength);
    incomingAuth[packetAuthLength] = '\0';
    const size_t incomingAuthLength = BoundedStringLength(incomingAuth, packetAuthLength);

    CrashGuard::FullLog("NET AuthKey incoming len=%u auth=%.*s", (unsigned)incomingAuthLength, (int)incomingAuthLength, incomingAuth);
    const char* authKey = nullptr;
    for (int index = 0; index < 512; ++index) {
        const size_t tableKeyLength = BoundedStringLength(
            AuthKeyTable[index][0], sizeof(AuthKeyTable[index][0]));
        if (tableKeyLength == incomingAuthLength &&
            std::memcmp(incomingAuth, AuthKeyTable[index][0], incomingAuthLength) == 0) {
            authKey = AuthKeyTable[index][1];
            break;
        }
    }

    if (!authKey) {
        CrashGuard::FullLog("NET AuthKey no match in AuthKeyTable");
        return;
    }
    CrashGuard::FullLog("NET AuthKey matched, replyLen=%zu", std::strlen(authKey));

    const size_t authKeyLength = BoundedStringLength(authKey, sizeof(AuthKeyTable[0][1]));
    if (authKeyLength == 0 || authKeyLength > sizeof(AuthKeyTable[0][1]) || authKeyLength > 255) {
        return;
    }

    RakNet::BitStream bsKey;
    const uint8_t byteAuthKeyLen = static_cast<uint8_t>(authKeyLength);
    bsKey.Write(static_cast<uint8_t>(ID_AUTH_KEY));
    bsKey.Write(byteAuthKeyLen);
    bsKey.Write(authKey, byteAuthKeyLen);
    pRakClient->Send(&bsKey, SYSTEM_PRIORITY, RELIABLE, 0);
}

void CNetGame::Packet_ConnectionLost(Packet* pkt)
{
	 





	ScheduleReconnect("ID_CONNECTION_LOST (таймаут: пакеты перестали идти)");
}

void CNetGame::Packet_TurnLightsSync(Packet* pkt)
{
	constexpr uint16_t kMaxVehicleId = 1999;

	if (!pkt || !pkt->data || pkt->length != 4) {
		return;
	}

	RakNet::BitStream bs(pkt->data, pkt->length, false);
	uint8_t packetId = 0;
	uint16_t vehicleId = 0;
	uint8_t status = 0;
	if (!bs.Read(packetId) || !bs.Read(vehicleId) || !bs.Read(status) ||
		packetId != ID_AUTH_KEY || vehicleId == 0 || vehicleId > kMaxVehicleId || status > 3) {
		return;
	}

	static uintptr_t handler = 0;
	OR_GAME_ADDRESS(handler, "CNetGame::Packet_TurnLightsSync");
	if (!handler) {
		return;
	}

	CallGamePacketHandler(handler, pkt);
}


void CNetGame::Packet_TrailerSync(Packet* pkt)
{
	constexpr unsigned int kSyncBytes = 54;
	constexpr uint16_t kMaxVehicleId = 1999;

	if (GetGameState() != GAMESTATE_CONNECTED || !pkt || !pkt->data || pkt->length == 0) {
		return;
	}

	RakNet::BitStream bs(pkt->data, pkt->length, false);
	uint8_t packetId = 0;
	uint16_t playerId = 0;
	if (!ReadSyncPacketHeader(bs, pkt, packetId, playerId) || packetId != ID_TRAILER_SYNC ||
		playerId >= kPlayerPoolSize || bs.GetNumberOfUnreadBits() < static_cast<int>(kSyncBytes * 8)) {
		return;
	}

	unsigned char game[3 + kSyncBytes] = {};
	game[0] = BR_ID_TRAILER_SYNC;
	std::memcpy(game + 1, &playerId, sizeof(playerId));
	if (!bs.ReadBits(game + 3, kSyncBytes * 8)) {
		return;
	}

	uint16_t trailerId = 0;
	float values[13] = {};
	std::memcpy(&trailerId, game + 3, sizeof(trailerId));
	std::memcpy(values, game + 5, sizeof(values));
	if (trailerId == 0 || trailerId > kMaxVehicleId) {
		return;
	}
	for (float value : values) {
		if (!std::isfinite(value)) {
			return;
		}
	}
	if (!GetRemotePlayerForSync(playerId)) {
		return;
	}

	static uintptr_t handler = 0;
	OR_GAME_ADDRESS(handler, "CNetGame::Packet_TrailerSync");
	if (!handler) {
		return;
	}

	Packet converted = *pkt;
	converted.data = game;
	converted.length = sizeof(game);
	converted.bitSize = sizeof(game) * 8;
	converted.deleteData = false;
	CallGamePacketHandler(handler, &converted);
}

void CNetGame::Packet_ConnectionSucceeded(Packet* pkt)
{
	if (!pkt || !pkt->data || pkt->length == 0 || !pRakClient) {
		return;
	}

	RakNet::BitStream bsSuccAuth((unsigned char *)pkt->data, pkt->length, false);
	uint8_t packetId = 0;
	if (!bsSuccAuth.Read(packetId)) {
		return;
	}

	if (packetId == ID_TIMESTAMP) {
		RakNetTime timestamp = 0;
		if (!bsSuccAuth.Read(timestamp) || !bsSuccAuth.Read(packetId)) {
			return;
		}
	}

	if (packetId != ID_CONNECTION_REQUEST_ACCEPTED) {
		return;
	}

	uint32_t binaryAddress = 0;
	uint16_t port = 0;
	uint16_t MyPlayerID = 0;
	uint32_t uiChallenge = 0;
	if (!bsSuccAuth.Read(binaryAddress) ||
		!bsSuccAuth.Read(port) ||
		!bsSuccAuth.Read(MyPlayerID) ||
		!bsSuccAuth.Read(uiChallenge) ||
		MyPlayerID >= kPlayerPoolSize) {
		return;
	}
    CNetGame::m_nMyPlayerID.store(MyPlayerID);

    CrashGuard::FullLog("NET ConnectionSucceeded parse ok id=%u challenge=%u", (unsigned)MyPlayerID, uiChallenge);
    CPlayerPool* pool = GetPlayerPool();
    if (!pool) {
        CrashGuard::FullLog("NET ConnectionSucceeded: player pool NULL (m_pPlayerPool=%p)", (void*)CGameAPI::GetBase(xorstr("CNetGame::m_pPlayerPool")));
        return;
    }
    CLocalPlayer* localPlayer = pool->GetLocalPlayer();
    if (!localPlayer) {
        CrashGuard::FullLog("NET ConnectionSucceeded: localPlayer NULL pool=%p", (void*)pool);
        return;
    }

	localPlayer->SetLocalPlayerID(MyPlayerID);

	int iVersion = NETGAME_VERSION;
	char byteMod = 0x01;
	unsigned int uiClientChallengeResponse = uiChallenge ^ iVersion;

	const char* sampVersion = xorstr("0.3.7");
	const char* auth_bs = xorstr("15121F6F18550C00AC4B4F8A167D0379BB0ACA99043");
	
	const char* localPlayerName = reinterpret_cast<const char*>(localPlayer->GetLocalPlayerName());
    if (!localPlayerName) {
        return;
    }
	size_t localPlayerNameLength = BoundedStringLength(localPlayerName, 25);
	if (localPlayerNameLength > 24) {
		return;
	}
	static char fallbackName[25];
	if (localPlayerNameLength < 3) {
		snprintf(fallbackName, sizeof(fallbackName), "Player_%u", static_cast<unsigned int>(MyPlayerID));
		localPlayerName = fallbackName;
		localPlayerNameLength = std::strlen(fallbackName);
	}
	
	const uint8_t byteAuthBSLen = static_cast<uint8_t>(std::strlen(auth_bs));
	const uint8_t byteNameLen = static_cast<uint8_t>(localPlayerNameLength);
	const uint8_t byteClientverLen = static_cast<uint8_t>(std::strlen(sampVersion));

	RakNet::BitStream bsSend;
	bsSend.Write(iVersion);
	bsSend.Write(byteMod);
	bsSend.Write(byteNameLen);
	bsSend.Write(localPlayerName, byteNameLen);
	bsSend.Write(uiClientChallengeResponse);
	bsSend.Write(byteAuthBSLen);
	bsSend.Write(auth_bs, byteAuthBSLen);
	bsSend.Write(byteClientverLen);
	bsSend.Write(sampVersion, byteClientverLen);
	CrashGuard::FullLog("NET ConnectionSucceeded id=%u challenge=%u authLen=%u name=%s", (unsigned)MyPlayerID, uiChallenge, (unsigned)byteAuthBSLen, localPlayerName);
	if (!pRakClient->RPC(&RPC_ClientJoin, &bsSend, HIGH_PRIORITY, RELIABLE, 0,
		false, UNASSIGNED_NETWORK_ID, nullptr)) {
		CrashGuard::FullLog("NET ClientJoin RPC send FAILED");
		return;
	}
	CrashGuard::FullLog("NET ClientJoin RPC sent");
	
	SetGameState(GAMESTATE_AWAIT_JOIN);
    ResetGuiSession(true);
}

bool CNetGame::SendJsonData(int guiId, const char* data, uint32_t length)
{
    CrashGuard::FullLog("SendJsonData gui=%d len=%u", guiId, (unsigned)length);
	if (!pRakClient || guiId < 0 || guiId > 0xFFFF ||
		length > kMaxGuiPayloadSize || (!data && length != 0)) {
		return false;
	}

    RakNet::BitStream bsSend;
    bsSend.Write((uint8_t)252);
    bsSend.Write((uint16_t)guiId);
    bsSend.Write((uint32_t)length);
    if (length != 0) {
        bsSend.Write(data, length);
    }

    return pRakClient->Send(&bsSend, SYSTEM_PRIORITY, RELIABLE_ORDERED, 0);
}

extern "C" JNIEXPORT void JNICALL Java_com_blackhub_bronline_game_core_JNIJSONTransport_sendJsonData(
    JNIEnv* env, jclass clazz, jint guiId, jbyteArray data)
{
    (void)clazz;
    CrashGuard::FullLog("JNI sendJsonData gui=%d", (int)guiId);

    if (!env || !data || guiId == 10 || guiId < 0 || guiId > 0xFFFF)
        return;

    jsize length = env->GetArrayLength(data);
    if (env->ExceptionCheck() || length < 0 ||
        static_cast<uint32_t>(length) > kMaxGuiPayloadSize) {
        return;
    }

    if (length == 0) {
        CNetGame::QueueJsonData(guiId, nullptr, 0);
        return;
    }

    jbyte* byteArray = env->GetByteArrayElements(data, nullptr);
    if (!byteArray) {
        return;
    }

    CNetGame::QueueJsonData(
        guiId, reinterpret_cast<const char*>(byteArray), static_cast<uint32_t>(length));
    env->ReleaseByteArrayElements(data, byteArray, JNI_ABORT);
}



extern JavaVM* g_jvm;
extern jclass g_jsonTransportClass;
extern jmethodID g_onJsonDataMethod;
extern jclass g_jniLibClass;
extern jmethodID g_deliverJsonMethod;
extern jclass g_jsonObjectClass;
extern jmethodID g_jsonObjectCtor;
static void CallDeliverNativeJson(int guiId, const char* jsonData)
{
    if (!g_jvm || !jsonData || !g_jniLibClass || !g_deliverJsonMethod || !g_jsonObjectClass || !g_jsonObjectCtor) {
        CrashGuard::FullLog("GUI deliver skip id=%d jvm=%p lib=%p method=%p json=%p ctor=%p",
            guiId, (void*)g_jvm, (void*)g_jniLibClass, (void*)g_deliverJsonMethod,
            (void*)g_jsonObjectClass, (void*)g_jsonObjectCtor);
        return;
    }
    JNIEnv* env = nullptr;
    int status = g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
    if (status == JNI_EDETACHED) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
            return;
        }
    } else if (status != JNI_OK) {
        return;
    }
    jstring jstr = env->NewStringUTF(jsonData);
    if (jstr) {
        jobject jObj = env->NewObject(g_jsonObjectClass, g_jsonObjectCtor, jstr);
        if (jObj) {
            env->CallStaticVoidMethod(g_jniLibClass, g_deliverJsonMethod, guiId, jObj);
            env->DeleteLocalRef(jObj);
        }
        env->DeleteLocalRef(jstr);
    }
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        CrashGuard::FullLog("GUI deliver JNI exception id=%d", guiId);
    } else {
        CrashGuard::FullLog("GUI deliver ok id=%d len=%u", guiId, (unsigned)std::strlen(jsonData));
    }
    if (status == JNI_EDETACHED) {
        g_jvm->DetachCurrentThread();
    }
}


// ---- GUI-номера мода -> экраны Java-лаунчера ----
// Лаунчер (GUIManager.s / m) открывает экран по guiId; сюда внесены все номера, которые мод шлёт клиенту и для которых в classes.dex
// есть экран. Эти пакеты уходят напрямую в Java (JNIJSONTransport.onJsonDataIncoming), как для 77/45/28.
struct JavaGuiEntry { uint16_t id; const char* name; };
static const JavaGuiEntry kJavaGuiScreens[] = {
    { 1, "Plates" },
    { 2, "FuelFill" },
    { 6, "Rent" },
    { 13, "Notification" },
    { 14, "Menu" },
    { 16, "Taxi" },
    { 17, "TaxiOrder" },
    { 18, "TaxiRating" },
    { 21, "TaxiMap" },
    { 22, "Donate" },
    { 24, "SmiEditor" },
    { 25, "PlayersList" },
    { 27, "RadialMenuForCar" },
    { 28, "Tuning" },
    { 30, "HolidayEvents" },
    { 33, "UsersInventory" },
    { 34, "CarsTrunkOrCloset" },
    { 35, "BlackPassBanner" },
    { 36, "SocialInteraction" },
    { 37, "DrivingSchool" },
    { 39, "Tutorial" },
    { 40, "WoundSystem" },
    { 42, "Entertainment" },
    { 43, "EntertainmentFinal" },
    { 45, "FamilySystem" },
    { 46, "FractionSystem" },
    { 49, "Craft" },
    { 50, "SpawnLocation" },
    { 52, "SocialNetworkLink" },
    { 56, "Electric" },
    { 57, "CatchStreamer" },
    { 58, "GasmanGame" },
    { 59, "Fishing" },
    { 61, "YouTubePlayer" },
    { 63, "InteractionWithNpc" },
    { 64, "HalloweenAward" },
    { 65, "ActiveTask" },
    { 66, "AdminTools" },
    { 67, "BrSimBanner" },
    { 69, "Gifts" },
    { 70, "PanelInfo" },
    { 71, "Calendar" },
    { 72, "RateApp" },
    { 73, "Cases" },
    { 74, "BpRewards" },
    { 75, "TanpinBanner" },
    { 76, "VideoPlayer" },
    { 77, "Marketplace" },
    { 79, "Clicker" },
    { 80, "Chat" },
    { 81, "ModuleDialog" },
    { 82, "Rating" },
    { 83, "Initialization" },
    { 85, "Main" },
    { 88, "WebViewAuth" },
};

static bool IsNativeGui(uint32_t id)
{
    for (uint16_t n : ClientConfig::NativeGuiIds)
        if (n == id) return true;
    return false;
}

static const JavaGuiEntry* FindJavaGui(uint32_t id)
{
    if (IsNativeGui(id)) return nullptr;   // экран отдан нативному клиенту (ClientConfig::NativeGuiIds)
    for (const JavaGuiEntry& e : kJavaGuiScreens)
        if (e.id == id) return &e;
    return nullptr;
}

// Пробрасывает GUI-пакет в Java: JNIJSONTransport.onJsonDataIncoming(int guiId, byte[] data).
// Именно так это сделано в jni 16.65 — Java-сторона (декс) знает, какой экран открыть по guiId (77 = Marketplace).
static void CallOnJsonDataIncoming(int guiId, const char* jsonData)
{
    if (!g_jvm || !g_onJsonDataMethod || !g_jsonTransportClass || !jsonData) {
        CrashGuard::FullLog("GUI java skip id=%d jvm=%p cls=%p method=%p json=%p",
            guiId, (void*)g_jvm, (void*)g_jsonTransportClass,
            (void*)g_onJsonDataMethod, (const void*)jsonData);
        return;
    }

    JNIEnv* env = nullptr;
    int status = g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
    if (status == JNI_EDETACHED) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
            CrashGuard::FullLog("GUI java attach failed id=%d", guiId);
            return;
        }
    } else if (status != JNI_OK) {
        CrashGuard::FullLog("GUI java getenv failed id=%d status=%d", guiId, status);
        return;
    }

    const jsize dataLength = static_cast<jsize>(std::strlen(jsonData));
    jbyteArray jData = env->NewByteArray(dataLength);
    if (jData) {
        env->SetByteArrayRegion(jData, 0, dataLength, reinterpret_cast<const jbyte*>(jsonData));
        env->CallStaticVoidMethod(g_jsonTransportClass, g_onJsonDataMethod, guiId, jData);
        env->DeleteLocalRef(jData);
    }
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        CrashGuard::FullLog("GUI java exception id=%d len=%d", guiId, (int)dataLength);
    } else {
        CrashGuard::FullLog("GUI java ok id=%d len=%d", guiId, (int)dataLength);
    }

    if (status == JNI_EDETACHED) {
        g_jvm->DetachCurrentThread();
    }
}


void CNetGame::Packet_GUI(Packet* pkt)
{
	if (!pkt || !pkt->data || pkt->length == 0) {
		return;
	}

	if (gHelloPending) {
		gHelloPending = false;
		static const char hello[] = "{\"wp\":1,\"v\":116}";
		CNetGame::QueueJsonData(9047, hello, sizeof(hello) - 1);
	}

	RakNet::BitStream bsData(pkt->data, pkt->length, false);
	uint8_t packetId = 0;
	if (!bsData.Read(packetId)) {
		return;
	}

	if (packetId == ID_TIMESTAMP) {
		RakNetTime timestamp = 0;
		if (!bsData.Read(timestamp) || !bsData.Read(packetId)) {
			return;
		}
	}

	if (packetId != 252) {
		return;
	}

	uint16_t guiId = 0;
	uint32_t payloadLength = 0;
	if (!bsData.Read(guiId) || !bsData.Read(payloadLength)) {
		return;
	}

	// ---- GUI logger → кеш игры (br_plugin.log + gui_params.log) ----
	// Показывает id, длину и параметры, которые ждёт GUI (начало JSON)
	{
		const int offBits = bsData.GetReadOffset();
		const char* jsonPreview = nullptr;
		size_t previewLen = 0;
		if (offBits >= 0 && (offBits % 8) == 0 && payloadLength > 0) {
			const size_t off = static_cast<size_t>(offBits / 8);
			if (off < pkt->length && payloadLength <= pkt->length - off) {
				jsonPreview = reinterpret_cast<const char*>(pkt->data) + off;
				previewLen = payloadLength > 480 ? 480 : static_cast<size_t>(payloadLength);
			}
		}

		const JavaGuiEntry* javaGui = FindJavaGui(guiId);
		const char* screenName = javaGui ? javaGui->name : "Unknown";
		char line[640];
		int n = snprintf(line, sizeof(line),
			"[GUI<-] screen=%s id=%u len=%u force=%d | ",
			screenName, (unsigned)guiId, (unsigned)payloadLength,
			javaGui ? 1 : 0);

		if (jsonPreview && previewLen > 0 && n > 0 && (size_t)n < sizeof(line) - 4) {
			size_t copy = previewLen;
			if ((size_t)n + copy >= sizeof(line) - 1)
				copy = sizeof(line) - 1 - (size_t)n;
			for (size_t i = 0; i < copy; ++i) {
				const char c = jsonPreview[i];
				line[n + static_cast<int>(i)] = (c == '\n' || c == '\r') ? ' ' : c;
			}
			line[n + static_cast<int>(copy)] = '\0';
		} else if (n > 0) {
			line[n] = '\0';
		}

		// logcat + кеш: br_plugin.log и отдельный gui_params.log
		CrashGuard::BRLog(ANDROID_LOG_INFO, "BRPlugin", "%s", line);
		CrashGuard::AppendToCache("gui_params.log", line, strlen(line), 2 * 1024 * 1024);
		CrashGuard::AppendToCache("gui_params.log", "\n", 1, 2 * 1024 * 1024);
	}

	// Экраны из kJavaGuiScreens (маркет 77, семья 45, тюнинг 28, календарь 71 и др.) - пробрасываем в Java:
	// как в jni 16.65, Java (JNIJSONTransport.onJsonDataIncoming) открывает экран по guiId.
	const bool routeToJava = ClientConfig::GuiRouteToJava && FindJavaGui(guiId) != nullptr;

	if (routeToJava) {
		const int payloadOffsetBits = bsData.GetReadOffset();
		if (payloadOffsetBits >= 0 && (payloadOffsetBits % 8) == 0) {
			const size_t payloadOffset = static_cast<size_t>(payloadOffsetBits / 8);
			if (payloadOffset <= pkt->length && payloadLength <= pkt->length - static_cast<unsigned int>(payloadOffset)) {
				const char* json = reinterpret_cast<const char*>(pkt->data) + payloadOffset;
				const std::string payload = TextEncoding::ToUtf8(json, payloadLength);
				CallOnJsonDataIncoming(static_cast<int>(guiId), payload.c_str());
			}
		}
		return;
	}

	const int unreadBits = bsData.GetNumberOfUnreadBits();
	if (payloadLength > kMaxGuiPayloadSize || unreadBits < 0 ||
		static_cast<uint32_t>(unreadBits) < payloadLength * 8u) {
		return;
	}

	const int payloadOffsetBits = bsData.GetReadOffset();
	if (payloadOffsetBits < 0 || (payloadOffsetBits % 8) != 0) {
		return;
	}
	const size_t payloadOffset = static_cast<size_t>(payloadOffsetBits / 8);
	if (payloadOffset > pkt->length || payloadLength > pkt->length - static_cast<unsigned int>(payloadOffset)) {
		return;
	}
	const char* json = reinterpret_cast<const char*>(pkt->data) + payloadOffset;
	std::string payload;
	if (TextEncoding::IsValidUtf8(json, payloadLength)) {
		payload.assign(json, payloadLength);
	} else {
		payload = TextEncoding::ToUtf8(json, payloadLength);
	}
	CallDeliverNativeJson(static_cast<int>(guiId), payload.c_str());

	if (guiId == kSpawnGuiId && payloadLength > 0) {
		const int offset = bsData.GetReadOffset() / 8;
		const char* json = reinterpret_cast<const char*>(pkt->data) + offset;
		if (offset > 0 && static_cast<uint32_t>(offset) + payloadLength <= pkt->length) {
			if (JsonHasInt(json, payloadLength, "o", 1)) {
				gSpawnCloseAtMs.store(0);
			} else if (JsonHasInt(json, payloadLength, "s", 2)) {
				gSpawnCloseAtMs.store(0);
				gSpawnLastS2Ms = NowMs();
			} else if (JsonHasInt(json, payloadLength, "c", 1) && NowMs() - gSpawnLastS2Ms > 1500u) {
				CloseSpawnWindow();
			}
		}
	}
}

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist

// ---- HUD: нитро / перезарядка (перенесено из 16.65, ids кнопок в 16.116: нитро=32, reload=46) ----
static uint16_t g_vehModel[2048];
static std::atomic<uint16_t> g_curVehicle{0xFFFF};

void CNetGame::SetVehicleModel(uint16_t vehicleId, int modelId)
{
    if (vehicleId < 2048 && modelId > 0 && modelId < 0x10000) g_vehModel[vehicleId] = static_cast<uint16_t>(modelId);
}

void CNetGame::SetCurrentVehicle(uint16_t vehicleId)
{
    g_curVehicle.store(vehicleId < 2048 ? vehicleId : 0xFFFF);
}

// Нитро: RPC 255 {u8 sub=1, u8 pressed, u16 modelId}; modelId - id модели ТС, не samp id.
void CNetGame::SendNitro(uint8_t pressed)
{
    if (!pRakClient) return;
    const uint16_t cur = g_curVehicle.load();
    const uint16_t modelId = (cur < 2048) ? g_vehModel[cur] : 0;
    if (pressed && modelId == 0) return;     // не в машине / модель неизвестна - не шлём "нажато"
    RakNet::BitStream bs;
    bs.Write(static_cast<uint8_t>(1));
    bs.Write(static_cast<uint8_t>(pressed ? 1 : 0));
    bs.Write(modelId);
    int rpcId = 255;
    pRakClient->RPC(&rpcId, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, NULL);
}

// Перезарядка: RPC 97 {u32 2}
void CNetGame::SendReload()
{
    if (!pRakClient) return;
    RakNet::BitStream bs;
    bs.Write(static_cast<uint32_t>(2));
    int rpcId = 97;
    pRakClient->RPC(&rpcId, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, NULL);
}


// ---- Локальная перезарядка (16.116 arm64; структура оружия та же, что в 16.65) ----
// Цепочка найдена по нативному обработчику ScrSetWeaponAmmo (0x1636CDC) и функции 0x169706C:
//   pool = *m_pPlayerPool; local = *pool; ped = *(local+0x38); cont = *(ped+0x5B0)
//   cont+0x28 (u8) = индекс активного слота (0xFF = нет), вектор оружия: begin = *(cont+0x48), end = *(cont+0x50), элемент 32 байта
//   оружие: {u8 type, u32 state(+4), u32 clip(+8), u32 total(+0xC, вместе с обоймой)}
// Смещения по архитектурам (arm32 - из нативного SetWeaponAmmo 0xE33960 и аксессоров контейнера 0xE62450 / 0xE61A20):
//   arm64: ped=*(local+0x38), cont=*(ped+0x5B0), slot=cont+0x28, vec=cont+0x48/+0x50
//   arm32: ped=*(local+0x34), cont=*(ped+0x440), slot=cont+0x24, vec=cont+0x28/+0x2C (элемент тоже 32 байта)
#if defined(__aarch64__)
static constexpr size_t kPtr = 8, kPedOff = 0x38, kContOff = 0x5B0, kSlotOff = 0x28, kVecBegin = 0x48, kVecEnd = 0x50;
#else
static constexpr size_t kPtr = 4, kPedOff = 0x34, kContOff = 0x440, kSlotOff = 0x24, kVecBegin = 0x28, kVecEnd = 0x2C;
#endif
struct WeaponVec { uintptr_t begin = 0; size_t count = 0; int slot = -1; uintptr_t ped = 0; };

static void ReloadChat(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
static void ReloadChat(const char* fmt, ...)
{
    char buf[256];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    CrashGuard::BRLog(ANDROID_LOG_INFO, "BRPlugin", "%s", buf);
    if (ClientConfig::HudLogToChat) CChat::AddDebugMessage("%s", buf);
}

// Возвращает false, если цепочка указателей не прошла (diag - печатать шаги в чат).
// Безопасное чтение чужой памяти: write() в pipe возвращает EFAULT вместо SIGSEGV.
static bool SafeCopy(uintptr_t src, void* dst, size_t n)
{
    static int fds[2] = {-1, -1};
    if (fds[0] < 0 && pipe(fds) != 0) { fds[0] = fds[1] = -1; return false; }
    // Указатели кучи на Android помечены тегом в старшем байте (0xb4...): для syscall тег снимаем, для обычных
    // разыменований (как у самой игры) он не мешает.
#if defined(__aarch64__)
    src &= 0x00FFFFFFFFFFFFFFull;
    if (src < 0x10000 || src >= 0x0001000000000000ull) return false;
#else
    if (src < 0x10000) return false;
#endif
    if (write(fds[1], reinterpret_cast<const void*>(src), n) != (ssize_t)n) return false;
    return read(fds[0], dst, n) == (ssize_t)n;
}
static bool SafeRead64(uintptr_t src, uintptr_t& out) { out = 0; return SafeCopy(src, &out, kPtr); }   // указатель нативной разрядности

// Проверка цепочки "кандидат в CLocalPlayer" -> ped(+0x38) -> контейнер(+0x5B0) -> вектор оружия (+0x48/+0x50, шаг 32).
static bool TryLocalCandidate(uintptr_t local, WeaponVec& out)
{
    uintptr_t ped = 0, cont = 0, begin = 0, end = 0;
    if (!SafeRead64(local + kPedOff, ped) || !SafeRead64(ped + kContOff, cont)) return false;
    if (!SafeRead64(cont + kVecBegin, begin) || !SafeRead64(cont + kVecEnd, end)) return false;
    if (end <= begin || ((end - begin) & 31) != 0) return false;
    const size_t count = (end - begin) >> 5;
    if (count == 0 || count > 64) return false;
    uint8_t first[32];
    for (size_t i = 0; i < count; ++i) {                      // каждый тип оружия должен быть <= 46
        if (!SafeCopy(begin + i * 32, first, 32) || (first[0] > 46 && first[0] != 0xFF)) return false;   // 0xFF = пустой слот (см. 0x16CF990)
    }
    uint8_t slotb = 0xFF;
    SafeCopy(cont + kSlotOff, &slotb, 1);
    out.begin = begin; out.count = count; out.slot = slotb; out.ped = ped;
    return true;
}

// Возвращает false, если цепочка указателей не прошла (diag - печатать шаги в чат).
static bool GetWeaponVec(WeaponVec& out, bool diag)
{
    const uintptr_t poolAddr = CGameAPI::GetBase(xorstr("CNetGame::m_pPlayerPool"));
    if (!poolAddr) { if (diag) ReloadChat("[RELOAD] no m_pPlayerPool"); return false; }
    uintptr_t pool = 0;
    if (!SafeRead64(poolAddr, pool) || (pool & ~(uintptr_t)0xFF00000000000000ull) < 0x10000) { if (diag) ReloadChat("[RELOAD] pool null"); return false; }

    // Быстрый путь (99% вызовов): local = pool[0] - всего несколько чтений вместо полного сканирования пула.
    {
        uintptr_t first = 0;
        if (SafeRead64(pool, first) && (first & ~(uintptr_t)0xFF00000000000000ull) >= 0x10000 && TryLocalCandidate(first, out)) {
            if (!diag) return true;
        }
    }
    constexpr int kScan = 16;                          // local = pool[0] (подтверждено конструктором пула 0x163096C); остальное - на всякий случай
    static uintptr_t q[kScan];
    int nz = 0, firstNz[8], firstNzN = 0;
    for (int k = 0; k < kScan; ++k) {
        q[k] = 0; SafeRead64(pool + k * kPtr, q[k]);
        if (q[k]) { ++nz; if (firstNzN < 8) firstNz[firstNzN++] = k; }
    }
    if (diag) {
        ReloadChat("[RELOAD] pool=%p nonzero=%d/%d", (void*)pool, nz, kScan);
        for (int i = 0; i < firstNzN; ++i) ReloadChat("[RELOAD] pool[%d]=%p", firstNz[i], (void*)q[firstNz[i]]);
    }

    // Нормальный путь: local = pool[0]. Если там пусто - ищем среди полей пула.
    for (int k = 0; k < kScan; ++k) {
        if ((q[k] & ~(uintptr_t)0xFF00000000000000ull) < 0x10000) continue;
        if (TryLocalCandidate(q[k], out)) {
            if (diag) ReloadChat("[RELOAD] local=pool[%d]=%p slot=%d cnt=%d", k, (void*)q[k], out.slot, (int)out.count);
            return true;
        }
    }
    // Запасной вариант: сам пул как "локальный игрок" и указатель из CLocalPlayer-структуры плагина
    if (TryLocalCandidate(pool, out)) { if (diag) ReloadChat("[RELOAD] local=pool itself"); return true; }
    return false;
}

bool CNetGame::ReloadLocalWeapon(bool onlyIfEmpty)
{
    static const uint8_t kClip[35] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        17,17,7,1,2,7,50,30,30,50,50,1,1}; // 22 colt, 23 silenced, 24 deagle, 25 shotgun, 26 sawn, 27 spas, 28 uzi, 29 mp5, 30 ak, 31 m4, 32 tec9, 33 rifle, 34 sniper
    WeaponVec v;
    if (!GetWeaponVec(v, !onlyIfEmpty)) {
        if (!onlyIfEmpty) ReloadChat("[RELOAD] weapon vector not found");
        return false;
    }
    auto weaponAt = [&](size_t i) { return reinterpret_cast<uint8_t*>(v.begin + i * 32); };

    if (!onlyIfEmpty) {
        for (size_t i = 0; i < v.count && i < 8; ++i) {
            const uint8_t* w = weaponAt(i);
            ReloadChat("[RELOAD] #%u type=%u st=%u clip=%u total=%u%s", (unsigned)i, (unsigned)w[0],
                       *reinterpret_cast<const uint32_t*>(w + 4), *reinterpret_cast<const uint32_t*>(w + 8),
                       *reinterpret_cast<const uint32_t*>(w + 0xC), (int)i == v.slot ? " <active" : "");
        }
    }

    // Активное оружие: по cont+0x28. Если индекс не годится - перезаряжаем все огнестрельные в векторе.
    const bool slotOk = v.slot >= 0 && (size_t)v.slot < v.count && weaponAt(v.slot)[0] >= 22 && weaponAt(v.slot)[0] <= 34;
    bool any = false;
    for (size_t i = 0; i < v.count; ++i) {
        if (slotOk && (int)i != v.slot) continue;
        uint8_t* w = weaponAt(i);
        const uint32_t type = w[0];
        if (type < 22 || type > 34) continue;
        uint32_t* clip = reinterpret_cast<uint32_t*>(w + 8);
        uint32_t* total = reinterpret_cast<uint32_t*>(w + 0xC);
        const uint32_t size = kClip[type];
        if (onlyIfEmpty) {
            // только когда обойма опустела ПОСЛЕ выстрела (было >0, стало 0, то же оружие)
            static uint32_t s_prevType = 0, s_prevClip = 0;
            const bool emptied = (s_prevType == type && s_prevClip > 0 && *clip == 0);
            s_prevType = type; s_prevClip = *clip;
            if (!emptied) continue;
        }
        bool filled = false;
        if (*clip < size && *total != 0) {
            if (ClientConfig::WeaponTotalIncludesClip) {
                // total = вся амуниция вместе с обоймой (нативный SetAmmo зажимает clip <= total)
                if (*total > *clip) { *clip = (*total < size) ? *total : size; filled = true; }
            } else {
                // total = запас БЕЗ обоймы: переносим из запаса в обойму
                const uint32_t need = size - *clip;
                const uint32_t take = (*total < need) ? *total : need;
                if (take != 0) { *clip += take; *total -= take; filled = true; }
            }
        }
        // +4 = состояние слота. Нативный поток перезарядки: StartReload (0x169F6CC) ставит 7, затем клиент шлёт запрос
        // серверу и ставит 6 ("ждём SetWeaponAmmo"). Пока состояние 6/7 (или 3 = "нет патронов") оружие не стреляет.
        // Ответ сервера (нативный SetWeaponAmmo 0x169706C) завершает это вызовом 0x18660D8(elem, ped): state := 2 и таймер
        // следующего выстрела. Сервера нет - делаем то же самое родной функцией.
        const uint32_t st = *reinterpret_cast<uint32_t*>(w + 4);
        if ((filled || !onlyIfEmpty) && (st == 3 || st == 6 || st == 7)) {
            static uintptr_t readyFn = 0; static bool s_init = false;
            if (!s_init) { s_init = true; readyFn = CGameAPI::GetBase(xorstr("CWeapon::FinishReload")); }
            if (readyFn && v.ped && CGameAPI::IsEngineRange(readyFn, 4, true))
                reinterpret_cast<void(*)(void*, uintptr_t)>(readyFn)(w, v.ped);
            else
                *reinterpret_cast<uint32_t*>(w + 4) = 2;
            filled = true;
        }
        if (!filled) continue;
        any = true;
    }
    if (!onlyIfEmpty) {
        ReloadChat("[RELOAD] slotOk=%d refilled=%d", slotOk ? 1 : 0, any ? 1 : 0);
        for (size_t i = 0; i < v.count; ++i) {
            const uint8_t* w = weaponAt(i);
            if (w[0] >= 22 && w[0] <= 34)
                ReloadChat("[RELOAD] после: type=%u st=%u clip=%u total=%u", (unsigned)w[0], *reinterpret_cast<const uint32_t*>(w + 4),
                           *reinterpret_cast<const uint32_t*>(w + 8), *reinterpret_cast<const uint32_t*>(w + 0xC));
        }
    }
    return any;
}

void CNetGame::ReloadTick()
{
    static int s_frame = 0;
    if ((++s_frame % 15) != 0) return;
    if (GetGameState() != GAMESTATE_CONNECTED) return;
    if (ReloadLocalWeapon(true)) SendReload();
}
