#include "CommandBuffer.hpp"

CommandBuffer::CommandBuffer(ResourceManager& resourceManager) : m_resourceManager(resourceManager) {
	auto allocation = resourceManager.createResources({}, {
	    ResourceManager::BufferDescription {
			.size = CommandBuffer::StagingBufferSize,
			.usage = vk::BufferUsageFlagBits::eTransferSrc,
			},
	}, ResourceManager::MemoryLocation::Host);
	auto handle = resourceManager.getBuffers(allocation)[0];

	auto index = registerBuffer(handle);

	m_stagingBuffers[0] = {
		.allocation = allocation,
		.buffer = index,
		.occupiedOffset = 0,
	};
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
	CommandBuffer::BufferIndex stagingBuffer;
	std::size_t stagingOffset;
	std::size_t size = sizeof(data);

	// TODO: Fetch new temporary block if not available
	assert(CommandBuffer::StagingBufferSize - m_stagingBuffers[0].occupiedOffset < size);

	stagingOffset = m_stagingBuffers[0].occupiedOffset;
	m_stagingBuffers[0].occupiedOffset += size;
	stagingBuffer = m_stagingBuffers[0].buffer;

	auto* stagingAddress = (std::byte*)m_resourceManager.getBuffer(m_stagingBufferHandles[stagingBuffer]).data;
	std::memcpy(stagingAddress, data, size);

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
