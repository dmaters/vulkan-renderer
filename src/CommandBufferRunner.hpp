#pragma once
#include "CommandBuffer.hpp"
#include "resources/ResourceManager.hpp"
#include "utils/FixedVector.hpp"
#include "utils/IndexVector.hpp"

class CommandBufferRunner {
private:
	ResourceManager& m_resourceManager;
	vk::CommandBuffer m_vulkanBuffer;

	IndexVector<CommandBuffer::BufferIndex, ResourceUsage::Type> m_bufferUsages;
	IndexVector<CommandBuffer::ImageIndex, ResourceUsage::Type> m_imageUsages;

	IndexVector<CommandBuffer::ImageIndex, ImageHandle> m_images;
	IndexVector<CommandBuffer::BufferIndex, BufferHandle> m_buffers;

	void writeBarrier(
		std::span<const CommandBuffer::ImageIndex> imageIndices,
		std::span<const ResourceUsage::Type> imageUsages,
		std::span<const CommandBuffer::BufferIndex> bufferIndices,
		std::span<const ResourceUsage::Type> bufferUsages
	);

	void command(const CommandBuffer::BufferToBufferCopy&);
	void command(const CommandBuffer::BufferToImageCopy&);
	void command(const CommandBuffer::ImageClear&);

	FixedVector<ResourceManager::AllocationIndex, 6> m_transientAllocations;

public:
	CommandBufferRunner(
		vk::CommandBuffer& vulkanBuffer, CommandBuffer& commandBuffer, ResourceManager& resourceManager
	);

	FixedVector<ResourceManager::AllocationIndex, 6> getTransientAllocations() { return m_transientAllocations; }
};
