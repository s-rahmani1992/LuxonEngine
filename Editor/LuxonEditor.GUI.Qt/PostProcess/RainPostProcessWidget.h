#pragma once

#include <QWidget>
#include <EngineAPI.h>
#include <Core/PostProcess.h>

class RainPostProcessWidget : public QWidget
{
	Q_OBJECT

public:
	RainPostProcessWidget(QWidget* parent, ref<LuxonEngine::Scene> scene, LuxonEngine::RainPostProcess* rain);
	~RainPostProcessWidget();

private:
	ref<LuxonEngine::Scene> m_scene;
	LuxonEngine::RainPostProcess* m_rain;
};
