// Авторы слива: @usup_dev and 
//@timemorantezz это переписанная
//версия с 16.118 на 16.221

#include "offsets.h"
#include "xorstr.h"

std::vector<COffset::stOffset> COffset::m_offsets;

void COffset::Initialise()
{
	// ===== ARM64 =====
	Add(xorstr("CNetGame::ProcessNetwork"), 0x17237D8, eArchType::ARM64);
	Add(xorstr("CNetGame::Packet_TurnLightsSync"), 0x1729194, eArchType::ARM64);
	Add(xorstr("CNetGame::Packet_GUI"), 0x17292DC, eArchType::ARM64);
	Add(xorstr("Gui::DeliverNetworkUiEvents"), 0x0, eArchType::ARM64);
	Add(xorstr("CNetGame::Packet_TrailerSync"), 0x1728850, eArchType::ARM64);
	Add(xorstr("CNetGame::m_pRakClient"), 0x3719238, eArchType::ARM64);
	Add(xorstr("CNetGame::m_iGameState"), 0x3719240, eArchType::ARM64);
	Add(xorstr("CNetGame::m_pPlayerPool"), 0x3719248, eArchType::ARM64);
	Add(xorstr("Native::GetPlayerAt"), 0x1797480, eArchType::ARM64);
	Add(xorstr("Native::GetPlayerWithLocal"), 0x17974A0, eArchType::ARM64);
	Add(xorstr("Native::StoreOnFoot"), 0x17BF1A4, eArchType::ARM64);
	Add(xorstr("Native::StoreInCar"), 0x17C24CC, eArchType::ARM64);
	Add(xorstr("Native::StorePassenger"), 0x17C4370, eArchType::ARM64);
	Add(xorstr("Native::StoreAim"), 0x17BF0DC, eArchType::ARM64);
	Add(xorstr("Native::StoreBullet"), 0x17C2FEC, eArchType::ARM64);
	Add(xorstr("Native::StoreUnoccupied"), 0x17C3AC8, eArchType::ARM64);
	Add(xorstr("CNetGame::m_pVehiclePool"), 0x3719250, eArchType::ARM64);
	Add(xorstr("CNetGame::m_pTextDrawPool"), 0x0, eArchType::ARM64);
	Add(xorstr("CNetVehiclePool::New"), 0x17C99B8, eArchType::ARM64);
	Add(xorstr("CChat::AddDebugMessage"), 0xC87E90, eArchType::ARM64);
	Add(xorstr("Native::ApplyPlayerAnimation"), 0x17A68F8, eArchType::ARM64);
	Add(xorstr("Native::ClearPlayerAnimations"), 0x17A6F1C, eArchType::ARM64);
	Add(xorstr("RakClient::Connect"), 0x1AE0CBC, eArchType::ARM64);
	Add(xorstr("RakClient::Send"), 0x1AE0FBC, eArchType::ARM64);
	Add(xorstr("RakClient::RPC"), 0x1AE16C4, eArchType::ARM64);
	Add(xorstr("RakClientInterface::Connect"), 0x1AE0D5C, eArchType::ARM64);
	Add(xorstr("RakClientInterface::Send"), 0x1AE1020, eArchType::ARM64);
	Add(xorstr("RakClientInterface::RPC"), 0x1AE1730, eArchType::ARM64);
	Add(xorstr("RakClient::IsConnected"), 0x1AE1310, eArchType::ARM64);
	Add(xorstr("RakClientInterface::IsConnected"), 0x1AE132C, eArchType::ARM64);
	Add(xorstr("ServerItem::FromJson"), 0x145BAC8, eArchType::ARM64);
	Add(xorstr("Debug::ShowCoords"), 0x0, eArchType::ARM64);
	Add(xorstr("CHudControls::SetPressed"), 0xBB1148, eArchType::ARM64);
	Add(xorstr("CWidgetButtonReloadGun::Update"), 0xC1ACB4, eArchType::ARM64);
	Add(xorstr("CWeapon::NeedsReload"), 0x197F9B8, eArchType::ARM64);
	Add(xorstr("CWeapon::FinishReload"), 0x197F9B8, eArchType::ARM64);
	Add(xorstr("ProcessCollision1"), 0xB9ED90, eArchType::ARM64);
	Add(xorstr("ProcessCollision2"), 0xB9FA38, eArchType::ARM64);
	Add(xorstr("CWorld::ProcessCollisionSectorList"), 0xBA0930, eArchType::ARM64);
	Add(xorstr("CCam::StopCamera"), 0xBB3C8C, eArchType::ARM64);
	Add(xorstr("CModelInfo::GetModelInfo"), 0xBC16A8, eArchType::ARM64);
	Add(xorstr("CPed::GetBonePosition"), 0xBC1F44, eArchType::ARM64);
	Add(xorstr("CTimeCycle::SetTimeOfDay"), 0xBDCC4C, eArchType::ARM64);
	Add(xorstr("CGame::Process"), 0xBF94F0, eArchType::ARM64);
	Add(xorstr("CPad::GetPad"), 0xC1DC44, eArchType::ARM64);
	Add(xorstr("GetPedWalkUD_vs_BBF210"), 0xC20BFC, eArchType::ARM64);
	Add(xorstr("CPad::GetPedWalkLR"), 0xC20BFC, eArchType::ARM64);
	Add(xorstr("CPad::GetPedWalkUD"), 0xC20BFC, eArchType::ARM64);
	Add(xorstr("CVehiclePool::FindPlayerVehicle"), 0xC26E58, eArchType::ARM64);
	Add(xorstr("CPlayerPool::FindPlayerPed"), 0xC273F0, eArchType::ARM64);
	Add(xorstr("CStreaming::GetStreaming"), 0xC36E3C, eArchType::ARM64);
	Add(xorstr("CStreaming::RequestModel"), 0xC38580, eArchType::ARM64);
	Add(xorstr("CStreaming::LoadAllModels"), 0xC408A0, eArchType::ARM64);
	Add(xorstr("CWorld::ProcessLineOfSight"), 0xC4C99C, eArchType::ARM64);
	Add(xorstr("CWorld::GetGroundZ"), 0xC530E0, eArchType::ARM64);
	Add(xorstr("CEntity::Render"), 0xC6B258, eArchType::ARM64);
	Add(xorstr("CChat::Process"), 0xC87D6C, eArchType::ARM64);
	Add(xorstr("CChat::AddMessage"), 0xC87E90, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_keyboardHelper_SoftwareKeyboardBridge_nativeOnKeyUp"), 0xCF2964, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_keyboardHelper_SoftwareKeyboardBridge_nativeOnKeyDown"), 0xCF2A20, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_keyboardHelper_SoftwareKeyboardBridge_nativeCommitText"), 0xCF2ADC, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_keyboardHelper_SoftwareKeyboardBridge_nativeOnSetVisible"), 0xCF2E54, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_keyboardHelper_SoftwareKeyboardBridge_nativeOnKeyboardSizeChanged"), 0xCF2F18, eArchType::ARM64);
	Add(xorstr("CRadar::SetWaypoint"), 0x12CC568, eArchType::ARM64);
	Add(xorstr("CloudsUniform"), 0xBA5C6C, eArchType::ARM64);
	Add(xorstr("CEntity::UpdateMatrix"), 0x1747710, eArchType::ARM64);
	Add(xorstr("CLocalPlayer::GetPlayerVehicle"), 0x176F0E0, eArchType::ARM64);
	Add(xorstr("CLocalPlayer::Spawn"), 0x176F598, eArchType::ARM64);
	Add(xorstr("CLocalPlayer::SendInCarSyncData"), 0x1770198, eArchType::ARM64);
	Add(xorstr("CLocalPlayer::SendOnFootSyncData"), 0x1773320, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getPlayerId"), 0x1779284, eArchType::ARM64);
	Add(xorstr("CNetGameUpdate"), 0x177A608, eArchType::ARM64);
	Add(xorstr("CNetGame::ConnectionSucceeded"), 0x177DE1C, eArchType::ARM64);
	Add(xorstr("PickupPoolNew_NEW"), 0x1796608, eArchType::ARM64);
	Add(xorstr("CPlayerPool::DeletePlayer"), 0x1797240, eArchType::ARM64);
	Add(xorstr("CNetGame::GetLocalPlayer"), 0x1795774, eArchType::ARM64);
	Add(xorstr("CPlayerPool::GetAtPlayer"), 0x1797480, eArchType::ARM64);
	Add(xorstr("CPlayerPool::Process"), 0x1797964, eArchType::ARM64);
	Add(xorstr("CNetGame::DialogRPC"), 0xC140EC, eArchType::ARM64);
	Add(xorstr("CVehiclePool::DeleteVehicle"), 0x17C919C, eArchType::ARM64);
	Add(xorstr("CVehiclePool::GetAtVehicle"), 0x17C9998, eArchType::ARM64);
	Add(xorstr("CVehiclePool::CreateVehicle"), 0x17C99B8, eArchType::ARM64);
	Add(xorstr("CVehiclePool::Process"), 0x17CA56C, eArchType::ARM64);
	Add(xorstr("CPed::ProcessBuoyancy"), 0x17FA394, eArchType::ARM64);
	Add(xorstr("CPed::SetModelIndex"), 0x17FD5D4, eArchType::ARM64);
	Add(xorstr("CPed::SetAmmo"), 0x18078B8, eArchType::ARM64);
	Add(xorstr("CPed::EnterVehicle"), 0x180C428, eArchType::ARM64);
	Add(xorstr("CPed::ProcessTurn"), 0x180CA54, eArchType::ARM64);
	Add(xorstr("CPed::Teleport"), 0x180CBB0, eArchType::ARM64);
	Add(xorstr("CPed::InflictDamage"), 0x1829BA0, eArchType::ARM64);
	Add(xorstr("CPlayerPool::GetPlayerInfo"), 0x1834B90, eArchType::ARM64);
	Add(xorstr("CWeaponManager::FindSlotForWeapon"), 0x183F08C, eArchType::ARM64);
	Add(xorstr("CWeaponManager::GiveWeapon"), 0x183F3B8, eArchType::ARM64);
	Add(xorstr("CWeaponManager::GetWeaponBySlot"), 0x183FE74, eArchType::ARM64);
	Add(xorstr("CWeaponManager::SetActiveWeaponSlot"), 0x1840240, eArchType::ARM64);
	Add(xorstr("CWeaponManager::FindSlotByWeaponId"), 0x18403AC, eArchType::ARM64);
	Add(xorstr("CWeaponManager::GiveWeaponInternal"), 0x18406AC, eArchType::ARM64);
	Add(xorstr("CCam::SetFov"), 0x186B95C, eArchType::ARM64);
	Add(xorstr("CMatrix::SetMatrix"), 0x18DC394, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_launcher_di_HelpshiftManager_nativeInit"), 0x1905FE4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_launcher_di_HelpshiftAuth_nativeRestoreSession"), 0x1906E30, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_launcher_di_HelpshiftAuth_nativeCompleteIdentityOperation"), 0x1907250, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_launcher_di_HelpshiftAuth_nativeRefreshUserHubCredentials"), 0x19072A8, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_launcher_di_HelpshiftAuth_nativePrepareIdentityForUserScopedContent"), 0x19072DC, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_sendJsonData"), 0x19087F4, eArchType::ARM64);
	Add(xorstr("JNILib::onJsonDataIncoming"), 0x1908AE0, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getJsonFromArchive"), 0x191ACA0, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_sendUpdateSystemCodedMessage"), 0x191ADF4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_setInstallationId"), 0xBA9238, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_resolveFeatureFlags"), 0x191C058, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getAdditionDownloadPatchData"), 0x191C284, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_startUpdateFlow"), 0x191C374, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_isUpdateFlowStarted"), 0x14CA0B4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_confirmUpdate"), 0x191D1E4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_declineUpdate"), 0x191D1E8, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_cancelUpdateFlow"), 0xB76E84, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_retryUpdateFlow"), 0x14CA0B4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_restartUpdateFlow"), 0x14CA0B4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_init"), 0x1971808, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_cusForegroundChanged"), 0x191E090, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_cusTelemetryNote"), 0x191E09C, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_networkConnectionChanged"), 0x191E190, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_initFileLogger"), 0x191E24C, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getCurrentPatchVersion"), 0x191E4D4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getTargetPatchVersion"), 0x191E4D4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getCurrentCdnUrl"), 0x191E69C, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getCurrentRegionName"), 0x191E784, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_initRender"), 0x191E858, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_orientationChanged"), 0x191E874, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_resize"), 0x191E8C4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_setRenderState"), 0x191E8D4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_step"), 0x191E8F0, eArchType::ARM64);
	Add(xorstr("JNI_OnLoad"), 0x191EA14, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_multiTouchEvent"), 0x191EE24, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_toggleDrawing2dStuff"), 0x191F170, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_toggleBloor"), 0x191F188, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_pauseEvent"), 0x191F1A0, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_resumeEvent"), 0x191F1A4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_onLowMemoryKillReported"), 0x191F1A8, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getPlayerVehicleType"), 0x191F578, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_isX2"), 0x191F5A0, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_requestPlayers"), 0x191F5B0, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_setMutePlayer"), 0x191F6A0, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_setDebugMenuVisible"), 0xB04AD0, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_setVolumePlayer"), 0x191F6E4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getMutePlayer"), 0x191F720, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getVolumePlayer"), 0x191F750, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_isDonateAllowed"), 0x191F788, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_sendChatMessage"), 0x191F7F8, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_removeLastCheckDateMarker"), 0x191F9E4, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_deliverNetworkEvents"), 0x191FB30, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_onUrlConfigReceived"), 0x191FCDC, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getBitmapFromAssetsAsync"), 0x191FE6C, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_getFileFromAssetsAsync"), 0x191FE6C, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_onFrameDecoded"), 0x1920334, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNILib_onMediaOpened"), 0x1920348, eArchType::ARM64);
	Add(xorstr("CAutomobile::ProcessBuoyancy"), 0x19C8FCC, eArchType::ARM64);
	Add(xorstr("CAutomobile::Teleport"), 0x19C9A74, eArchType::ARM64);
	Add(xorstr("CVehicle::ProcessDamage"), 0x19DAD78, eArchType::ARM64);
	Add(xorstr("CBike::ProcessBuoyancy"), 0x19DB1E0, eArchType::ARM64);
	Add(xorstr("CBike::Teleport"), 0x19C9A74, eArchType::ARM64);
	Add(xorstr("CBoat::Teleport"), 0x19C9A74, eArchType::ARM64);
	Add(xorstr("CVehicle::GetAppearance"), 0x1A03F64, eArchType::ARM64);
	Add(xorstr("CWeaponInfo::GetInfo"), 0x1A1F364, eArchType::ARM64);
	Add(xorstr("Connect"), 0x1AE0CBC, eArchType::ARM64);
	Add(xorstr("RakClient::Connect"), 0x1AE0D5C, eArchType::ARM64);
	Add(xorstr("Disconnect"), 0xB76E84, eArchType::ARM64);
	Add(xorstr("RAK_DISCONNECT_OFFSET"), 0x1AE0C60, eArchType::ARM64);
	Add(xorstr("RakGetLastPing"), 0x1AE10DC, eArchType::ARM64);
	Add(xorstr("IsConnected"), 0x1AE1310, eArchType::ARM64);
	Add(xorstr("RAK_ISCONNECTED_OFFSET"), 0x1AE132C, eArchType::ARM64);
	Add(xorstr("TheCamera"), 0x2289CF0, eArchType::ARM64);
	Add(xorstr("CWeapon::ms_hitboxTable"), 0x2386B74, eArchType::ARM64);
	Add(xorstr("FovGlobal"), 0x2390AE4, eArchType::ARM64);
	Add(xorstr("RenderScale"), 0x2392BC8, eArchType::ARM64);
	Add(xorstr("ScriptObjectArrayBase"), 0x2531968, eArchType::ARM64);
	Add(xorstr("GameClockHours"), 0x257AE64, eArchType::ARM64);
	Add(xorstr("GameClockMinutes"), 0x257AE68, eArchType::ARM64);
	Add(xorstr("Version"), 0x257E700, eArchType::ARM64);
	Add(xorstr("MARKER_POS_X"), 0x31C5E28, eArchType::ARM64);
	Add(xorstr("MARKER_POS_Y"), 0x31C5E2C, eArchType::ARM64);
	Add(xorstr("MARKER_POS_Z"), 0x31C5E30, eArchType::ARM64);
	Add(xorstr("TimeMultiplier"), 0x3226D2C, eArchType::ARM64);
	Add(xorstr("CNETGAME_GLOBAL_PTR"), 0x3719238, eArchType::ARM64);
	Add(xorstr("CPlayerPool_Global"), 0x3719248, eArchType::ARM64);
	Add(xorstr("CVehiclePool_Global"), 0x3719250, eArchType::ARM64);
	Add(xorstr("CPickupPool_Global"), 0x3719258, eArchType::ARM64);
	Add(xorstr("BigNametagsDistance"), 0x37193C0, eArchType::ARM64);
	Add(xorstr("C3dMarkersBase"), 0x37934D8, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNIConfig_nativeDestroy"), 0xBA8CF0, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNIConfig_nativeIsValid"), 0xBA8D00, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNIConfig_nativeGetChild"), 0xBA8D1C, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNIConfig_nativeGetIntPacked"), 0xBA8E70, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNIConfig_nativeGetFloat"), 0xBA8F14, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNIConfig_nativeGetString"), 0xBA8FCC, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNIConfig_nativeSetInt"), 0xBA9114, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNIConfig_nativeSetFloat"), 0xBA919C, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNIConfig_nativeSetString"), 0xBA9238, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_core_JNIConfig_nativeGameSettings"), 0xBA9404, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_GameRender_initGameRender"), 0x1878894, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_GameRender_nativeRequestRenderTexture"), 0x1878970, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_GameRender_nativeRequestRender"), 0x1878BC0, eArchType::ARM64);
	Add(xorstr("Java_com_blackhub_bronline_game_GameRender_nativeRequestRenderTexturePlate"), 0x1878D78, eArchType::ARM64);
	Add(xorstr("extra1"), 0x18AF1A4, eArchType::ARM64);
	Add(xorstr("x11FC7B0"), 0x1834E28, eArchType::ARM64);
	Add(xorstr("SetFov_vs_17567F0"), 0x186B8C8, eArchType::ARM64);
	
		// ===== ARM =====
	Add(xorstr("CNetGame::ProcessNetwork"), 0xDC8D31, eArchType::ARM);
	Add(xorstr("CNetGame::Packet_TurnLightsSync"), 0xDCCD0D, eArchType::ARM);
	Add(xorstr("CNetGame::Packet_GUI"), 0xDCCDB1, eArchType::ARM);
	Add(xorstr("CNetGame::Packet_TrailerSync"), 0xDCC615, eArchType::ARM);
	Add(xorstr("CNetGame::m_pRakClient"), 0x21EECB8, eArchType::ARM);
	Add(xorstr("CNetGame::m_iGameState"), 0x21EECBC, eArchType::ARM);
	Add(xorstr("CNetGame::m_pPlayerPool"), 0x21EECC0, eArchType::ARM);
	Add(xorstr("Native::GetPlayerAt"), 0xDDFB5B, eArchType::ARM);
	Add(xorstr("Native::StoreOnFoot"), 0xDFD9A1, eArchType::ARM);
	Add(xorstr("Native::StoreInCar"), 0xE00371, eArchType::ARM);
	Add(xorstr("Native::StorePassenger"), 0xE01575, eArchType::ARM);
	Add(xorstr("Native::StoreAim"), 0xDFD8F9, eArchType::ARM);
	Add(xorstr("Native::StoreBullet"), 0xE00D61, eArchType::ARM);
	Add(xorstr("Native::StoreUnoccupied"), 0xE016B5, eArchType::ARM);
	Add(xorstr("CNetGame::m_pVehiclePool"), 0x21EECC4, eArchType::ARM);
	Add(xorstr("CNetGame::m_pTextDrawPool"), 0x21EECD0, eArchType::ARM);
	Add(xorstr("CNetVehiclePool::New"), 0xE05DD1, eArchType::ARM);
	Add(xorstr("CChat::AddDebugMessage"), 0x5E56A9, eArchType::ARM);
	Add(xorstr("RakClient::Connect"), 0x103395D, eArchType::ARM);
	Add(xorstr("RakClient::Send"), 0x1033B99, eArchType::ARM);
	Add(xorstr("RakClient::RPC"), 0x10341D5, eArchType::ARM);
	Add(xorstr("RakClientInterface::Connect"), 0x10339C1, eArchType::ARM);
	Add(xorstr("RakClientInterface::Send"), 0x1033C01, eArchType::ARM);
	Add(xorstr("RakClientInterface::RPC"), 0x1034241, eArchType::ARM);
	Add(xorstr("RakClient::IsConnected"), 0x1033F85, eArchType::ARM);
	Add(xorstr("RakClientInterface::IsConnected"), 0x1033F97, eArchType::ARM);
	Add(xorstr("Debug::ShowCoords"), 0x15B4E8C, eArchType::ARM);
	Add(xorstr("CHudControls::SetPressed"), 0x9C8FCD, eArchType::ARM);
	Add(xorstr("CWidgetButtonReloadGun::Update"), 0xF3A46D, eArchType::ARM);
	Add(xorstr("CWeapon::NeedsReload"), 0xFAE079, eArchType::ARM);
	Add(xorstr("CWeapon::FinishReload"), 0xFAE141, eArchType::ARM);
}


void COffset::Add(const char* name, uintptr_t addr, eArchType arch)
{
	stOffset nOffset;
	nOffset.name = name;
	nOffset.addr = addr;
	nOffset.arch = arch;
	m_offsets.push_back(nOffset);
}

uintptr_t COffset::Get(const char* name)
{
	uintptr_t result = 0;
	for(int i = 0; i < m_offsets.size(); i++)
	{
#if defined(__aarch64__)
		if(m_offsets[i].arch == eArchType::ARM64)
#else
		if(m_offsets[i].arch == eArchType::ARM)
#endif
		{
		if(!strcasecmp(name, m_offsets[i].name.c_str()))
		{
			result = m_offsets[i].addr;
			break;
		}
		}
	}
	return result;
}