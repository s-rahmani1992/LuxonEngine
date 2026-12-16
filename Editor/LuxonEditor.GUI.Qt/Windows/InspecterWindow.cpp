#include "InspecterWindow.h"
#include <LuxonEditorAPI.h>
#include "../ShaderCreation/ShaderInspecterWidget.h"
#include "../Mesh/Model3DInspecterWidget.h"
#include "../Texture/TextureInspecterWidget.h"
#include "../Material/MaterialInspecterWidget.h"
#include "../Material/QMaterialField.h"
#include "../Scene/GameEntityInspecterWidget.h"
#include "../Scene/RenderSettingWidget.h"
#include "../Core/PerspectiveCameraWidget.h"
#include "../Lights/SceneLightInspecterWidget.h"
#include "../Behaviours/BehaviourListWidget.h"
#include "../PostProcess/PostProcessListWidget.h"
#include <filesystem>

LuxonEditor::GUI::QT::InspecterWindow::InspecterWindow(QWidget* parent)
	: QWidget(parent)
{
	ui.setupUi(this);
	ui.container->layout()->setAlignment(Qt::AlignTop | Qt::AlignHCenter);

	GetSelectionManager()->RegisterSelectionChangedCallback([this](const std::string& selectedObject) {
		// Clean up previous shader widget
		if (m_currentWidget != nullptr)
		{
			m_currentWidget->deleteLater();
			m_currentWidget = nullptr;
		}

		if(selectedObject.starts_with("GameEntity:"))
		{
			std::string entityIdStr = selectedObject.substr(std::string("GameEntity:").length());
			auto entityId = GuidGenerator::GenerateGUIDFromString(entityIdStr);
			auto entity = EngineApplication::GetSceneManager()->GetEntityByUUID(entityId);
			if (entity)
			{
				ui.fileLabel->setText(QString::fromStdString(entity->GetName()));
				GameEntityInspecterWidget* entityWidget = new GameEntityInspecterWidget(ui.container, entity);
				m_currentWidget = entityWidget;
				m_currentWidget->show();
				ui.container->layout()->addWidget(m_currentWidget);
				return;
			}
		}

		if(selectedObject == "Light")
		{
			ui.fileLabel->setText("Light");
			auto lightWidget = new SceneLightInspecterWidget(&EngineApplication::GetSceneManager()->GetCurrentScene()->lightData, ui.container );
			m_currentWidget = lightWidget;
			m_currentWidget->show();
			ui.container->layout()->addWidget(m_currentWidget);
			return;
		}
		if(selectedObject == "Camera")
		{
			ui.fileLabel->setText("Camera");
			PerspectiveCameraWidget* cameraWidget = new PerspectiveCameraWidget(ui.container);
			cameraWidget->SetCamera(std::dynamic_pointer_cast<LuxonEngine::PerspectiveCamera>(EngineApplication::GetSceneManager()->GetCurrentScene()->mainCamera));
			m_currentWidget = cameraWidget;
			m_currentWidget->show();
			ui.container->layout()->addWidget(m_currentWidget);
			return;
		}

		if(selectedObject == "RenderSettings")
		{
			ui.fileLabel->setText("Render Settings");
			RenderSettingWidget* renderSettingWidget = new RenderSettingWidget(EngineApplication::GetSceneManager()->GetCurrentScene(), ui.container);
			
			m_currentWidget = renderSettingWidget;
			m_currentWidget->show();
			ui.container->layout()->addWidget(m_currentWidget);
			return;
		}

		if(selectedObject == "Behaviours")
		{
			ui.fileLabel->setText("Behaviours");
			BehaviourListWidget* behaviourWidget = new BehaviourListWidget(ui.container, EngineApplication::GetSceneManager()->GetCurrentScene());
			m_currentWidget = behaviourWidget;
			m_currentWidget->show();
			ui.container->layout()->addWidget(m_currentWidget);
			return;
		}

		if(selectedObject == "PostProcesses")
		{
			ui.fileLabel->setText("Post Processes");
			PostProcessListWidget* postProcessWidget = new PostProcessListWidget(ui.container, EngineApplication::GetSceneManager()->GetCurrentScene());
			m_currentWidget = postProcessWidget;
			m_currentWidget->show();
			ui.container->layout()->addWidget(m_currentWidget);
			return;
		}

		// Check if selected object is a path with .hlsl extension
		std::filesystem::path selectedPath(selectedObject);

		ui.fileLabel->setText(QString::fromStdString(selectedPath.filename().string()));
		auto extention = selectedPath.extension().string();

		if (extention == ".hlsl" && std::filesystem::exists(selectedPath))
		{
			// Create meta file path by appending .json
			m_metaPath = selectedObject + ".json";
			
			// Create SerializationStream from the meta file
			m_stream.LoadFromFile(m_metaPath);
			
			// Create ShaderInspecterWidget with root widget as parent
			m_dataStream = m_stream.Object("data");
			ShaderInspecterWidget* shaderWidget = new ShaderInspecterWidget(ui.container, &m_dataStream);
			connect(shaderWidget, &ShaderInspecterWidget::PropertyUpdates, this, [this](LuxonEngine::SerializationStream* stream) {
				m_stream.SetObject("data", *stream);
				std::string b = m_stream.ToString();
				m_stream.SaveToFile(m_metaPath);
				});
			m_currentWidget = shaderWidget;
			m_currentWidget->show();
		}

		else if(extention == ".fbx" && std::filesystem::exists(selectedPath))
		{
			// Create meta file path by appending .json
			m_metaPath = selectedObject + ".json";
			// Create SerializationStream from the meta file
			m_stream.LoadFromFile(m_metaPath);
			// Create Model3DInspecterWidget with root widget as parent
			Model3DInspecterWidget* modelWidget = new Model3DInspecterWidget(ui.container, &m_stream);
			
			connect(modelWidget, &Model3DInspecterWidget::PropertyUpdated, this, [this](LuxonEngine::SerializationStream* stream) {
				m_stream = *stream;
				std::string b = m_stream.ToString();
				m_stream.SaveToFile(m_metaPath);
				});
			m_currentWidget = modelWidget;
			m_currentWidget->show();
		}
		else if((extention == ".png" || extention == ".jpg" || extention == ".jpeg") && std::filesystem::exists(selectedPath))
		{
			// Create meta file path by appending .json
			m_metaPath = selectedObject + ".json";
			// Create SerializationStream from the meta file
			m_stream.LoadFromFile(m_metaPath);

			TextureInspecterWidget* textureWidget = new TextureInspecterWidget(ui.container, &m_stream, selectedObject);
			m_currentWidget = textureWidget;
			m_currentWidget->show();
		}
		else if(extention == ".lmat" && std::filesystem::exists(selectedPath))
		{
			// Create meta file path by appending .json
			m_metaPath = selectedObject + ".json";
			// Create SerializationStream from the meta file
			m_stream.LoadFromFile(m_metaPath);
			MaterialInspecterWidget* materialWidget = new MaterialInspecterWidget(ui.container, &m_stream, selectedObject);
			m_currentWidget = materialWidget;
			m_currentWidget->show();
		}
		else
		{
			m_currentWidget = new QLabel("No Inspecter Available", ui.container);
			m_currentWidget->show();
		}
		ui.container->layout()->addWidget(m_currentWidget);
	});
}

LuxonEditor::GUI::QT::InspecterWindow::~InspecterWindow()
{}

