#pragma once

#include <QDialog>
#include "ui_MeshViewWindow.h"

#include <LuxonEditorAPI.h>
#include <EngineAPI.h>

namespace LuxonEngine {
	class SerializationStream;
}

using namespace LuxonEngine;
using namespace LuxonEngine::Rendering;

class TransformWidget;

class MeshViewWindow : public QDialog
{
	Q_OBJECT

public:
	MeshViewWindow(QWidget *parent = nullptr, LuxonEngine::SerializationStream* stream = nullptr);
	~MeshViewWindow();

protected:
	void resizeEvent1(QResizeEvent* event);
	void mousePressEvent(QMouseEvent* event) override;
	void mouseReleaseEvent(QMouseEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;
	void paintEvent(QPaintEvent* event) override;
	bool eventFilter(QObject* obj, QEvent* event) override;
private:
	Ui::MeshViewWindowClass ui;

	ref<Scene> m_scene;
	SerializationStream* m_stream;
	Ptr<LuxonEngine::Rendering::GPUSwapChain> m_swapChain;
	Ptr<LuxonEngine::Rendering::RenderContext> m_context;
	ref<LuxonEngine::Platform::GraphicWindow> m_window;
	ref<Mesh> m_mesh;

	bool m_isMoveMode = false;
	QPointF m_lastMousePos;
	TransformWidget* m_transformWidget;
};

