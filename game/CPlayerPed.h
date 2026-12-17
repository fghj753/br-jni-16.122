#pragma once

#include "math/matrix.h"
#include "math/vector.h"

class CPlayerPed
{
public:
	float GetWeaponRadiusOnScreen();
	void TransformToNode(CVector* vec, int node);
	uint8_t GetCurrentWeaponID();
	void* GetCurrentWeapon();
};

CMatrix* GetBoneMatrix(CPlayerPed* ped, int bone);

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist