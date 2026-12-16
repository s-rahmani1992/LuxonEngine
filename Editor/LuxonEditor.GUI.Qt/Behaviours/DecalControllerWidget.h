#pragma once

#include <QWidget>
#include <LuxonEditorAPI.h>

class DecalControllerWidget : public QWidget
{
	Q_OBJECT

public:
	DecalControllerWidget(QWidget* parent, ref<DecalController> decalController);
	~DecalControllerWidget();

private:
	ref<DecalController> m_decalController;
};
