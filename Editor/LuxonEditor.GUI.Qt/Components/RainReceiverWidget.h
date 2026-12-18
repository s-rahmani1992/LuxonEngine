#pragma once

#include <QWidget>
#include <EngineAPI.h>
#include <Rendering/RainReceiver.h>

class RainReceiverWidget : public QWidget
{
	Q_OBJECT

public:
	RainReceiverWidget(QWidget* parent, ref<LuxonEngine::GameEntity> entity, LuxonEngine::Rendering::RainReceiver* receiver);
	~RainReceiverWidget();

private:
	ref<LuxonEngine::GameEntity> m_entity;
	LuxonEngine::Rendering::RainReceiver* m_receiver;
};
