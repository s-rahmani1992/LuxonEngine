#pragma once

#include <QWidget>
#include <EngineAPI.h>
#include <Core/PostProcess.h>

class DecalPostProcessWidget : public QWidget
{
	Q_OBJECT

public:
	DecalPostProcessWidget(QWidget* parent, ref<LuxonEngine::Scene> scene, LuxonEngine::DecalPostProcess* decal);
	~DecalPostProcessWidget();

private:
	ref<LuxonEngine::Scene> m_scene;
	LuxonEngine::DecalPostProcess* m_decal;
};
