#include "DecalPostProcessWidget.h"
#include "../Texture/QTextureField.h"
#include <Widgets/QFloatField.h>
#include <LuxonEditorAPI.h>
#include <QBoxLayout>
#include <QLabel>
#include <QPushButton>

DecalPostProcessWidget::DecalPostProcessWidget(QWidget* parent, ref<LuxonEngine::Scene> scene, LuxonEngine::DecalPostProcess* decal)
	: QWidget(parent), m_scene(scene), m_decal(decal)
{
	QVBoxLayout* layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);
	setObjectName("decalPostProcessWidget");
	setAttribute(Qt::WA_StyledBackground, true);
	setStyleSheet(styleSheet() + "#decalPostProcessWidget { border: 1px solid #ffffff; border-radius: 5px; padding: 2px; }");

	QHBoxLayout* titleLayout = new QHBoxLayout();
	titleLayout->addWidget(new QLabel("Decal", this));
	titleLayout->addStretch(1);
	QPushButton* removeButton = new QPushButton("Remove", this);
	titleLayout->addWidget(removeButton);
	layout->addLayout(titleLayout);

	connect(removeButton, &QPushButton::clicked, this, [this]() {
		LuxonEditor::EngineApplication::GetSceneManager()->RemovePostProcess(m_decal);
		this->deleteLater();
		});

	QTextureField* textureField = new QTextureField(this, "Texture");
	textureField->SetTexture(m_decal->texture);
	layout->addWidget(textureField);

	connect(textureField, &QTextureField::ValueChanged, this, [this](ref<LuxonEngine::Texture2D> texture) {
		m_decal->texture = texture;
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

	addField("Position X", m_decal->position.x);
	addField("Position Z", m_decal->position.y);
	addField("Scale X", m_decal->scale.x);
	addField("Scale Z", m_decal->scale.y);
	addField("Angle", m_decal->angleDeg);
	addField("Alpha", m_decal->alpha);
}

DecalPostProcessWidget::~DecalPostProcessWidget()
{}
