
#include "Renderer.hpp"

#include <stdlib.h>
#include <vulkan/vulkan_core.h>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/glm.hpp>
#include <glm/trigonometric.hpp>
#include <vector>
#include <vulkan/vulkan.hpp>

#include "CommandBuffer.hpp"
#include "CommandBufferRunner.hpp"
#include "Instance.hpp"
#include "Swapchain.hpp"
#include "material/MaterialManager.hpp"
#include "rendergraph/RenderGraph.hpp"
#include "resources/ResourceManager.hpp"
#include "scene/Scene.hpp"
#include "ui/UI.hpp"

void reloadGraphBuffers(
	ResourceManager::AllocationIndex sceneAllocation,
	SceneManager::SharedBufferContainer<rendergraph::ResourceIndex> staticResources,
	ResourceManager& resourceManager,
	RenderGraph& rendergraph
) {
	auto sceneBuffers = SceneManager::SharedBufferContainer<BufferHandle>(resourceManager.getBuffers(sceneAllocation));

	rendergraph.setBuffer(staticResources.vertices, sceneBuffers.vertices);
	rendergraph.setBuffer(staticResources.vertexAttributes, sceneBuffers.vertexAttributes);
	rendergraph.setBuffer(staticResources.indices, sceneBuffers.indices);
	rendergraph.setBuffer(staticResources.transforms, sceneBuffers.transforms);
	rendergraph.setBuffer(staticResources.materialData, sceneBuffers.materialData);
	rendergraph.setBuffer(staticResources.primitiveData, sceneBuffers.primitiveData);
}

void updateGraph(TaskRegister& taskRegister, RenderGraph& graph, Scene& scene) {
	std::vector<TaskIndex> enabledFeatures;

	for (auto [task, enabled] : UI::Data.renderingData.enabledTasks.items()) {
		if (enabled) enabledFeatures.push_back(task);
	}
	TaskIndex ui = taskRegister.getTasks().tasks.topIndex().first;
	graph.update(ui, enabledFeatures, scene);
}

Renderer::Renderer() :
	m_resourceManager(), m_materialManager(m_resourceManager), m_sceneManager(m_resourceManager, m_materialManager) {
	auto& instance = Instance::Get();
	m_graphicsQueue = instance.device.getQueue(instance.queueFamiliesIndices.graphicsIndex, 0);
	m_presentQueue = instance.device.getQueue(instance.queueFamiliesIndices.presentIndex, 0);
	auto [poolStatus, commandPool] = instance.device.createCommandPool({
		.queueFamilyIndex = instance.queueFamiliesIndices.graphicsIndex,

	});
	m_commandPool = commandPool;

	vk::SemaphoreTypeCreateInfo semaphoreInfo {
		.semaphoreType = vk::SemaphoreType::eTimeline,
		.initialValue = 0,
	};

	auto [semaphoreStatus, semaphore] =
		instance.device.createSemaphore(vk::SemaphoreCreateInfo {.pNext = &semaphoreInfo});
	m_semaphore = semaphore;

	auto swapchainResolution = Instance::Get().swapchain.getResolution();
	m_configuration.resolution = {
		swapchainResolution.width,
		swapchainResolution.height,
	};

	m_scene = m_sceneManager.getScene();
	glm::mat3 orientation = glm::mat3(1);
	orientation[0] = glm::vec3(1, 0, 0);
	orientation[1] = glm::vec3(0, 0, 1);
	orientation[2] = glm::vec3(0, 1, 0);
	orientation = glm::rotate_slow(glm::mat4(orientation), (float)glm::radians(-80.0), glm::vec3(1, 0, 0));

	m_scene.light = {
		.position = glm::vec3(0, 0, 600),
		.orientation = orientation,
		.intensity = 2.54,	// 100.000lux * exposure(ev = 15)
	};

	m_scene.camera.position = glm::vec3(0, 0, 150);

	m_scene.camera.fov = {
		70 * m_configuration.resolution.x / m_configuration.resolution.y,
		70,
	};

	registerPasses();

	for (auto& allocation : m_stagingAllocations) {
		allocation = StagingAllocation(m_resourceManager);
	}

	auto commandBuffer = CommandBuffer(m_resourceManager, m_stagingAllocations[0]);
	m_sceneManager.init(commandBuffer);
	submit(commandBuffer);

	UI::Data.renderingData.featureRegister = m_featureRegister;
	m_graph.emplace(m_configuration, m_taskRegister, Instance::Get().swapchain, m_resourceManager, m_materialManager);
	updateGraph(m_taskRegister, *m_graph, m_scene);
}

void Renderer::render() {
	m_currentFrame++;
	m_stagingAllocations[m_currentFrame % 3].reset();
	m_materialManager.update();
	auto swapchainResolution = Instance::Get().swapchain.getResolution();

	if (swapchainResolution.width == 0 && swapchainResolution.height == 0) {
		Instance::Get().swapchain.rebuild();
		return;
	}

	m_configuration.resolution = {
		swapchainResolution.width,
		swapchainResolution.height,
	};

	while (m_transientAllocations.size() > 0 && m_currentFrame > 3 &&
		   m_transientAllocations.front().frame < (m_currentFrame - 3)) {
		auto allocation = m_transientAllocations.front();
		m_resourceManager.freeAllocation(allocation.allocation);
		m_transientAllocations.pop();
	}

	glm::mat3 orientation =
		glm::mat3(glm::rotate(glm::mat4(1.0f), UI::Data.lightingData.sunAngleRad, glm::vec3(1, 0, 0)));

	m_scene.light.orientation = orientation;

	bool res = m_graph->submit(m_scene);

	if (m_loadingScene) {
		auto commandBuffer = getCommandBuffer();
		std::size_t loadedCount = m_sceneManager.sync(commandBuffer);
		submit(commandBuffer);

		UI::Data.sceneData.resourceLoadedCount = loadedCount;

		if (loadedCount == m_resourceCount) {
			Instance::Get().device.waitIdle();
			m_loadingScene = false;
			auto scene = m_sceneManager.getScene();
			auto camera = m_scene.camera;
			auto light = m_scene.light;
			m_scene = scene;
			m_scene.camera = camera;
			m_scene.light = light;

			reloadGraphBuffers(m_scene.allocation, m_sharedSceneBuffers, m_resourceManager, *m_graph);
			if (Instance::Get().supportedExtensions.raytracing) m_graph->setBuffer(*m_tlas, m_scene.tlas->tlasBuffer);

			updateGraph(m_taskRegister, *m_graph, m_scene);

			UI::Data.sceneData.primitiveCount = m_scene.primitives.size();
		}
	}

	if (!res) {
		Instance::Get().swapchain.rebuild();
		auto swapchainResolution = Instance::Get().swapchain.getResolution();

		m_configuration.resolution = {
			swapchainResolution.width,
			swapchainResolution.height,
		};
		updateGraph(m_taskRegister, *m_graph, m_scene);
	}

	if (UI::Data.renderingData.updated) {
		updateGraph(m_taskRegister, *m_graph, m_scene);
	}
};

void Renderer::setResolution(int width, int height) {
	auto& swapchain = Instance::Get().swapchain;

	swapchain.setResolutionHint({(uint32_t)width, (uint32_t)height});
	swapchain.rebuild();

	m_configuration.resolution = {
		width,
		height,
	};
	updateGraph(m_taskRegister, *m_graph, m_scene);
}

void Renderer::load(const std::filesystem::path& path) {
	Instance::Get().device.waitIdle();
	m_loadingScene = true;

	auto commandBuffer = getCommandBuffer();
	m_resourceCount = m_sceneManager.loadAsync(path, commandBuffer);
	submit(commandBuffer);

	UI::Data.sceneData.scenePath = path.string();
	UI::Data.sceneData.resourceCount = m_resourceCount;
}
CommandBuffer Renderer::getCommandBuffer() {
	return CommandBuffer(m_resourceManager, m_stagingAllocations[m_currentFrame % 3]);
}
Renderer::SubmissionHandle Renderer::submit(
	const CommandBuffer& commandBuffer, std::optional<SubmissionHandle> waitHandle
) {
	auto commandBufferAllocationResult = Instance::Get().device.allocateCommandBuffers(
		vk::CommandBufferAllocateInfo {
			.commandPool = m_commandPool,
			.level = vk::CommandBufferLevel::ePrimary,
			.commandBufferCount = 1,
		}
	);
	auto vulkanBuffer = commandBufferAllocationResult.value[0];

	vulkanBuffer.begin(vk::CommandBufferBeginInfo {.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});

	auto runner = CommandBufferRunner(vulkanBuffer, commandBuffer, m_resourceManager);

	vulkanBuffer.end();

	vk::CommandBufferSubmitInfo commandBufferInfo {
		.commandBuffer = vulkanBuffer,
	};

	vk::SemaphoreSubmitInfo waitInfo;
	if (waitHandle.has_value()) {
		waitInfo = {
			.semaphore = waitHandle->semaphore,
			.value = waitHandle->syncValue,
			.stageMask = vk::PipelineStageFlagBits2::eAllCommands,
		};
	}

	m_submitCount++;
	vk::SemaphoreSubmitInfo signalInfo {
		.semaphore = m_semaphore,
		.value = m_submitCount,
	};

	commandBufferInfo.pNext = &signalInfo;

	auto submitStatus = m_graphicsQueue.submit2(
		vk::SubmitInfo2 {
			.waitSemaphoreInfoCount = waitHandle.has_value() ? 1u : 0,
			.pWaitSemaphoreInfos = &waitInfo,
			.commandBufferInfoCount = 1,
			.pCommandBufferInfos = &commandBufferInfo,
			.signalSemaphoreInfoCount = 1,
			.pSignalSemaphoreInfos = &signalInfo,
		}
	);

	if (auto transientAllocation = runner.getTransientAllocations()) {
		m_transientAllocations.push({*transientAllocation, m_currentFrame});
	}

	return {
		.semaphore = m_semaphore,
		.syncValue = m_submitCount,
	};
}
