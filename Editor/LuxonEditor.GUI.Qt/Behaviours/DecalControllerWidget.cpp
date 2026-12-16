#include "DecalControllerWidget.h"
#include "../PostProcess/QDecalPostProcessField.h"
#include <QFloatField.h>
#include <QLabel>
#include <QVBoxLayout>

DecalControllerWidget::DecalControllerWidget(QWidget* parent, ref<DecalController> decalController)
	: QWidget(parent), m_decalController(decalController)
{
	QVBoxLayout* layout = new QVBoxLayout(this);
	layout->setContentsMargins(2, 2, 2, 2);

	QLabel* guideLabel = new QLabel("Use W A S D to move the decal in the xz plane and R to rotate it", this);
	guideLabel->setWordWrap(true);
	guideLabel->setStyleSheet(guideLabel->styleSheet() + "QLabel {padding: 5px; border: 1px solid #ffffff; border-radius: 5px; }");
	layout->addWidget(guideLabel);

	QDecalPostProcessField* decalField = new QDecalPostProcessField(this, "Decal", m_decalController->GetDecal());
	connect(decalField, &QDecalPostProcessField::ValueChanged, this, [this](LuxonEngine::DecalPostProcess* decal) {
		m_decalController->SetDecal(decal);
		});
	layout->addWidget(decalField);

	QFloatField* speedField = new QFloatField(this);
	speedField->setLabelText("Movement Speed");
	speedField->setValue(m_decalController->GetMoveSpeed());
	connect(speedField, &QFloatField::ValueChanged, this, [this](float speed) {
		m_decalController->SetMoveSpeed(speed);
		});
	layout->addWidget(speedField);

	QFloatField* rotateSpeedField = new QFloatField(this);
	rotateSpeedField->setLabelText("Rotation Speed");
	rotateSpeedField->setValue(m_decalController->GetRotateSpeed());
	connect(rotateSpeedField, &QFloatField::ValueChanged, this, [this](float speed) {
		m_decalController->SetRotateSpeed(speed);
		});
	layout->addWidget(rotateSpeedField);

	layout->addStretch();
}

DecalControllerWidget::~DecalControllerWidget()
{}
