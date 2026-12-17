#include "playerpool.h"

CRemotePlayer* CPlayerPool::GetAt(uint16_t id)
{
	if (id >= 1504) {
		return nullptr;
	}
	return m_pPlayers[id];
}

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist