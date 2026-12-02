#include "StagingAllocation.hpp"

#include <vulkan/vulkan.hpp>

StagingAllocation::StagingAllocation(ResourceManager& resourceManager) {
	allocation = resourceManager.createResources({}, {{.size = Size, .usage = vk::BufferUsageFlagBits::eTransferSrc }}, ResourceManager::MemoryLocation::Host);
	handle = resourceManager.getBuffers(allocation)[0];
	basePtr = (std::byte*)resourceManager.getBuffer(handle).data;
}

StagingAllocation::Offset StagingAllocation::push(auto data) {
	assert((occupiedOffset + sizeof(data)) < Size);

	std::memcpy((basePtr + occupiedOffset), &data, sizeof(data));
	auto dataOffset = occupiedOffset;
	occupiedOffset += sizeof(data);

	return dataOffset;
}
