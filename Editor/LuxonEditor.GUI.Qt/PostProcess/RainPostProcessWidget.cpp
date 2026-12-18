#include "RainPostProcessWidget.h"
#include <Widgets/QFloatField.h>
#include <LuxonEditorAPI.h>
#include <QBoxLayout>
#include <QLabel>
#include <QPushButton>

RainPostProcessWidget::RainPostProcessWidget(QWidget* parent, ref<LuxonEngine::Scene> scene, LuxonEngine::RainPostProcess* rain)
	: QWidget(parent), m_scene(scene), m_rain(rain)
{
	QVBoxLayout* layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);
	setObjectName("rainPostProcessWidget");
	setAttribute(Qt::WA_StyledBackground, true);
	setStyleSheet(styleSheet() + "#rainPostProcessWidget { border: 1px solid #ffffff; border-radius: 5px; padding: 2px; }");

	QHBoxLayout* titleLayout = new QHBoxLayout();
	titleLayout->addWidget(new QLabel("Rain", this));
	titleLayout->addStretch(1);
	QPushButton* removeButton = new QPushButton("Remove", this);
	titleLayout->addWidget(removeButton);
	layout->addLayout(titleLayout);

	connect(removeButton, &QPushButton::clicked, this, [this]() {
		LuxonEditor::EngineApplication::GetSceneManager()->RemovePostProcess(m_rain);
		this->deleteLater();
		});

	auto addField = [this, layout](const QString& label, Float& value) {
		QFloatField* field = new QFloatField(this);
		field->setLabelText(label);
		field->setValue(value);
		layout->addWidget(field);
		connect(field, &QFloatField::ValueChanged, this, [&value](float newValue) {
			value = newValue;
			});
		};

	addField("Area X", m_rain->areaPosition.x);
	addField("Area Z", m_rain->areaPosition.y);
	addField("Area Size", m_rain->areaSize);
	addField("Drop Size", m_rain->dropSize);
	addField("Wave Size", m_rain->waveSize);
	addField("Density", m_rain->density);
	addField("Refraction", m_rain->refraction);
	addField("Wetness", m_rain->wetness);
	addField("Drop Life", m_rain->dropLife);
	addField("Wave Life", m_rain->waveLife);
	addField("Slide Speed", m_rain->slideSpeed);
}

RainPostProcessWidget::~RainPostProcessWidget()
{}
