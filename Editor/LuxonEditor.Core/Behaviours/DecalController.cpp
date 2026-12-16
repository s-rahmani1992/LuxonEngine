#include "DecalController.h"
#include "Platform/CommonWin.h"
#include <cmath>

DecalController::DecalController(LuxonEngine::DecalPostProcess* decal, Float moveSpeed, Float rotateSpeed)
	:m_decal(decal), m_moveSpeed(moveSpeed), m_rotateSpeed(rotateSpeed)
{
}

void DecalController::Update(Float deltaTime)
{
	if (m_decal == nullptr || (GetKeyState(VK_RBUTTON) & 0x80)) {
		return;
	}

	const Float distance = deltaTime * m_moveSpeed;

	if (GetKeyState('W') & 0x80) {
		m_decal->position.y += distance;
	}

	if (GetKeyState('S') & 0x80) {
		m_decal->position.y -= distance;
	}

	if (GetKeyState('A') & 0x80) {
		m_decal->position.x -= distance;
	}

	if (GetKeyState('D') & 0x80) {
		m_decal->position.x += distance;
	}

	if (GetKeyState('R') & 0x80) {
		m_decal->angleDeg = std::fmod(m_decal->angleDeg + deltaTime * m_rotateSpeed, 360.0f);
	}
}
