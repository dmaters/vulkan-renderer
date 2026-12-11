#pragma once
#include "CommandBuffer.hpp"
#include "StagingAllocation.hpp"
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
	void command(const CommandBuffer::BuildBLAS&);
	void command(const CommandBuffer::BuildTLAS&);

	std::optional<ResourceManager::AllocationIndex> m_transientAllocation;
	StagingAllocation& m_stagingAllocation;

public:
	CommandBufferRunner(
		vk::CommandBuffer& vulkanBuffer, const CommandBuffer& commandBuffer, ResourceManager& resourceManager
	);

	std::optional<ResourceManager::AllocationIndex> getTransientAllocations() { return m_transientAllocation; }
};
