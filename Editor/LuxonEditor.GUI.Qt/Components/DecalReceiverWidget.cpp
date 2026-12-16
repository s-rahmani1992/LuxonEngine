#include "DecalReceiverWidget.h"
#include <QBoxLayout>
#include <QLabel>
#include <QPushButton>

DecalReceiverWidget::DecalReceiverWidget(QWidget* parent, ref<LuxonEngine::GameEntity> entity, LuxonEngine::Rendering::DecalReceiver* receiver)
	: QWidget(parent), m_entity(entity), m_receiver(receiver)
{
	QHBoxLayout* layout = new QHBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);
	setObjectName("decalReceiverWidget");
	setAttribute(Qt::WA_StyledBackground, true);
	setStyleSheet(styleSheet() + "#decalReceiverWidget { border: 1px solid #ffffff; border-radius: 5px; padding: 2px; }");

	layout->addWidget(new QLabel("Decal Receiver", this));
	layout->addStretch(1);
	QPushButton* removeButton = new QPushButton("Remove", this);
	layout->addWidget(removeButton);

	connect(removeButton, &QPushButton::clicked, this, [this]() {
		m_entity->RemoveComponent(m_receiver);
		this->deleteLater();
		});
}

DecalReceiverWidget::~DecalReceiverWidget()
{}
