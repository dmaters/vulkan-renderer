#pragma once

#include <filesystem>
#include <optional>
#include <vulkan/vulkan.hpp>

#include "CommandBuffer.hpp"
#include "RenderingConfiguration.hpp"
#include "StagingAllocation.hpp"
#include "material/MaterialManager.hpp"
#include "rendergraph/FeatureRegister.hpp"
#include "rendergraph/RenderGraph.hpp"
#include "rendergraph/TaskRegister.hpp"
#include "resources/ResourceManager.hpp"
#include "scene/Scene.hpp"
#include "scene/SceneManager.hpp"

class Renderer {
public:
	struct SubmissionHandle {
		vk::Semaphore semaphore;
		std::size_t syncValue;

		void wait();
	};

private:
	vk::Queue m_graphicsQueue;
	vk::Queue m_presentQueue;
	vk::CommandPool m_commandPool;
	vk::DescriptorPool m_descriptorPool;

	vk::Semaphore m_semaphore;
	std::size_t m_submitCount;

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

	struct AllocationInfo {
		ResourceManager::AllocationIndex allocation;
		std::size_t frame;
	};
	std::queue<AllocationInfo> m_transientAllocations;
	std::array<StagingAllocation, 3> m_stagingAllocations;
	std::size_t m_currentFrame = 0;

	void registerPasses();

public:
	Renderer();
	void load(const std::filesystem::path& path);
	void render();

	CommandBuffer getCommandBuffer();
	SubmissionHandle submit(
		const CommandBuffer& commandBuffer, std::optional<SubmissionHandle> waitForSubmission = std::nullopt
	);

	void setResolution(int width, int height);
	glm::ivec2 getResolution() const { return m_configuration.resolution; }

	Scene& getScene() { return m_scene; }
};
