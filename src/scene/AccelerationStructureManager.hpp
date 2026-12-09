#pragma once

#include <flat_map>
#include <optional>
#include <span>
#include <vulkan/vulkan.hpp>

#include "CommandBuffer.hpp"
#include "resources/ResourceManager.hpp"
#include "scene/Primitive.hpp"
#include "vulkan/vulkan.hpp"

class AccelerationStructureManager {
public:
private:
	ResourceManager& m_resourceManager;
	std::optional<ResourceManager::AllocationIndex> m_blasAllocation;
	std::optional<ResourceManager::AllocationIndex> m_tlasAllocation;

	using BufferHandleProxy = std::size_t;
	std::flat_map<BufferHandleProxy, vk::AccelerationStructureKHR> m_blases;
	std::optional<vk::AccelerationStructureKHR> m_tlas;

public:
	AccelerationStructureManager(ResourceManager& resourceManager) : m_resourceManager(resourceManager) {}

	void addToScene(
		CommandBuffer& commandBuffer,
		BufferHandle vertexBuffer,
		BufferHandle indexBuffer,
		std::span<Primitive> primitives,
		std::span<glm::mat4> transforms
	);

	struct TLASData {
		BufferHandle buffer;
		vk::AccelerationStructureKHR accelerationStructure;
	};

	TLASData getTLAS() {
		return {
			.buffer = m_resourceManager.getBuffers(*m_tlasAllocation)[0],
			.accelerationStructure = *m_tlas,
		};
	};
};
