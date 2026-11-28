#pragma once

#include <filesystem>
#include <vulkan/vulkan.hpp>

#include "CommandBuffer.hpp"
#include "Instance.hpp"
#include "RenderingConfiguration.hpp"
#include "material/MaterialManager.hpp"
#include "rendergraph/FeatureRegister.hpp"
#include "rendergraph/RenderGraph.hpp"
#include "rendergraph/TaskRegister.hpp"
#include "resources/ResourceManager.hpp"
#include "scene/Scene.hpp"
#include "scene/SceneManager.hpp"

class Renderer {
private:
	vk::Queue m_graphicsQueue;
	vk::Queue m_presentQueue;
	vk::CommandPool m_commandPool;
	vk::DescriptorPool m_descriptorPool;

	RenderingConfiguration m_configuration;

	ResourceManager m_resourceManager;
	MaterialManager m_materialManager;

	TaskRegister m_taskRegister;
	FeatureRegister m_featureRegister;

	std::optional<RenderGraph> m_graph;
	SceneManager::SharedBufferContainer<rendergraph::ResourceIndex> m_sharedSceneBuffers;
	std::optional<rendergraph::ResourceIndex> m_tlas;

	SceneManager m_sceneManager;
	bool m_loadingScene = false;
	std::size_t m_resourceCount;
	Scene m_scene;

	struct FrameResidualData {
		std::size_t frame;
		ResourceManager::AllocationIndex allocation;
	};
	std::queue<FrameResidualData> m_transientAllocations;

	std::size_t m_currentFrame = 0;

	void registerPasses();

public:
	Renderer();
	void load(const std::filesystem::path& path);
	void render();

	void execute(CommandBuffer&& commandQueue);

	void setResolution(int width, int height);
	glm::ivec2 getResolution() const { return m_configuration.resolution; }

	Scene& getScene() { return m_scene; }
};
