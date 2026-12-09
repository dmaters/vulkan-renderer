#pragma once
#include <cassert>
#include <cstddef>

#include "resources/ResourceManager.hpp"

struct StagingAllocation {
	static const std::size_t Size = 1 << 28;

	ResourceManager::AllocationIndex allocation;
	BufferHandle handle;
	std::byte* basePtr;
	std::size_t occupiedOffset = 0;

	using Offset = std::size_t;
	Offset push(auto data);
	void reset() { occupiedOffset = 0; };

	StagingAllocation() {}
	StagingAllocation(ResourceManager& resourceManager);
};

StagingAllocation::Offset StagingAllocation::push(auto data) {
	assert((occupiedOffset + sizeof(data)) <= Size);

	std::memcpy((basePtr + occupiedOffset), &data, sizeof(data));
	auto dataOffset = occupiedOffset;
	occupiedOffset += sizeof(data);

	return dataOffset;
}
