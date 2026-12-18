#include "PostProcessListWidget.h"
#include "DecalPostProcessWidget.h"
#include "RainPostProcessWidget.h"
#include <LuxonEditorAPI.h>
#include <QMenu>
#include <QToolButton>

PostProcessListWidget::PostProcessListWidget(QWidget* parent, ref<LuxonEngine::Scene> scene)
	: QWidget(parent), m_scene(scene)
{
	QVBoxLayout* layout = new QVBoxLayout(this);
	layout->setContentsMargins(2, 2, 2, 2);
	layout->setAlignment(Qt::AlignTop | Qt::AlignHCenter);

	setStyleSheet(styleSheet() + "QToolButton { background-color: #555555; color: white; border: 1px solid #666666; border-radius: 4px; padding: 4px 18px 4px 4px; }"
		"QToolButton:hover { background-color: #606060; border-color: #2a82da; }");

	QWidget* container = new QWidget(this);
	m_containerLayout = new QVBoxLayout(container);
	m_containerLayout->setContentsMargins(0, 0, 0, 0);
	m_containerLayout->setAlignment(Qt::AlignTop);
	layout->addWidget(container);

	for (auto& postProcess : m_scene->postProcesses) {
		if (auto decal = dynamic_cast<LuxonEngine::DecalPostProcess*>(postProcess.get()))
			AddDecalWidget(decal);
		else if (auto rain = dynamic_cast<LuxonEngine::RainPostProcess*>(postProcess.get()))
			AddRainWidget(rain);
	}

	QToolButton* addButton = new QToolButton(this);
	addButton->setText("Add Post Process");
	addButton->setPopupMode(QToolButton::InstantPopup);

	QMenu* menu = new QMenu(addButton);
	menu->setStyleSheet("QMenu { background-color: #2b2b2b; color: #ffffff; }"
		"QMenu::item:selected { background-color: #3c3c3c; }");

	menu->addAction("Decal", [this]() {
		AddDecalWidget(LuxonEditor::EngineApplication::GetSceneManager()->AddPostProcess<LuxonEngine::DecalPostProcess>());
		});

	menu->addAction("Rain", [this]() {
		AddRainWidget(LuxonEditor::EngineApplication::GetSceneManager()->AddPostProcess<LuxonEngine::RainPostProcess>());
		});

	addButton->setMenu(menu);
	layout->addWidget(addButton);
}

PostProcessListWidget::~PostProcessListWidget()
{}

void PostProcessListWidget::AddDecalWidget(LuxonEngine::DecalPostProcess* decal)
{
	m_containerLayout->addWidget(new DecalPostProcessWidget(this, m_scene, decal));
}

void PostProcessListWidget::AddRainWidget(LuxonEngine::RainPostProcess* rain)
{
	m_containerLayout->addWidget(new RainPostProcessWidget(this, m_scene, rain));
}
