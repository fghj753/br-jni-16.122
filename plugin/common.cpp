// Адаптация версии 16.121 -> 16.122: @ultra_snos
#include <cstddef>
#include <cstdio>
// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist

#include "game/crash_guard.h"
#include <android/log.h>
#include "common.h"
#include "../client_config.h"
#include "netgame.h"
#include "netrpc.h"
#include "plugin.h"
#include "xorstr.h"
#include <cstring>
#include <cmath>

extern RakClientInterface* pRakClient;

bool g_bInitGameProcess = false;

static constexpr uint16_t kPlayerPoolSize = 1504;

static bool IsWritableRange(uintptr_t addr, size_t bytes)
{
    // (из 16.65) На arm64 указатели кучи несут тег в старшем байте, в /proc/self/maps адреса без тега
    addr &= 0x00FFFFFFFFFFFFFFULL;
    if (addr < 0x10000 || (addr & (sizeof(void*) - 1)) != 0 || bytes == 0) return false;   // выравнивание: 8 на arm64, 4 на arm32
    if (addr > static_cast<uintptr_t>(-1) - bytes) return false;
    FILE* maps = std::fopen("/proc/self/maps", "r");
    if (!maps) return false;
    bool ok = false;
    char line[256];
    while (std::fgets(line, sizeof(line), maps)) {
        unsigned long long b = 0, e = 0;
        char perms[5] = {};
        if (std::sscanf(line, "%llx-%llx %4s", &b, &e, perms) != 3) continue;
        if (addr >= b && addr + bytes <= e) { ok = (perms[0] == 'r' && perms[1] == 'w'); break; }
    }
    std::fclose(maps);
    return ok;
}

static void UpdateRemotePlayerName(CRemotePlayer* remotePlayer, const char* name, size_t nameLen)
{
    // 16.116: нативный ServerJoin (0x16338B0) сам читает ник и создаёт игрока (CNetPlayerPool::New 0x1630E7C).
    // Раскладка настоящего объекта игрока другая, чем у CRemotePlayer из 16.65: запись m_szName (+0x10, 25 байт) затирала
    // соседние поля/кучу - отсюда краши с адресом-текстом (0x7265696e6961.. = байты ника) в 0x1698C64 / 0x1631ACC.
    if (!ClientConfig::WriteRemoteNameToStruct) {
        return;
    }
    if (!remotePlayer) {
        return;
    }

    if (!IsWritableRange(reinterpret_cast<uintptr_t>(remotePlayer), offsetof(CRemotePlayer, m_szName) + sizeof(remotePlayer->m_szName))) {
        return;   // указатель игрока битый - не пишем (иначе краш)
    }
    std::memset(remotePlayer->m_szName, 0, sizeof(remotePlayer->m_szName));
    if (!name || nameLen == 0) {
        return;
    }

    if (nameLen >= sizeof(remotePlayer->m_szName)) {
        nameLen = sizeof(remotePlayer->m_szName) - 1;
    }

    std::memcpy(remotePlayer->m_szName, name, nameLen);
}

int ConvertBRIDToSampID(BRRpcIds value)
{
    if(value == BR_RPC_ClientJoin) { return RPC_ClientJoin; }
    if(value == BR_RPC_InitGame) { return RPC_InitGame; }
	if(value == BR_RPC_ConnectionRejected) { return RPC_ConnectionRejected; }
    if(value == BR_RPC_ServerJoin) { return RPC_ServerJoin; }
    if(value == BR_RPC_ServerQuit) { return RPC_ServerQuit; }
    if(value == BR_RPC_ServerCommand) { return RPC_ServerCommand; }
    if(value == BR_RPC_RequestClass) { return RPC_RequestClass; }
    if(value == BR_RPC_RequestSpawn) { return RPC_RequestSpawn; }
    if(value == BR_RPC_Spawn) { return RPC_Spawn; }
    if(value == BR_RPC_ScrSetSpawnInfo) { return RPC_ScrSetSpawnInfo; }
    if(value == BR_RPC_Chat) { return RPC_Chat; }
    if(value == BR_RPC_ChatBubble) { return RPC_ChatBubble; }
    if(value == BR_RPC_ClientMessage) { return RPC_ClientMessage; }
    if(value == BR_RPC_ShowDialog) { return RPC_ScrDialogBox; }
    if(value == BR_RPC_WorldTime) { return RPC_WorldTime; }
    if(value == BR_RPC_SetTimeEx) { return RPC_SetTimeEx; }
    if(value == BR_RPC_Weather) { return RPC_Weather; }
    if(value == BR_RPC_ScrSetInterior) { return RPC_ScrSetInterior; }
    if(value == BR_RPC_ScrHaveSomeMoney) { return RPC_ScrHaveSomeMoney; }
    if(value == BR_RPC_ScrResetMoney) { return RPC_ScrResetMoney; }
    if(value == BR_RPC_Pickup) { return RPC_Pickup; }
    if(value == BR_RPC_DestroyPickup) { return RPC_DestroyPickup; }
    if(value == BR_RPC_PickedUpPickup) { return RPC_PickedUpPickup; }
    if(value == BR_RPC_SetInteriorId) { return RPC_SetInteriorId; }
    if(value == BR_RPC_ScmEvent) { return RPC_ScmEvent; }
    if(value == BR_RPC_Death) { return RPC_Death; }
    if(value == BR_RPC_SetCheckpoint) { return RPC_SetCheckpoint; }
    if(value == BR_RPC_DisableCheckpoint) { return RPC_DisableCheckpoint; }
    if(value == BR_RPC_SetRaceCheckpoint) { return RPC_SetRaceCheckpoint; }
    if(value == BR_RPC_DisableRaceCheckpoint) { return RPC_DisableRaceCheckpoint; }
    if(value == BR_RPC_WorldActorAdd) { return RPC_ShowActor; }
    if(value == BR_RPC_WorldActorRemove) { return RPC_HideActor; }
    if(value == BR_RPC_ScrSetActorPos) { return RPC_SetActorPos; }
    if(value == BR_RPC_ScrSetActorFacingAngle) { return RPC_SetActorFacingAngle; }
    if(value == BR_RPC_ScrSetActorHealth) { return RPC_SetActorHealth; }
    if(value == BR_RPC_ScrApplyActorAnimation) { return RPC_ScrApplyActorAnimation; }
    if(value == BR_RPC_ScrClearActorAnimations) { return RPC_ScrClearActorAnimations; }
    if(value == BR_RPC_ActorGiveDamage) { return RPC_GiveActorDamage; }
    if(value == BR_RPC_WorldPlayerDeath) { return RPC_WorldPlayerDeath; }
    if(value == BR_RPC_WorldPlayerAdd) { return RPC_WorldPlayerAdd; }
    if(value == BR_RPC_WorldPlayerRemove) { return RPC_WorldPlayerRemove; }
    if(value == BR_RPC_ScrShowNameTag) { return RPC_ScrShowNameTag; }
    if(value == BR_RPC_ScrSetPlayerName) { return RPC_ScrSetPlayerName; }
    if(value == BR_RPC_ScrSetPlayerPos) { return RPC_ScrSetPlayerPos; }
    if(value == BR_RPC_ScrSetPlayerPosFindZ) { return RPC_ScrSetPlayerPosFindZ; }
    if(value == BR_RPC_ScrTogglePlayerControllable) { return RPC_ScrTogglePlayerControllable; }
    if(value == BR_RPC_ScrSetPlayerHealth) { return RPC_ScrSetPlayerHealth; }
    if(value == BR_RPC_ScrSetPlayerArmour) { return RPC_ScrSetPlayerArmour; }
    if(value == BR_RPC_ScrSetFightingStyle) { return RPC_ScrSetFightingStyle; }
    if(value == BR_RPC_ScrGivePlayerWeapon) { return RPC_ScrGivePlayerWeapon; }
    if(value == BR_RPC_ScrResetPlayerWeapons) { return RPC_ScrResetPlayerWeapons; }
    if(value == BR_RPC_ScrSetArmedWeapon) { return RPC_SetArmedWeapon; }
    if(value == BR_RPC_ScrSetWeaponAmmo) { return RPC_ScrSetWeaponAmmo; }
    if(value == BR_RPC_ScrSetPlayerVelocity) { return RPC_ScrSetPlayerVelocity; }
    if(value == BR_RPC_ScrSetPlayerColor) { return RPC_ScrSetPlayerColor; }
    if(value == BR_RPC_ScrSetPlayerSkin) { return RPC_ScrSetPlayerSkin; }
    if(value == BR_RPC_ScrSetPlayerAttachedObject) { return RPC_ScrSetPlayerAttachedObject; }
    if(value == BR_RPC_ScrAttachObjectToPlayer) { return RPC_ScrAttachObjectToPlayer; }
    if(value == BR_RPC_ScrSetPlayerWantedLevel) { return RPC_ScrSetPlayerWantedLevel; }
    if(value == BR_RPC_ScrSetPlayerFacingAngle) { return RPC_ScrSetPlayerFacingAngle; }
    if(value == BR_RPC_ScrSetPlayerDrunkLevel) { return RPC_ScrSetPlayerDrunkLevel; }
    if(value == BR_RPC_ScrSetPlayerColor) { return RPC_ScrSetPlayerColor; }
    if(value == BR_RPC_ScrApplyAnimation) { return RPC_ScrApplyPlayerAnimation; }
    if(value == BR_RPC_ScrClearAnimations) { return RPC_ScrClearPlayerAnimations; }
    if(value == BR_RPC_ScrPutPlayerInVehicle) { return RPC_ScrPutPlayerInVehicle; }
    if(value == BR_RPC_ScrRemovePlayerFromVehicle) { return RPC_ScrRemovePlayerFromVehicle; }
    if(value == BR_RPC_ScrSetCameraBehindPlayer) { return RPC_ScrSetCameraBehindPlayer; }
    if(value == BR_RPC_ScrSetCameraLookAt) { return RPC_ScrSetCameraLookAt; }
    if(value == BR_RPC_ScrSetCameraPos) { return RPC_ScrSetCameraPos; }
    if(value == BR_RPC_ScrInterpolateCamera) { return RPC_ScrInterpolateCamera; }
    if(value == BR_RPC_EnterVehicle) { return RPC_EnterVehicle; }
    if(value == BR_RPC_ExitVehicle) { return RPC_ExitVehicle; }
    if(value == BR_RPC_ScrSetMapIcon) { return RPC_ScrSetMapIcon; }
    if(value == BR_RPC_ScrDisableMapIcon) { return RPC_ScrDisableMapIcon; }
    if(value == BR_RPC_ScrTogglePlayerSpectating) { return RPC_ScrTogglePlayerSpectating; }
    if(value == BR_RPC_ScrPlayerSpectatePlayer) { return RPC_ScrPlayerSpectatePlayer; }
    if(value == BR_RPC_ScrPlayerSpectateVehicle) { return RPC_ScrPlayerSpectateVehicle; }
    if(value == BR_RPC_ScrAddGangZone) { return RPC_ScrAddGangZone; }
    if(value == BR_RPC_ScrFlashGangZone) { return RPC_ScrFlashGangZone; }
    if(value == BR_RPC_ScrStopFlashGangZone) { return RPC_ScrStopFlashGangZone; }
    if(value == BR_RPC_ScrRemoveGangZone) { return RPC_ScrRemoveGangZone; }
    if(value == BR_RPC_ScrSetSpecialAction) { return RPC_ScrSetSpecialAction; }
    if(value == BR_RPC_ScrAttachTrailerToVehicle) { return RPC_ScrAttachTrailerToVehicle; }
    if(value == BR_RPC_ScrDetachTrailerFromVehicle) { return RPC_ScrDetachTrailerFromVehicle; }
    if(value == BR_RPC_ScrCreateObject) { return RPC_ScrCreateObject; }
    if(value == BR_RPC_ScrDestroyObject) { return RPC_ScrDestroyObject; }
    if(value == BR_RPC_ScrSetObjectRotation) { return RPC_ScrSetObjectRotation; }
    if(value == BR_RPC_ScrMoveObject) { return RPC_ScrMoveObject; }
    if(value == BR_RPC_ScrStopObject) { return RPC_ScrStopObject; }
    if(value == BR_RPC_WorldVehicleAdd) { return RPC_WorldVehicleAdd; }
    if(value == BR_RPC_WorldVehicleRemove) { return RPC_WorldVehicleRemove; }
    if(value == BR_RPC_VehicleDestroyed) { return RPC_VehicleDestroyed; }
    if(value == BR_RPC_ScrSetVehicleHealth) { return RPC_ScrSetVehicleHealth; }
    if(value == BR_RPC_ScrSetVehiclePos) { return RPC_ScrSetVehiclePos; }
    if(value == BR_RPC_ScrSetVehicleVelocity) { return RPC_ScrSetVehicleVelocity; }
    if(value == BR_RPC_ScrVehicleParams) { return RPC_ScrVehicleParams; }
    if(value == BR_RPC_SetVehicleParamsEx) { return RPC_ScrVehicleParamsEx; }
    if(value == BR_RPC_ScrSetVehicleZAngle) { return RPC_ScrSetVehicleZAngle; }
    if(value == BR_RPC_ScrLinkVehicleToInterior) { return RPC_ScrLinkVehicle; }
    if(value == BR_RPC_ScrDisplayGameText) { return RPC_ScrDisplayGameText; }
    if(value == BR_RPC_ScrSelectTextDraw) { return RPC_ScrSelectTextDraw; }
    if(value == BR_RPC_ClickTextDraw) { return RPC_ClickTextDraw; }
    if(value == BR_RPC_ScrShowTextDraw) { return RPC_ScrShowTextDraw; }
    if(value == BR_RPC_ScrEditTextDraw) { return RPC_ScrEditTextDraw; }
    if(value == BR_RPC_ScrHideTextDraw) { return RPC_ScrHideTextDraw; }
    if(value == BR_RPC_ScrCreateExplosion) { return RPC_ScrCreateExplosion; }
    if(value == BR_RPC_DialogResponse) { return RPC_DialogResponse; }
    if(value == BR_RPC_MapMarker) { return RPC_MapMarker; }
    if(value == BR_RPC_UpdateScoresPingsIPs) { return RPC_UpdateScoresPingsIPs; }
    if(value == BR_RPC_PlayerGiveTakeDamage) { return RPC_PlayerGiveTakeDamage; }
    if(value == BR_RPC_ScrPlaySound) { return RPC_ScrPlaySound; }
    if(value == BR_RPC_ScrPlayAudioStream) { return RPC_PlayAudioStream; }
    if(value == BR_RPC_ScrStopAudioStream) { return RPC_StopAudioStream; }
    if(value == BR_RPC_Create3DTextLabel) { return RPC_ScrCreate3DTextLabel; }
    if(value == BR_RPC_ScrCustomizeVehicle) { return RPC_ScrCustomizeVehicle; }
    if(value == BR_RPC_ScrCommonStuff) { return RPC_ScrCommonStuff; }
    if(value == BR_RPC_CreateWaypoint)  { return RPC_ScrCreateWayPoint; }
    if(value == BR_RPC_DestroyWaypoint) { return RPC_ScrDestroyWayPoint; }

    return -1;
}

PacketReliability ConvertBRToSampReliability(BRPacketReliability reliability)
{
	if(reliability == BR_RELIABILITY_UNRELIABLE) { return UNRELIABLE; }
	if(reliability == BR_RELIABILITY_UNRELIABLE_SEQUENCED) { return UNRELIABLE_SEQUENCED; }
	if(reliability == BR_RELIABILITY_RELIABLE) { return RELIABLE; }
	if(reliability == BR_RELIABILITY_RELIABLE_ORDERED) { return RELIABLE_ORDERED; }
	if(reliability == BR_RELIABILITY_RELIABLE_SEQUENCED) { return RELIABLE_SEQUENCED; }
    return RELIABLE_ORDERED;
}

uint8_t SanitizeSpecialAction(uint8_t action, bool outgoing, uint16_t playerId)
{
#if BR_BLOCK_CUFFED_SYNC
    if(action == BR_SPECIAL_ACTION_CUFFED) { return 0; }
#endif
    constexpr int kSlots = 1504 + 1;
    constexpr int kStablePackets = 4;
    struct State { uint8_t stable; uint8_t cand; uint8_t cnt; };
    static State s_state[kSlots] = {};
    const int slot = outgoing ? (kSlots - 1) : (playerId < kSlots - 1 ? playerId : kSlots - 1);
    State& st = s_state[slot];
    if(action == st.stable) { st.cnt = 0; return st.stable; }
    if(action != BR_SPECIAL_ACTION_CUFFED && st.stable != BR_SPECIAL_ACTION_CUFFED) {
        st.stable = action; st.cnt = 0;
        return action;
    }
    if(st.cnt == 0 || st.cand != action) { st.cand = action; st.cnt = 1; }
    else if(st.cnt < 255) { st.cnt++; }
    if(st.cnt >= kStablePackets) { st.stable = action; st.cnt = 0; }
    return st.stable;
}

void ConvertBROnFootSyncToSampSync(RakNet::BitStream* bs, BROnFootSyncData data)
{
    bs->WriteBits((const unsigned char *)&data.lrAnalogLeftStick, 16);
    bs->WriteBits((const unsigned char *)&data.udAnalogLeftStick, 16);
    bs->WriteBits((const unsigned char *)&data.wKeys, 16);
    bs->WriteBits((const unsigned char *)&data.vecPos, 96);
    bs->WriteBits((const unsigned char *)&data.quatw, 32);
    bs->WriteBits((const unsigned char *)&data.quatx, 32);
    bs->WriteBits((const unsigned char *)&data.quaty, 32);
    bs->WriteBits((const unsigned char *)&data.quatz, 32);
    bs->WriteBits((const unsigned char *)&data.health, 8);
    bs->WriteBits((const unsigned char *)&data.armour, 8);
    bs->WriteBits((const unsigned char *)&data.byteCurrentWeapon, 8);
    bs->WriteBits((const unsigned char *)&data.byteSpecialAction, 8);
    bs->WriteBits((const unsigned char *)&data.vecMoveSpeed, 96);
    bs->WriteBits((const unsigned char *)&data.vecSurfOffsets, 96);
    bs->WriteBits((const unsigned char *)&data.wSurfInfo, 16);
    bs->WriteBits((const unsigned char *)&data.dwAnimation, 32);
}

void ConvertBRInCarSyncToSampSync(RakNet::BitStream* bs, BRInCarSyncData data)
{
    bs->WriteBits((const unsigned char *)&data.VehicleID, 16);
    bs->WriteBits((const unsigned char *)&data.lrAnalogLeftStick, 16);
    bs->WriteBits((const unsigned char *)&data.udAnalogLeftStick, 16);
    bs->WriteBits((const unsigned char *)&data.wKeys, 16);
    bs->WriteBits((const unsigned char *)&data.quatw, 32);
    bs->WriteBits((const unsigned char *)&data.quatx, 32);
    bs->WriteBits((const unsigned char *)&data.quaty, 32);
    bs->WriteBits((const unsigned char *)&data.quatz, 32);
    bs->WriteBits((const unsigned char *)&data.vecPos.x, 32);
	bs->WriteBits((const unsigned char *)&data.vecPos.y, 32);
	bs->WriteBits((const unsigned char *)&data.vecPos.z, 32);
    bs->WriteBits((const unsigned char *)&data.vecMoveSpeed.x, 32);
	bs->WriteBits((const unsigned char *)&data.vecMoveSpeed.y, 32);
	bs->WriteBits((const unsigned char *)&data.vecMoveSpeed.z, 32);
    bs->WriteBits((const unsigned char *)&data.fCarHealth, 32);
    bs->WriteBits((const unsigned char *)&data.playerHealth, 8);
    bs->WriteBits((const unsigned char *)&data.playerArmour, 8);
    bs->WriteBits((const unsigned char *)&data.byteCurrentWeapon, 8);
    bs->WriteBits((const unsigned char *)&data.byteSirenOn, 8);
    bs->WriteBits((const unsigned char *)&data.byteLandingGearState, 8);
    bs->WriteBits((const unsigned char *)&data.TrailerID, 16);
	float fTrainSpeed = 0;
	bs->WriteBits((const unsigned char *)&fTrainSpeed, 32);
	
}

void ConvertBRPassengerSyncToSampSync(RakNet::BitStream* bs, BRPassengerSyncData data)
{
    bs->WriteBits((const unsigned char *)&data.VehicleID, 16);
	uint8_t combinedByte = static_cast<uint8_t>((data.byteSeatFlags & 0x7F) | ((data.byteDriveBy & 0x01) << 7));
    bs->WriteBits((const unsigned char *)&combinedByte, 8);
    bs->WriteBits((const unsigned char *)&data.byteCurrentWeapon, 8);
    bs->WriteBits((const unsigned char *)&data.playerHealth, 8);
    bs->WriteBits((const unsigned char *)&data.playerArmour, 8);
    bs->WriteBits((const unsigned char *)&data.lrAnalog, 16);
    bs->WriteBits((const unsigned char *)&data.udAnalog, 16);
    bs->WriteBits((const unsigned char *)&data.wKeys, 16);
	bs->WriteBits((const unsigned char *)&data.vecPos, 96);
}

bool IsRPCNeedFix(int rpcId)
{
	if(rpcId == RPC_WorldPlayerAdd) {
		return true;
	}
	if(rpcId == RPC_ScrDialogBox) {
		return true;
	}
	if(rpcId == RPC_WorldVehicleAdd) { return true; }
	if(rpcId == RPC_ServerJoin) { return true; }
	if(rpcId == RPC_ScrSetPlayerName) { return true; }
	if(rpcId == RPC_ScrSetSpawnInfo) {
		RakNet::BitStream bs;
		pRakClient->RPC(&RPC_RequestSpawn, &bs, HIGH_PRIORITY, RELIABLE, 0, false, UNASSIGNED_NETWORK_ID, 0);
		return true;
	}
	return false;
}

struct NewVehicleFix
{
	char VehicleID[2];
	char iVehicleType[4];
	char pos[12];
	char fRotation[4];
	char color[2];
	char health[4];
	char reserved[172 - 28];
};

static void FixBrokenRPCImpl(int rpcId, RPCParameters* rpcParams, void (*staticFunc)(RPCParameters*))
{
	if (!rpcParams || !staticFunc) {
		return;
	}

	const unsigned int inputByteCount = (rpcParams->numberOfBitsOfData + 7u) / 8u;
	if (inputByteCount != 0 && !rpcParams->input) {
		return;
	}

	RakNet::BitStream bsData(rpcParams->input, inputByteCount, false);
	bsData.SetWriteOffset(rpcParams->numberOfBitsOfData);
	if(rpcId == RPC_InitGame) {
		g_bInitGameProcess = true;
		staticFunc(rpcParams);
		g_bInitGameProcess = false;
		return;
	}
	if(rpcId == RPC_ScrDialogBox) {
		 uint16_t dialogId = 0;
         if (!bsData.Read(dialogId)) return;
         CNetGame::m_nLastSAMPDialogID.store(dialogId);
	}
	if(rpcId == RPC_WorldPlayerAdd) {
		uint16_t playerId = 0;
		uint8_t teamId = 0;
		uint32_t skinId = 0;
		uint32_t dwColor = 0;
		CVector vecPos = {};
		float fHeading = 0.0f;
		uint8_t byteFightingStyle = 4;

		if (!bsData.Read(playerId) ||
			!bsData.Read(teamId) ||
			!bsData.Read(skinId) ||
			!bsData.Read(vecPos.x) ||
			!bsData.Read(vecPos.y) ||
			!bsData.Read(vecPos.z) ||
			!bsData.Read(fHeading) ||
			!bsData.Read(dwColor) ||
			!bsData.Read(byteFightingStyle)) {
			return;
		}

		if (playerId >= kPlayerPoolSize ||
			!std::isfinite(vecPos.x) ||
			!std::isfinite(vecPos.y) ||
			!std::isfinite(vecPos.z) ||
			!std::isfinite(fHeading)) {
			return;
		}

		RakNet::BitStream bsRepair;
		bsRepair.Write(playerId);
		bsRepair.Write(skinId);
		bsRepair.Write(vecPos.x);
		bsRepair.Write(vecPos.y);
		bsRepair.Write(vecPos.z);
		bsRepair.Write(fHeading);
		
		bsRepair.Write(byteFightingStyle);
		float maxHAvalue = 100.f;
		bsRepair.Write(maxHAvalue);
		bsRepair.Write(maxHAvalue);

		RPCParameters repairedParams = *rpcParams;
		repairedParams.input = bsRepair.GetData();
		repairedParams.numberOfBitsOfData = bsRepair.GetNumberOfBitsUsed();
		staticFunc(&repairedParams);
		return;
	}
	if(rpcId == RPC_WorldVehicleAdd) {
		uint16_t VehicleID;
		int iVehicleType;
        float vecPos[3], fRotation, fHealth;
        uint16_t color;
        
        if (rpcParams->numberOfBitsOfData < 224 ||
            !bsData.Read(VehicleID) ||
            !bsData.Read(iVehicleType) ||
            !bsData.Read(vecPos[0]) ||
            !bsData.Read(vecPos[1]) ||
            !bsData.Read(vecPos[2]) ||
            !bsData.Read(fRotation) ||
            !bsData.Read(color) ||
            !bsData.Read(fHealth)) {
            return;
        }
        if (VehicleID >= 2000 || iVehicleType < 400 || iVehicleType > 30000 ||
            !std::isfinite(vecPos[0]) || !std::isfinite(vecPos[1]) ||
            !std::isfinite(vecPos[2]) || !std::isfinite(fRotation) ||
            !std::isfinite(fHealth) || fHealth < 0.0f || fHealth > 100000.0f) {
            return;
        }
		
		CNetGame::SetVehicleModel(VehicleID, iVehicleType);

		NewVehicleFix newVehBuff = {0};
		
		memcpy(&newVehBuff.VehicleID, &VehicleID, 2);
		memcpy(&newVehBuff.iVehicleType, &iVehicleType, 4);
		memcpy(&newVehBuff.pos, &vecPos, 12);
		memcpy(&newVehBuff.fRotation, &fRotation, 4);
		memcpy(&newVehBuff.color, &color, 2);
		memcpy(&newVehBuff.health, &fHealth, 4);
		
        uintptr_t base = CGameAPI::GetBase(xorstr("CNetVehiclePool::New"));
        uintptr_t vehPoolAddr = CGameAPI::GetBase(xorstr("CNetGame::m_pVehiclePool"));
        if (base && vehPoolAddr) {
            uintptr_t vehPool = *(uintptr_t *)(vehPoolAddr);
            if (vehPool) {
                reinterpret_cast<void(*)(uintptr_t, NewVehicleFix *, int)>(base)(vehPool, &newVehBuff, 0);

                uint8_t interior = 0, lights = 0, tires = 0, siren = 0;
                uint32_t doors = 0, panels = 0;
                uint8_t mods[14] = {};
                if (bsData.Read(interior) && bsData.Read(doors) && bsData.Read(panels) &&
                    bsData.Read(lights) && bsData.Read(tires) && bsData.Read(siren) &&
                    bsData.ReadBits(mods, sizeof(mods) * 8)) {
                    for (uint8_t m : mods) {
                        const uint8_t level = m ? OrNitroLevelFromComponent(static_cast<uint32_t>(m) + 999u) : 0;
                        if (level) {
                            OrApplyVehicleNitro(rpcParams, VehicleID, level);
                            break;
                        }
                    }
                }
            }
        }
        return;
	}        
	if(rpcId == RPC_ServerJoin) {
		uint16_t playerId = 0;
		uint32_t playerColor = 0;
		uint8_t isNpc = 0;
		uint8_t nickNameLen = 0;
		char nickName[25] = {0};

		if (!bsData.Read(playerId) ||
			!bsData.Read(playerColor) ||
			!bsData.Read(isNpc) ||
			!bsData.Read(nickNameLen)) {
			return;
		}

		// Фикс ника из 16.65: слишком длинный ник обрезаем до 24 символов (а не отбрасываем весь RPC - иначе игрок не появляется)
		const uint8_t maxNameLen = static_cast<uint8_t>(sizeof(nickName) - 1);
		const uint8_t origNickLen = nickNameLen;
		if (nickNameLen > maxNameLen) nickNameLen = maxNameLen;
		if (playerId >= kPlayerPoolSize ||
			nickNameLen == 0 ||
			isNpc > 1 ||
			bsData.GetNumberOfUnreadBits() < static_cast<int>(nickNameLen) * 8) {
			return;
		}

		if (!bsData.Read(nickName, nickNameLen)) {
			return;
		}
		nickName[nickNameLen] = 0;
		if (origNickLen > maxNameLen) {
			CrashGuard::BRLog(ANDROID_LOG_WARN, "BRPlugin", "NICK: ник игрока %u обрезан: %u -> %u байт", (unsigned)playerId, (unsigned)origNickLen, (unsigned)maxNameLen);
		}

		RakNet::BitStream repairedPacket;
		const uint32_t brExtraField1 = 0;
		const uint32_t brExtraField2 = 0;
		repairedPacket.Write(playerId);
		repairedPacket.Write(playerColor);
		repairedPacket.Write(brExtraField1);
		repairedPacket.Write(brExtraField2);
		repairedPacket.Write(isNpc);
		repairedPacket.Write(nickNameLen);
		repairedPacket.Write(nickName, nickNameLen);

		RPCParameters repairedParams = *rpcParams;
		repairedParams.input = repairedPacket.GetData();
		repairedParams.numberOfBitsOfData = repairedPacket.GetNumberOfBitsUsed();
		staticFunc(&repairedParams);

		CPlayerPool* pool = CNetGame::GetPlayerPool();
		if (pool) {
			CRemotePlayer* remote_player = pool->GetAt(playerId);
			UpdateRemotePlayerName(remote_player, nickName, nickNameLen);
		}
		return;
    }

    if(rpcId == RPC_ScrSetPlayerName) {
        uint16_t playerId = 0;
        uint8_t nickNameLen = 0;
        char nickName[25] = {0};

        if (!bsData.Read(playerId) || !bsData.Read(nickNameLen)) {
            return;
        }

        // Фикс ника из 16.65: длинный ник обрезаем, а не отбрасываем
        const uint8_t maxNameLen = static_cast<uint8_t>(sizeof(nickName) - 1);
        if (nickNameLen > maxNameLen) nickNameLen = maxNameLen;
        const int requiredBits = static_cast<int>(nickNameLen) * 8;
        if (playerId >= kPlayerPoolSize ||
            nickNameLen == 0 ||
            bsData.GetNumberOfUnreadBits() < requiredBits) {
            return;
        }

        if (!bsData.Read(nickName, nickNameLen)) {
            return;
        }
        nickName[nickNameLen] = 0;

        staticFunc(rpcParams);

        CPlayerPool* pool = CNetGame::GetPlayerPool();
        if (pool) {
            CRemotePlayer* remote_player = pool->GetAt(playerId);
            UpdateRemotePlayerName(remote_player, nickName, nickNameLen);
        }
        return;
    }
	
	staticFunc(rpcParams);
}

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist

// Все RPC от сервера проходят через защищённую обёртку: сбой при разборе или в обработчике игры
// отбрасывает только этот пакет, а не роняет клиент.
namespace {
struct RpcCall { int id; RPCParameters* params; void (*fn)(RPCParameters*); };
void RpcTrampoline(void* a) { auto* c = static_cast<RpcCall*>(a); FixBrokenRPCImpl(c->id, c->params, c->fn); }
}

void FixBrokenRPC(int rpcId, RPCParameters* rpcParams, void (*staticFunc)(RPCParameters*))
{
	RpcCall call { rpcId, rpcParams, staticFunc };
	if (!CrashGuard::RunGuarded(RpcTrampoline, &call)) {
		static unsigned logged = 0;
		if (logged++ < 32u) CrashGuard::BRLog(ANDROID_LOG_ERROR, "BRPlugin", "RPC %d: сбой подавлен, пакет отброшен", rpcId);
	}
}
