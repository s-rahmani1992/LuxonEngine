#pragma once

#include <QWidget>
#include "ui_MaterialInspecterWidget.h"
#include <LuxonEditorAPI.h>

class MaterialInspecterWidget : public QWidget
{
	Q_OBJECT

public:
	MaterialInspecterWidget(QWidget *parent = nullptr, LuxonEngine::SerializationStream * stream = nullptr, std::string path = "");
	~MaterialInspecterWidget();

protected:
	virtual bool eventFilter(QObject* obj, QEvent* event) override;
private:
	void CreateScene(const QSize& size);
	void UpdateContext();
	void UpdateContextUI();
	void UpdateDataFields();
	void OnMaterialFieldChanged();

	Ui::MaterialInspecterWidgetClass ui;

	ref<Scene> m_scene;

	ref<LuxonEngine::Rendering::Material> m_material;
	Ptr<LuxonEngine::Rendering::GPUSwapChain> m_swapChain;
	Ptr<LuxonEngine::Rendering::RenderContext> m_context;
	ref<LuxonEngine::Platform::GraphicWindow> m_window;
	ref< LuxonEngine::Rendering::Renderer> m_renderer;
	size_t m_meshDeletedCallbackId;
};

