#pragma once
#include "../BasicTypes.h"
#include "Component.h"
#include <memory>
#include <string>
#include <vector>

namespace LuxonEngine {
	class Mesh;
	class Transform;

	namespace Rendering {
		class Renderer;
		class RayTracingComponent;
	}
}

namespace LuxonEngine {
	class GameEntity {
	public:
		GameEntity(const ref<Transform>& transform
			, const ref<Rendering::Renderer>& renderer, const ref<Rendering::RayTracingComponent>& rtComponent)
			:m_transform(transform), m_renderer(renderer), m_rtComponent(rtComponent), m_name("new_entity") { }

		void SetName(const std::string& name) { m_name = name; }
		void AddComponent(Ptr<Component> component) { m_components.push_back(std::move(component)); }

		void RemoveComponent(const Component* component) {
			std::erase_if(m_components, [component](const Ptr<Component>& entry) { return entry.get() == component; });
		}

		const std::vector<Ptr<Component>>& GetComponents() const { return m_components; }

		template<typename T>
		T* GetComponent() const {
			for (auto& component : m_components) {
				if (auto result = dynamic_cast<T*>(component.get()))
					return result;
			}
			return nullptr;
		}
	public:
		inline std::string GetName() const { return m_name; }
		inline ref<Transform> GetTransform() const { return m_transform; }
		inline ref<Rendering::Renderer> GetRenderer() { return m_renderer; }
		inline ref<Rendering::RayTracingComponent> GetRayTracingComponent() { return m_rtComponent; }
		inline void SetRenderer(const ref<Rendering::Renderer>& renderer) { m_renderer = renderer; }
		inline void SetRayTracingComponent(const ref<Rendering::RayTracingComponent>& rtComponent) { m_rtComponent = rtComponent; }
	private:
		ref<Transform> m_transform;
		ref<Rendering::Renderer> m_renderer;
		ref<Rendering::RayTracingComponent> m_rtComponent;
		std::string m_name;
		std::vector<Ptr<Component>> m_components;
	};
}