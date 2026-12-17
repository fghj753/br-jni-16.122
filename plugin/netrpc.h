#pragma once

#include "vendor/RakNet/RakNetworkFactory.h"
#include "vendor/RakNet/RakClient.h"
#include "vendor/RakNet/SAMP/SAMPRPC.h"

void RegisterRPCs(RakClientInterface* pInterface);


void OrApplyVehicleNitro(const RPCParameters* tmpl, uint16_t vehicleId, uint8_t level);

uint8_t OrNitroLevelFromComponent(uint32_t componentId);

// Режим пробы кнопки взаимодействия (ClientConfig::InteractionProbe): раз в кадр из игрового потока
void InteractionProbeTick();

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist