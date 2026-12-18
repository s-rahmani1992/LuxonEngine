#include "ComponentListWidget.h"
#include "DecalReceiverWidget.h"
#include "RainReceiverWidget.h"
#include <QLabel>
#include <QMenu>
#include <QToolButton>

ComponentListWidget::ComponentListWidget(QWidget* parent, ref<LuxonEngine::GameEntity> entity)
	: QWidget(parent), m_entity(entity)
{
	QVBoxLayout* layout = new QVBoxLayout(this);
	setObjectName("componentListWidget");
	setAttribute(Qt::WA_StyledBackground, true);
	setStyleSheet(styleSheet() + "#componentListWidget { border: 1px solid #ffffff; border-radius: 5px; padding: 5px; }"
		"QToolButton { background-color: #555555; color: white; border: 1px solid #666666; border-radius: 4px; padding: 4px 4px; }"
		"QToolButton:hover { background-color: #606060; border-color: #2a82da; }"
		"QToolButton:pressed { background-color: #2a82da; border-color: #2a82da; }");

	QLabel* titleLabel = new QLabel("Components", this);
	titleLabel->setAlignment(Qt::AlignCenter);
	QFont font = titleLabel->font();
	font.setPointSize(14);
	titleLabel->setFont(font);
	layout->addWidget(titleLabel);

	QWidget* container = new QWidget(this);
	m_containerLayout = new QVBoxLayout(container);
	m_containerLayout->setContentsMargins(0, 0, 0, 0);
	layout->addWidget(container);

	for (auto& component : m_entity->GetComponents()) {
		if (auto receiver = dynamic_cast<LuxonEngine::Rendering::DecalReceiver*>(component.get()))
			AddDecalReceiverWidget(receiver);
		else if (auto rainReceiver = dynamic_cast<LuxonEngine::Rendering::RainReceiver*>(component.get()))
			AddRainReceiverWidget(rainReceiver);
	}

	QToolButton* addButton = new QToolButton(this);
	addButton->setMinimumWidth(150);
	addButton->setText("Add Component");
	addButton->setPopupMode(QToolButton::MenuButtonPopup);

	QMenu* menu = new QMenu(addButton);
	menu->setStyleSheet("QMenu { background-color: #2b2b2b; color: #ffffff; }"
		"QMenu::item:selected { background-color: #3c3c3c; }"
		"QMenu::item:disabled { color: #808080; }");

	QAction* decalReceiverAction = menu->addAction("Decal Receiver", [this]() {
		auto receiver = std::make_unique<LuxonEngine::Rendering::DecalReceiver>();
		auto* added = receiver.get();
		m_entity->AddComponent(std::move(receiver));
		AddDecalReceiverWidget(added);
		});

	QAction* rainReceiverAction = menu->addAction("Rain Receiver", [this]() {
		auto receiver = std::make_unique<LuxonEngine::Rendering::RainReceiver>();
		auto* added = receiver.get();
		m_entity->AddComponent(std::move(receiver));
		AddRainReceiverWidget(added);
		});

	connect(menu, &QMenu::aboutToShow, this, [this, decalReceiverAction, rainReceiverAction]() {
		rainReceiverAction->setEnabled(m_entity->GetComponent<LuxonEngine::Rendering::RainReceiver>() == nullptr);
		decalReceiverAction->setEnabled(m_entity->GetComponent<LuxonEngine::Rendering::DecalReceiver>() == nullptr);
		});

	addButton->setMenu(menu);
	connect(addButton, &QToolButton::clicked, addButton, &QToolButton::showMenu);
	layout->addWidget(addButton, 0, Qt::AlignHCenter);
}

ComponentListWidget::~ComponentListWidget()
{}

void ComponentListWidget::AddDecalReceiverWidget(LuxonEngine::Rendering::DecalReceiver* receiver)
{
	m_containerLayout->addWidget(new DecalReceiverWidget(this, m_entity, receiver));
}

void ComponentListWidget::AddRainReceiverWidget(LuxonEngine::Rendering::RainReceiver* receiver)
{
	m_containerLayout->addWidget(new RainReceiverWidget(this, m_entity, receiver));
}
