#pragma once
#include <EngineAPI.h>
#include <Core/PostProcess.h>

class __declspec(dllexport) DecalController : public LuxonEngine::Behaviour
{
public:
	DecalController() = default;
	DecalController(LuxonEngine::DecalPostProcess* decal, Float moveSpeed, Float rotateSpeed);

	virtual void Update(Float deltaTime) override;

	inline void SetDecal(LuxonEngine::DecalPostProcess* decal) { m_decal = decal; }
	inline LuxonEngine::DecalPostProcess* GetDecal() const { return m_decal; }

	inline void SetMoveSpeed(Float speed) { m_moveSpeed = speed; }
	inline Float GetMoveSpeed() const { return m_moveSpeed; }

	inline void SetRotateSpeed(Float speed) { m_rotateSpeed = speed; }
	inline Float GetRotateSpeed() const { return m_rotateSpeed; }

private:
	LuxonEngine::DecalPostProcess* m_decal = nullptr;
	Float m_moveSpeed = 2.0f;
	Float m_rotateSpeed = 45.0f;
};
