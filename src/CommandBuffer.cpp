#include "CommandBuffer.hpp"

#include <array>
#include <vector>

CommandBuffer::CommandBuffer(ResourceManager& resourceManager, StagingAllocation& stagingAllocation) :
	m_stagingAllocation(stagingAllocation), m_resourceManager(resourceManager) {
	m_stagingAllocationIndex = registerBuffer(stagingAllocation.handle);
}

CommandBuffer::BufferIndex CommandBuffer::createBuffer(const BufferDescription& description) {
	CommandBuffer::BufferIndex index = CommandBuffer::BufferIndex(m_bufferCount);
	m_bufferCount++;
	m_bufferDescriptions[index] = description;

	return index;
}
CommandBuffer::ImageIndex CommandBuffer::createImage(const CommandBuffer::ImageDescription& description) {
	CommandBuffer::ImageIndex index = CommandBuffer::ImageIndex(m_imageCount);
	m_imageCount++;
	m_imageDescriptions[index] = description;

	return index;
}

CommandBuffer::BufferIndex CommandBuffer::registerBuffer(BufferHandle buffer) {
	CommandBuffer::BufferIndex index = CommandBuffer::BufferIndex(m_bufferCount);
	m_bufferCount++;
	m_externalBuffers[index] = buffer;

	return index;
}
CommandBuffer::ImageIndex CommandBuffer::registerImage(ImageHandle image) {
	CommandBuffer::ImageIndex index = CommandBuffer::ImageIndex(m_imageCount);
	m_imageCount++;
	m_externalImages[index] = image;

	return index;
}

void CommandBuffer::copy(CommandBuffer::BufferIndex origin, CommandBuffer::BufferIndex destination) {
	auto operationIndex = m_operations.size();

	m_bufferReferences[origin].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferSrc,
	});
	m_bufferReferences[destination].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferDst,
	});

	std::size_t size = 0;
	if (m_bufferDescriptions.contains(origin))
		size = m_bufferDescriptions[origin].size;
	else
		size = m_resourceManager.getBuffer(m_externalBuffers[origin]).size;

	m_operations.push_back(
		BufferToBufferCopy {
			.origin = origin,
			.destination = destination,
			.region = {
					   .originOffset = 0,
					   .destinationOffset = 0,
					   .size = size,
					   }
	}
	);
}
struct BufferCopyRegion {
	std::size_t originOffset;
	std::size_t destinationOffset;
	std::size_t size;
};
void CommandBuffer::copy(
	CommandBuffer::BufferIndex origin,
	CommandBuffer::BufferIndex destination,
	const CommandBuffer::BufferCopyRegion& region
) {
	auto operationIndex = m_operations.size();

	m_bufferReferences[origin].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferSrc,
	});
	m_bufferReferences[destination].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferDst,
	});

	m_operations.push_back(
		BufferToBufferCopy {
			.origin = origin,
			.destination = destination,
			.region = {
					   .originOffset = region.originOffset,
					   .destinationOffset = region.destinationOffset,
					   .size = region.size,
					   }
	}
	);
}

void CommandBuffer::copy(CommandBuffer::BufferIndex origin, CommandBuffer::ImageIndex destination) {
	auto operationIndex = m_operations.size();

	m_bufferReferences[origin].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferSrc,
	});
	m_imageReferences[destination].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferDst,
	});

	std::size_t size = 0;
	if (m_bufferDescriptions.contains(origin))
		size = m_bufferDescriptions[origin].size;
	else
		size = m_resourceManager.getBuffer(m_externalBuffers[origin]).size;

	m_operations.push_back(
		BufferToImageCopy {
			.origin = origin,
			.destination = destination,
			.region = {
					   .originOffset = 0,
					   .size = size,
					   .destinationMip = 0,
					   }
	}
	);
}

void CommandBuffer::copy(
	CommandBuffer::BufferIndex origin,
	CommandBuffer::ImageIndex destination,
	const CommandBuffer::BufferImageCopyRegion& region
) {
	auto operationIndex = m_operations.size();

	m_bufferReferences[origin].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferSrc,
	});

	m_imageReferences[destination].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferDst,
	});

	m_operations.push_back(
		BufferToImageCopy {
			.origin = origin,
			.destination = destination,
			.region = {
					   .originOffset = region.bufferOffset,
					   .size = region.bufferSize,
					   .destinationMip = region.mipLevel,
					   }
	}
	);
}

void CommandBuffer::uploadToBuffer(CommandBuffer::BufferIndex buffer, auto data, std::size_t offset) {
	auto operationIndex = m_operations.size();

	auto stagingOffset = m_stagingAllocation.push(data);
	auto size = sizeof(data);

	CommandBuffer::BufferIndex stagingBuffer = m_stagingAllocationIndex;

	m_bufferReferences[stagingBuffer].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferSrc,
	});

	m_bufferReferences[buffer].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferDst,
	});

	m_operations.push_back(
		BufferToBufferCopy {
			.origin = stagingBuffer,
			.destination = buffer,
			.region = {
					   .originOffset = stagingOffset,
					   .destinationOffset = offset,
					   .size = size,
					   }
	}
	);
}
void CommandBuffer::clear(CommandBuffer::ImageIndex image, const std::array<float, 4>& clearValue) {
	auto operationIndex = m_operations.size();

	m_imageReferences[image].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::TransferDst,
	});

	m_operations.push_back(
		ImageClear {
			.image = image,
			.clearValue = clearValue,
		}
	);
}

void CommandBuffer::buildBLAS(
	BufferIndex vertexBuffer, BufferIndex indexBuffer, std::vector<BLASBuildInfo> buildInfos
) {
	auto operationIndex = m_operations.size();

	m_bufferReferences[vertexBuffer].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::StorageBufferRead,
	});

	m_bufferReferences[indexBuffer].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::StorageBufferRead,
	});

	for (const auto& info : buildInfos) {
		m_bufferReferences[info.blasBuffer].push_back({
			.operation = operationIndex,
			.usage = ResourceUsage::Type::StorageBufferWrite,
		});
		m_bufferReferences[info.scratch].push_back({
			.operation = operationIndex,
			.usage = ResourceUsage::Type::StorageBufferWrite,
		});
	}

	m_operations.push_back(
		BuildBLAS {
			.vertexBuffer = vertexBuffer,
			.indexBuffer = indexBuffer,
			.buildInfo = std::move(buildInfos),
		}
	);
}

void CommandBuffer::buildTLAS(
	BufferIndex tlasBuffer, BufferIndex scratch, std::vector<BLASInstance> instances, vk::AccelerationStructureKHR* tlas
) {
	auto operationIndex = m_operations.size();

	m_bufferReferences[tlasBuffer].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::AccellerationStructureRead,
	});

	m_bufferReferences[scratch].push_back({
		.operation = operationIndex,
		.usage = ResourceUsage::Type::StorageBufferWrite,
	});

	for (const auto& instance : instances) {
		m_bufferReferences[instance.blasBuffer].push_back({
			.operation = operationIndex,
			.usage = ResourceUsage::Type::AccellerationStructureRead,
		});
	}

	m_operations.push_back(
		BuildTLAS {
			.tlasBuffer = tlasBuffer,
			.scratch = scratch,
			.instances = std::move(instances),
			.tlas = tlas,
		}
	);
}
