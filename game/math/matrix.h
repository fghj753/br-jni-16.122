#pragma once

#include "vector.h"

class CMatrix
{
public:
	float rx; 
	float ry; 
	float rz; 
	float rw; 
	float fx; 
	float fy; 
	float fz; 
	float fw; 
	float ux; 
	float uy; 
	float uz; 
	float uw; 
	float px; 
	float py; 
	float pz; 
	float pw; 
	
	void* m_attachment;
	bool m_hasRwMatrix;
	
	CVector GetPosition();
	CVector GetFront();
	CVector GetRight();
	CVector GetUp();
	
};

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist