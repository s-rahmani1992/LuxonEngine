#include "QDecalPostProcessField.h"
#include <LuxonEditorAPI.h>
#include <QAbstractItemView>
#include <QBoxLayout>
#include <QComboBox>
#include <QLabel>
#include <vector>

QDecalPostProcessField::QDecalPostProcessField(QWidget* parent, const QString& fieldName, LuxonEngine::DecalPostProcess* decal)
	: QWidget(parent)
{
	QHBoxLayout* layout = new QHBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addWidget(new QLabel(fieldName, this));

	QComboBox* selectBox = new QComboBox(this);
	selectBox->setPlaceholderText("Select Decal");
	selectBox->view()->setMinimumWidth(200);
	layout->addWidget(selectBox, 1);

	std::vector<LuxonEngine::DecalPostProcess*> decals;
	int selectedIndex = -1;

	for (auto& postProcess : LuxonEditor::EngineApplication::GetSceneManager()->GetCurrentScene()->postProcesses) {
		auto entry = dynamic_cast<LuxonEngine::DecalPostProcess*>(postProcess.get());

		if (entry == nullptr)
			continue;

		QString name = QString("Decal %1").arg(decals.size() + 1);

		if (auto textureEntry = entry->texture ? GetAssetManager()->GetTextureEntry(entry->texture) : nullptr)
			name += " - " + QString::fromStdString(textureEntry->name);

		if (entry == decal)
			selectedIndex = static_cast<int>(decals.size());

		decals.push_back(entry);
		selectBox->addItem(name);
	}

	selectBox->setCurrentIndex(selectedIndex);

	connect(selectBox, &QComboBox::currentIndexChanged, this, [this, decals](int index) {
		if (index >= 0)
			emit ValueChanged(decals[index]);
		});
}

QDecalPostProcessField::~QDecalPostProcessField()
{}
