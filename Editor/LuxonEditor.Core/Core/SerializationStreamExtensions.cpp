#include "SerializationStreamExtensions.h"
#include "EngineApplication.h"
#include "EngineSceneManager.h"
#include "AssetRegistry.h"
#include "../Behaviours/BasicCameraNavigator.h"
#include "../Behaviours/MaterialValueModifier.h"
#include "../Behaviours/EntityRotator.h"
#include "../Behaviours/EntityPositionController.h"
#include "../Behaviours/EntityMover.h"
#include "../Behaviours/DecalController.h"
#include "GuidUtilities.h"
#include <Core/PostProcess.h>
#include <Rendering/DecalReceiver.h>
#include <Rendering/RainReceiver.h>

namespace LuxonEditor {
	ref<LuxonEngine::Transform> DeserializeTransform(LuxonEngine::SerializationStream& stream)
	{
		auto position = LuxonEngine::Vector3(0.0f);

		if (stream.GetVector3("position", position) == false) {
			return nullptr;
		}

		auto axis = LuxonEngine::Vector3(0.0f, 1.0f, 0.0f);

		if (stream.GetVector3("axis", axis) == false) {
			return nullptr;
		}

		auto angleDeg = stream.GetFloat("angleDeg", 0.0f);

		auto scale = LuxonEngine::Vector3(1.0f);

		if (stream.GetVector3("scale", scale) == false) {
			return nullptr;
		}

		return std::make_shared<LuxonEngine::Transform>(position, scale, axis, angleDeg);
	}

	void SerializeTransform(LuxonEngine::SerializationStream& stream, const ref<LuxonEngine::Transform>& transform)
	{
		if (!transform) {
			return;
		}
		stream.SetVector3("position", transform->Position());
		stream.SetVector3("axis", transform->RotationAxis());
		stream.SetFloat("angleDeg", transform->GetAngle());
		stream.SetVector3("scale", transform->Scale());
	}

	ref<LuxonEngine::Rendering::Renderer> DeserializeRenderer(LuxonEngine::SerializationStream& stream)
	{
		int rendererType = stream.GetInt("renderer-type", -1);

		switch(rendererType) {
			case 0: // MeshRenderer
			{
				auto meshGuid = stream.GetGuid("mesh-guid");
				auto materialGuid = stream.GetGuid("material-guid");
				auto mesh = EngineApplication::GetAssetManager()->GetMesh(meshGuid);
				auto material = EngineApplication::GetAssetManager()->GetMaterial(materialGuid);
				return std::make_shared<LuxonEngine::Rendering::MeshRenderer>(mesh, material);
			}
			case 1:
			{
				LuxonEngine::Vector3 point0, point1, point2;
				stream.GetVector3("point0", point0);
				stream.GetVector3("point1", point1);
				stream.GetVector3("point2", point2);
				float width = stream.GetFloat("width", 1.0f);
				int segments = stream.GetInt("segments", 1);
				float tileFactor = stream.GetFloat("tile-factor", 1.0f);
				auto materialGuid = stream.GetGuid("material-guid");
				auto material = EngineApplication::GetAssetManager()->GetMaterial(materialGuid);
				return std::make_shared<LuxonEngine::Rendering::SplineRenderer>(material, std::vector<LuxonEngine::Vector3>{point0, point1, point2}, width, segments, tileFactor);
			}
			case 2:
				{
				auto materialGuid = stream.GetGuid("material-guid");
				auto material = EngineApplication::GetAssetManager()->GetMaterial(materialGuid);
				auto meshGuid = stream.GetGuid("mesh-guid");
				auto mesh = EngineApplication::GetAssetManager()->GetMesh(meshGuid);
				return std::make_shared<LuxonEngine::Rendering::GBufferRTReflectionRenderer>(mesh, material);
			}
			case 3: // SpikeMeshRenderer
			{
				auto meshGuid = stream.GetGuid("mesh-guid");
				auto materialGuid = stream.GetGuid("material-guid");
				auto mesh = EngineApplication::GetAssetManager()->GetMesh(meshGuid);
				auto material = EngineApplication::GetAssetManager()->GetMaterial(materialGuid);
				float spikeHeight = stream.GetFloat("spike-height", 1.0f);
				return std::make_shared<LuxonEngine::Rendering::SpikeMeshRenderer>(mesh, material, spikeHeight);
			}
			case 4: // SurfaceInstanceRenderer
			{
				auto nearMeshGuid = stream.GetGuid("near-mesh-guid");
				if (nearMeshGuid.is_nil()) // scenes saved before the LOD have a single instance mesh
					nearMeshGuid = stream.GetGuid("instance-mesh-guid");

				auto farMeshGuid = stream.GetGuid("far-mesh-guid");
				auto materialGuid = stream.GetGuid("material-guid");
				auto maskTextureGuid = stream.GetGuid("mask-texture-guid");
				auto nearMesh = EngineApplication::GetAssetManager()->GetMesh(nearMeshGuid);
				auto farMesh = EngineApplication::GetAssetManager()->GetMesh(farMeshGuid);
				auto material = EngineApplication::GetAssetManager()->GetMaterial(materialGuid);
				auto maskTexture = EngineApplication::GetAssetManager()->GetTexture(maskTextureGuid);
				float instanceScale = stream.GetFloat("instance-scale", 1.0f);
				float density = stream.GetFloat("density", 1.0f);
				float nearDistance = stream.GetFloat("near-distance", 5.0f);
				return std::make_shared<LuxonEngine::Rendering::SurfaceInstanceRenderer>(nearMesh, farMesh, material, maskTexture, instanceScale, density, nearDistance);
			}
			default:
				return nullptr;
		}
	}

	void SerializeRenderer(LuxonEngine::SerializationStream& stream, const ref<LuxonEngine::Rendering::Renderer>& renderer)
	{
		if (!renderer) {
			return;
		}
		if (auto meshRenderer = std::dynamic_pointer_cast<LuxonEngine::Rendering::MeshRenderer>(renderer)) {
			stream.SetInt("renderer-type", 0);
			auto mesh = meshRenderer->GetMesh();
			auto material = meshRenderer->GetMaterial();
			if (mesh) {
				auto meshEntry = EngineApplication::GetAssetManager()->GetMeshEntry(mesh);
				stream.SetGuid("mesh-guid", meshEntry->guid);
			}
			if (material) {
				auto materialEntry = EngineApplication::GetAssetManager()->GetMaterialEntry(material);
				stream.SetGuid("material-guid", materialEntry->guid);
			}
		}
		else if( auto splineRenderer = std::dynamic_pointer_cast<LuxonEngine::Rendering::SplineRenderer>(renderer)) {
			stream.SetInt("renderer-type", 1);
			auto material = splineRenderer->GetMaterial();
			if (material) {
				auto materialEntry = EngineApplication::GetAssetManager()->GetMaterialEntry(material);
				stream.SetGuid("material-guid", materialEntry->guid);
			}
			auto& curve = splineRenderer->GetCurve();
			stream.SetVector3("point0", curve.m_point1);
			stream.SetVector3("point1", curve.m_point2);
			stream.SetVector3("point2", curve.m_point3);
			stream.SetFloat("width", splineRenderer->GetWidth());
			stream.SetFloat("tile-factor", splineRenderer->GetTileFactor());
			stream.SetInt("segments", splineRenderer->GetSegments());
		}
		else if(auto gBufferRenderer = std::dynamic_pointer_cast<LuxonEngine::Rendering::GBufferRTReflectionRenderer>(renderer)) {
			stream.SetInt("renderer-type", 2);
			auto material = gBufferRenderer->GetMaterial();
			auto mesh = gBufferRenderer->GetMesh();
			if (material) {
				auto materialEntry = EngineApplication::GetAssetManager()->GetMaterialEntry(material);
				stream.SetGuid("material-guid", materialEntry->guid);
			}
			if (mesh) {
				auto meshEntry = EngineApplication::GetAssetManager()->GetMeshEntry(mesh);
				stream.SetGuid("mesh-guid", meshEntry->guid);
			}
		}
		else if (auto spikeMeshRenderer = std::dynamic_pointer_cast<LuxonEngine::Rendering::SpikeMeshRenderer>(renderer)) {
			stream.SetInt("renderer-type", 3);
			auto mesh = spikeMeshRenderer->GetMesh();
			auto material = spikeMeshRenderer->GetMaterial();
			if (mesh) {
				auto meshEntry = EngineApplication::GetAssetManager()->GetMeshEntry(mesh);
				stream.SetGuid("mesh-guid", meshEntry->guid);
			}
			if (material) {
				auto materialEntry = EngineApplication::GetAssetManager()->GetMaterialEntry(material);
				stream.SetGuid("material-guid", materialEntry->guid);
			}
			stream.SetFloat("spike-height", spikeMeshRenderer->GetSpikeHeight());
		}
		else if (auto surfaceInstanceRenderer = std::dynamic_pointer_cast<LuxonEngine::Rendering::SurfaceInstanceRenderer>(renderer)) {
			stream.SetInt("renderer-type", 4);
			auto nearMesh = surfaceInstanceRenderer->GetNearMesh();
			auto farMesh = surfaceInstanceRenderer->GetFarMesh();
			auto material = surfaceInstanceRenderer->GetMaterial();
			auto maskTexture = surfaceInstanceRenderer->GetMaskTexture();
			if (nearMesh) {
				auto meshEntry = EngineApplication::GetAssetManager()->GetMeshEntry(nearMesh);
				stream.SetGuid("near-mesh-guid", meshEntry->guid);
			}
			if (farMesh) {
				auto meshEntry = EngineApplication::GetAssetManager()->GetMeshEntry(farMesh);
				stream.SetGuid("far-mesh-guid", meshEntry->guid);
			}
			if (material) {
				auto materialEntry = EngineApplication::GetAssetManager()->GetMaterialEntry(material);
				stream.SetGuid("material-guid", materialEntry->guid);
			}
			if (maskTexture) {
				auto textureEntry = EngineApplication::GetAssetManager()->GetTextureEntry(maskTexture);
				stream.SetGuid("mask-texture-guid", textureEntry->guid);
			}
			stream.SetFloat("instance-scale", surfaceInstanceRenderer->GetInstanceScale());
			stream.SetFloat("density", surfaceInstanceRenderer->GetDensity());
			stream.SetFloat("near-distance", surfaceInstanceRenderer->GetNearDistance());
		}
		else {
			stream.SetInt("renderer-type", -1);
		}
	}

	Ptr<LuxonEngine::Component> DeserializeComponent(LuxonEngine::SerializationStream& stream)
	{
		const int type = stream.GetInt("component-type", -1);

		if (type == 0)
			return std::make_unique<LuxonEngine::Rendering::DecalReceiver>();

		if (type == 1)
			return std::make_unique<LuxonEngine::Rendering::RainReceiver>();

		return nullptr;
	}

	void SerializeComponent(LuxonEngine::SerializationStream& stream, const LuxonEngine::Component& component)
	{
		int type = -1;

		if (dynamic_cast<const LuxonEngine::Rendering::DecalReceiver*>(&component) != nullptr)
			type = 0;
		else if (dynamic_cast<const LuxonEngine::Rendering::RainReceiver*>(&component) != nullptr)
			type = 1;

		stream.SetInt("component-type", type);
	}

	ref<LuxonEngine::GameEntity> DeserializeGameEntity(LuxonEngine::SerializationStream& stream)
	{
		auto transformStream = stream.Object("transform");
		auto transform = DeserializeTransform(transformStream);

		auto rendererStream = stream.Object("renderer");
		auto renderer = DeserializeRenderer(rendererStream);

		std::string name;
		stream.GetString("name", name);

		auto rtComponentStream = stream.Object("ray-tracing-component");
		ref<LuxonEngine::Rendering::RayTracingComponent> rtComponent = nullptr;

		if (rtComponentStream.IsEmpty() == false) {
			rtComponent = DeserializeRayTracingComponent(rtComponentStream);
		}

		auto entity = std::make_shared<LuxonEngine::GameEntity>(transform, renderer, rtComponent);
		entity->SetName(name);

		for (auto& componentStream : stream.Array("components")) {
			auto component = DeserializeComponent(componentStream);
			if (component) {
				entity->AddComponent(std::move(component));
			}
		}

		return entity;
	}

	void SerializeGameEntity(LuxonEngine::SerializationStream& stream, const ref<LuxonEngine::GameEntity>& entity)
	{
		if (!entity) {
			return;
		}
		auto transform = entity->GetTransform();
		auto transformStream = LuxonEngine::SerializationStream();
		SerializeTransform(transformStream, transform);

		auto renderer = entity->GetRenderer();
		auto rendererStream = LuxonEngine::SerializationStream();
		SerializeRenderer(rendererStream, renderer);

		stream.SetObject("transform", transformStream);
		stream.SetObject("renderer", rendererStream);
		stream.SetString("name", entity->GetName());

		std::vector<LuxonEngine::SerializationStream> componentsArray;
		for (const auto& component : entity->GetComponents()) {
			auto componentStream = LuxonEngine::SerializationStream();
			SerializeComponent(componentStream, *component);
			componentsArray.push_back(componentStream);
		}
		stream.SetArray("components", componentsArray);

		auto rtComponent = entity->GetRayTracingComponent();
		if(rtComponent) {
			auto rtComponentStream = LuxonEngine::SerializationStream();
			SerializeRayTracingComponent(rtComponentStream, rtComponent);
			stream.SetObject("ray-tracing-component", rtComponentStream);
		}
	}

	LuxonEngine::DirectionalLight DeserializeDirectionalLight(LuxonEngine::SerializationStream& stream)
	{
		LuxonEngine::DirectionalLight directionalLight;
		stream.GetColor("color", directionalLight.color);
		stream.GetVector3("direction", directionalLight.direction);
		directionalLight.intensity = stream.GetFloat("intensity", 1.0f);
		return directionalLight;
	}

	void SerializeDirectionalLight(LuxonEngine::SerializationStream& stream, const LuxonEngine::DirectionalLight& light)
	{
		stream.SetColor("color", light.color);
		stream.SetVector3("direction", light.direction);
		stream.SetFloat("intensity", light.intensity);
	}

	LuxonEngine::PointLight DeserializePointLight(LuxonEngine::SerializationStream& stream)
	{
		LuxonEngine::PointLight pointLight;
		stream.GetColor("color", pointLight.color);
		stream.GetVector3("position", pointLight.position);
		pointLight.intensity = stream.GetFloat("intensity", 1.0f);
		pointLight.attenuation.c0 = stream.GetFloat("attenuation-c0", 0.0f);
		pointLight.attenuation.c1 = stream.GetFloat("attenuation-c1", 0.0f);
		pointLight.attenuation.c2 = stream.GetFloat("attenuation-c2", 1.0f);
		pointLight.radius = stream.GetFloat("radius", 1.0f);
		return pointLight;
	}

	void SerializePointLight(LuxonEngine::SerializationStream& stream, const LuxonEngine::PointLight& light)
	{
		stream.SetColor("color", light.color);
		stream.SetVector3("position", light.position);
		stream.SetFloat("intensity", light.intensity);
		stream.SetFloat("attenuation-c0", light.attenuation.c0);
		stream.SetFloat("attenuation-c1", light.attenuation.c1);
		stream.SetFloat("attenuation-c2", light.attenuation.c2);
		stream.SetFloat("radius", light.radius);
	}

	ref<LuxonEngine::Rendering::RayTracingComponent> DeserializeRayTracingComponent(LuxonEngine::SerializationStream& stream)
	{
		auto meshGuid = stream.GetGuid("mesh-guid");
		auto materialGuid = stream.GetGuid("material-guid");
		auto mesh = EngineApplication::GetAssetManager()->GetMesh(meshGuid);
		auto material = EngineApplication::GetAssetManager()->GetMaterial(materialGuid);
		return std::make_shared<LuxonEngine::Rendering::RayTracingComponent>(mesh, material);
	}

	void SerializeRayTracingComponent(LuxonEngine::SerializationStream& stream, const ref<LuxonEngine::Rendering::RayTracingComponent>& rtComponent)
	{
		if (!rtComponent) {
			return;
		}
		auto mesh = rtComponent->GetMesh();
		auto material = rtComponent->GetRTMaterial();
		if (mesh) {
			auto meshEntry = EngineApplication::GetAssetManager()->GetMeshEntry(mesh);
			stream.SetGuid("mesh-guid", meshEntry->guid);
		}
		if (material) {
			auto materialEntry = EngineApplication::GetAssetManager()->GetMaterialEntry(material);
			stream.SetGuid("material-guid", materialEntry->guid);
		}
	}

	ref<LuxonEngine::Behaviour> DeserializeBehaviour(LuxonEngine::SerializationStream& stream)
	{
		int type = stream.GetInt("behaviour-type", -1);

		switch (type) {
		case 0: // BasicCameraNavigator
		{
			float speed = stream.GetFloat("forward-speed", 1.0f);
			float sideSpeed = stream.GetFloat("side-speed", 1.0f);
			float rotateSpeed = stream.GetFloat("rotate-speed", 1.0f);
			return std::make_shared<BasicCameraNavigator>(speed, sideSpeed, rotateSpeed);
		}
		case 1: // MaterialValueModifier
		{
			auto materialGuid = stream.GetGuid("material-guid");
			auto material = EngineApplication::GetAssetManager()->GetMaterial(materialGuid);
			std::string fieldName;
			stream.GetString("field-name", fieldName);
			float speed = stream.GetFloat("speed", 0.0f);
			float minValue = stream.GetFloat("min-value", 0.0f);
			float maxValue = stream.GetFloat("max-value", 1.0f);
			return std::make_shared<MaterialValueModifier>(material, fieldName, speed, minValue, maxValue);
		}
		case 2: 
		{
			Vector3 rotationAxis;
			stream.GetVector3("rotation-axis", rotationAxis);
			float speed = stream.GetFloat("speed", 0.0f);
			auto entityGuid = stream.GetGuid("entity-guid");
			auto transform = EngineApplication::GetSceneManager()->GetTransformOfEntity(entityGuid);
			return std::make_shared<EntityRotator>(transform, speed, rotationAxis);
		}
		case 3: {
			auto entityGuid = stream.GetGuid("entity-guid");
			auto transform = EngineApplication::GetSceneManager()->GetTransformOfEntity(entityGuid);
			auto speed = stream.GetFloat("speed", 0.0f);
			return std::make_shared<EntityPositionController>(transform, speed);
		}
		case 4: {
			auto entityGuid = stream.GetGuid("entity-guid");
			auto transform = EngineApplication::GetSceneManager()->GetTransformOfEntity(entityGuid);
			Vector3 point0, point1, point2;
			stream.GetVector3("point1", point1);
			stream.GetVector3("point2", point2);
			auto start = stream.GetFloat("start", 0.0f);	
			auto speed = stream.GetFloat("speed", 0.0f);
			return std::make_shared<EntityMover>(transform, point1, point2, start, speed);
		}
		case 5: {
			auto decal = EngineApplication::GetSceneManager()->GetDecalByGUID(stream.GetGuid("post-process-guid"));
			auto speed = stream.GetFloat("speed", 2.0f);
			auto rotateSpeed = stream.GetFloat("rotate-speed", 45.0f);
			return std::make_shared<DecalController>(decal, speed, rotateSpeed);
		}
		default:
			return nullptr;
		}
	}

	void SerializeBehaviour(LuxonEngine::SerializationStream& stream, const ref<LuxonEngine::Behaviour>& behaviour)
	{
		if (!behaviour) {
			return;
		}

		if(auto basicCameraNavigator = std::dynamic_pointer_cast<BasicCameraNavigator>(behaviour)) {
			stream.SetInt("behaviour-type", 0);
			stream.SetFloat("forward-speed", basicCameraNavigator->GetForwardMoveSpeed());
			stream.SetFloat("side-speed", basicCameraNavigator->GetSideMoveSpeed());
			stream.SetFloat("rotate-speed", basicCameraNavigator->GetRotateSpeed());
		}
		else if (auto materialValueModifier = std::dynamic_pointer_cast<MaterialValueModifier>(behaviour)) {
			stream.SetInt("behaviour-type", 1);
			auto material = materialValueModifier->GetMaterial();
			if (material) {
				auto materialEntry = EngineApplication::GetAssetManager()->GetMaterialEntry(material);
				stream.SetGuid("material-guid", materialEntry->guid);
			}
			stream.SetString("field-name", materialValueModifier->GetFieldName());
			stream.SetFloat("speed", materialValueModifier->GetSpeed());
			stream.SetFloat("min-value", materialValueModifier->GetMinValue());
			stream.SetFloat("max-value", materialValueModifier->GetMaxValue());
		}
		else if(auto entityRotator = std::dynamic_pointer_cast<EntityRotator>(behaviour)) {
			stream.SetInt("behaviour-type", 2);
			auto transform = entityRotator->GetTransform();
			if (transform) {
				auto entityGuid = EngineApplication::GetSceneManager()->GetEntityGUIDFromTransform(transform);
				stream.SetGuid("entity-guid", entityGuid);
			}
			stream.SetFloat("speed", entityRotator->GetSpeed());
			stream.SetVector3("rotation-axis", entityRotator->GetAxis());
		}
		else if(auto entityPositionController = std::dynamic_pointer_cast<EntityPositionController>(behaviour)) {
			stream.SetInt("behaviour-type", 3);
			auto transform = entityPositionController->GetTransform();
			if (transform) {
				auto entityGuid = EngineApplication::GetSceneManager()->GetEntityGUIDFromTransform(transform);
				stream.SetGuid("entity-guid", entityGuid);
			}
			stream.SetFloat("speed", entityPositionController->GetSpeed());
		}
		else if(auto entityMover = std::dynamic_pointer_cast<EntityMover>(behaviour)) {
			stream.SetInt("behaviour-type", 4);
			auto transform = entityMover->GetTransform();
			if (transform) {
				auto entityGuid = EngineApplication::GetSceneManager()->GetEntityGUIDFromTransform(transform);
				stream.SetGuid("entity-guid", entityGuid);
			}
			stream.SetVector3("point1", entityMover->GetPoint1());
			stream.SetVector3("point2", entityMover->GetPoint2());
			stream.SetFloat("start", entityMover->GetStart());
			stream.SetFloat("speed", entityMover->GetSpeed());
		}
		else if(auto decalController = std::dynamic_pointer_cast<DecalController>(behaviour)) {
			stream.SetInt("behaviour-type", 5);
			if (auto decal = decalController->GetDecal()) {
				stream.SetGuid("post-process-guid", decal->guid);
			}
			stream.SetFloat("speed", decalController->GetMoveSpeed());
			stream.SetFloat("rotate-speed", decalController->GetRotateSpeed());
		}
		else {
			stream.SetInt("behaviour-type", -1);
		}
	}

	Ptr<LuxonEngine::PostProcess> DeserializePostProcess(LuxonEngine::SerializationStream& stream)
	{
		const int type = stream.GetInt("post-process-type", -1);

		if (type == 1) {
			auto rain = std::make_unique<LuxonEngine::RainPostProcess>();
			rain->guid = stream.GetGuid("guid");
			if (rain->guid.is_nil()) {
				rain->guid = GuidGenerator::GenerateGUID();
			}
			stream.GetVector2("area-position", rain->areaPosition);
			rain->areaSize = stream.GetFloat("area-size", rain->areaSize);
			rain->dropSize = stream.GetFloat("drop-size", rain->dropSize);
			rain->waveSize = stream.GetFloat("wave-size", rain->dropSize);
			rain->density = stream.GetFloat("density", rain->density);
			rain->refraction = stream.GetFloat("refraction", rain->refraction);
			rain->wetness = stream.GetFloat("wetness", rain->wetness);
			rain->dropLife = stream.GetFloat("drop-life", rain->dropLife);
			rain->waveLife = stream.GetFloat("wave-life", rain->waveLife);
			rain->slideSpeed = stream.GetFloat("slide-speed", rain->slideSpeed);
			return rain;
		}

		if (type != 0) {
			return nullptr;
		}

		auto decal = std::make_unique<LuxonEngine::DecalPostProcess>();
		auto textureGuid = stream.GetGuid("texture-guid");

		if (textureGuid.is_nil() == false) {
			decal->texture = EngineApplication::GetAssetManager()->GetTexture(textureGuid);
		}

		decal->guid = stream.GetGuid("guid");
		if (decal->guid.is_nil()) {
			decal->guid = GuidGenerator::GenerateGUID();
		}

		stream.GetVector2("position", decal->position);
		stream.GetVector2("scale", decal->scale);
		decal->angleDeg = stream.GetFloat("angle-deg", 0.0f);
		decal->alpha = stream.GetFloat("alpha", 1.0f);
		return decal;
	}

	void SerializePostProcess(LuxonEngine::SerializationStream& stream, const LuxonEngine::PostProcess& postProcess)
	{
		auto decal = dynamic_cast<const LuxonEngine::DecalPostProcess*>(&postProcess);

		if (auto rain = dynamic_cast<const LuxonEngine::RainPostProcess*>(&postProcess)) {
			stream.SetInt("post-process-type", 1);
			stream.SetGuid("guid", rain->guid);
			stream.SetVector2("area-position", rain->areaPosition);
			stream.SetFloat("area-size", rain->areaSize);
			stream.SetFloat("drop-size", rain->dropSize);
			stream.SetFloat("wave-size", rain->waveSize);
			stream.SetFloat("density", rain->density);
			stream.SetFloat("refraction", rain->refraction);
			stream.SetFloat("wetness", rain->wetness);
			stream.SetFloat("drop-life", rain->dropLife);
			stream.SetFloat("wave-life", rain->waveLife);
			stream.SetFloat("slide-speed", rain->slideSpeed);
			return;
		}

		if (decal == nullptr) {
			stream.SetInt("post-process-type", -1);
			return;
		}

		stream.SetInt("post-process-type", 0);
		stream.SetGuid("guid", decal->guid);

		if (decal->texture) {
			auto textureEntry = EngineApplication::GetAssetManager()->GetTextureEntry(decal->texture);
			if (textureEntry) {
				stream.SetGuid("texture-guid", textureEntry->guid);
			}
		}

		stream.SetVector2("position", decal->position);
		stream.SetVector2("scale", decal->scale);
		stream.SetFloat("angle-deg", decal->angleDeg);
		stream.SetFloat("alpha", decal->alpha);
	}
}
