#pragma once

#include <QWidget>
#include <QBoxLayout>
#include <EngineAPI.h>
#include <Core/PostProcess.h>

class PostProcessListWidget : public QWidget
{
	Q_OBJECT

public:
	PostProcessListWidget(QWidget* parent, ref<LuxonEngine::Scene> scene);
	~PostProcessListWidget();

private:
	void AddDecalWidget(LuxonEngine::DecalPostProcess* decal);
	void AddRainWidget(LuxonEngine::RainPostProcess* rain);

	ref<LuxonEngine::Scene> m_scene;
	QVBoxLayout* m_containerLayout;
};
