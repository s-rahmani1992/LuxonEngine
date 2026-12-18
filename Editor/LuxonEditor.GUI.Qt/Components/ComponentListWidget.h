#pragma once

#include <QWidget>
#include <QBoxLayout>
#include <EngineAPI.h>
#include <Rendering/DecalReceiver.h>
#include <Rendering/RainReceiver.h>

class ComponentListWidget : public QWidget
{
	Q_OBJECT

public:
	ComponentListWidget(QWidget* parent, ref<LuxonEngine::GameEntity> entity);
	~ComponentListWidget();

private:
	void AddDecalReceiverWidget(LuxonEngine::Rendering::DecalReceiver* receiver);
	void AddRainReceiverWidget(LuxonEngine::Rendering::RainReceiver* receiver);

	ref<LuxonEngine::GameEntity> m_entity;
	QVBoxLayout* m_containerLayout;
};
