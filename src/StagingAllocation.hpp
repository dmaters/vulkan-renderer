#pragma once
#include <cstddef>

#include "resources/ResourceManager.hpp"

struct StagingAllocation {
	static const std::size_t Size = 1 << 18;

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
