// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist

#pragma once

#include <cstdint>
#include <string>

#include "vendor/RakNet/RakClient.h"
#include "vendor/RakNet/RakNetworkFactory.h"
#include "vendor/RakNet/BitStream.h"
#include "vendor/RakNet/NetworkTypes.h"
#include "vendor/nlohmann/json.hpp"

#include "plugin/netgame.h"
#include "plugin/netrpc.h"
#include "plugin/common.h"
#include "plugin.h"

extern void (*orig_CJSONTransport__OnDialogRPCIncoming)(uintptr_t thiz, int dialogid, int style, const char* header, const char* content, const char* btn1, const char* btn2);
void hook_CJSONTransport__OnDialogRPCIncoming(uintptr_t thiz, int dialogid, int style, const char* header, const char* content, const char* btn1, const char* btn2);

extern void (*orig_CNetTextDrawPool__SetServerLogo)(uintptr_t thiz, std::string url);
void hook_CNetTextDrawPool__SetServerLogo(uintptr_t thiz, std::string url);

extern void (*orig_CNetGame__ProcessNetwork)();
void hook_CNetGame__ProcessNetwork();
extern void (*orig_CGame__Process)();
void hook_CGame_Process();

extern bool (*orig_RakClient__Connect)(uintptr_t thiz, const char* host, uint16_t serverPort, uint16_t clientPort, int depreciated, const char* password);
bool hook_RakClient__Connect(uintptr_t thiz, const char* host, uint16_t serverPort, uint16_t clientPort, int depreciated, const char* password);

extern void (*orig_RakClient__RegisterAsRemoteProcedureCall)(uintptr_t thiz, BRRpcIds id, void (*functionPointer)(RPCParameters* rpcParams));
void hook_RakClient__RegisterAsRemoteProcedureCall(uintptr_t thiz, BRRpcIds id, void (*functionPointer)(RPCParameters* rpcParams));

extern bool (*orig_RakClient__Send)( uintptr_t thiz, RakNet::BitStream* bitStream, PacketPriority priority, BRPacketReliability reliability, char orderingChannel );
bool hook_RakClient__Send( uintptr_t thiz, RakNet::BitStream* bitStream, PacketPriority priority, BRPacketReliability reliability, char orderingChannel );
extern bool (*orig_RakClient__IsConnected)(uintptr_t thiz);
bool hook_RakClient__IsConnected(uintptr_t thiz);
extern uintptr_t (*orig_ServerItem__FromJson)(const void* json, uint8_t* item);
uintptr_t hook_ServerItem__FromJson(const void* json, uint8_t* item);
void HideDebugCoords();

extern bool (*orig_RakClient__RPC)( uintptr_t thiz, int uniqueID, RakNet::BitStream *bitStream, PacketPriority priority, BRPacketReliability reliability, char orderingChannel );
bool hook_RakClient__RPC( uintptr_t thiz, int uniqueID, RakNet::BitStream *bitStream, PacketPriority priority, BRPacketReliability reliability, char orderingChannel );

extern void (*orig_CChat__AddDebugMessage)(const char* format, ...);
void hook_CChat__AddDebugMessage(const char* format, ...);

extern void (*orig_KeyboardVisibility)(JNIEnv* env, jclass clazz, jint visible);
void hook_KeyboardVisibility(JNIEnv* env, jclass clazz, jint visible);
void PlayLocalChatAnimation(bool show);
void ApplyPlayerChatAnimation(uint16_t playerId, bool show);
void ChatAnimationTick();
