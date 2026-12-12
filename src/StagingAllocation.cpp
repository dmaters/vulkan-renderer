#include "StagingAllocation.hpp"

#include <vulkan/vulkan.hpp>

StagingAllocation::StagingAllocation(ResourceManager& resourceManager) {
	allocation = resourceManager.createResources({}, {{.size = Size, .usage = vk::BufferUsageFlagBits::eTransferSrc }}, ResourceManager::MemoryLocation::Host);
	handle = resourceManager.getBuffers(allocation)[0];
	basePtr = (std::byte*)resourceManager.getBuffer(handle).data;
}
