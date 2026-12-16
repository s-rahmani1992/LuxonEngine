#pragma once

#include <QWidget>
#include <EngineAPI.h>
#include <Rendering/DecalReceiver.h>

class DecalReceiverWidget : public QWidget
{
	Q_OBJECT

public:
	DecalReceiverWidget(QWidget* parent, ref<LuxonEngine::GameEntity> entity, LuxonEngine::Rendering::DecalReceiver* receiver);
	~DecalReceiverWidget();

private:
	ref<LuxonEngine::GameEntity> m_entity;
	LuxonEngine::Rendering::DecalReceiver* m_receiver;
};
