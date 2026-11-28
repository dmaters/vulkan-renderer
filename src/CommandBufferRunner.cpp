#include "CommandBufferRunner.hpp"

#include <functional>
#include <ranges>

#include "resources/ResourceManager.hpp"
#include "utils/FixedVector.hpp"

template <class... Ts>
struct overloaded : Ts... {
	using Ts::operator()...;
};

CommandBufferRunner::CommandBufferRunner(
	vk::CommandBuffer& vulkanBuffer, CommandBuffer& commandBuffer, ResourceManager& resourceManager
) :
	m_resourceManager(resourceManager), m_vulkanBuffer(vulkanBuffer) {
	std::vector<ResourceManager::ImageDescription> images {};

	for (const auto& [image, references] : commandBuffer.m_imageReferences.items()) {
		vk::ImageUsageFlags usageFlags {};
		for (auto& [task, usage] : references) {
			usageFlags |= ResourceUsage::GetImageUsageFlags(usage);
		}
		images.push_back({
			.width = (uint32_t)commandBuffer.m_imageDescriptions[image].width,
			.height = (uint32_t)commandBuffer.m_imageDescriptions[image].height,
			.depth = (uint32_t)commandBuffer.m_imageDescriptions[image].depth,
			.miplevels = (uint32_t)commandBuffer.m_imageDescriptions[image].miplevels,
			.format = commandBuffer.m_imageDescriptions[image].format,
			.usage = usageFlags,

		});
	}
	std::vector<ResourceManager::BufferDescription> buffers {};

	for (const auto& [buffer, references] : commandBuffer.m_bufferReferences.items()) {
		vk::BufferUsageFlags usageFlags {};
		for (auto& [task, usage] : references) {
			usageFlags |= ResourceUsage::GetBufferUsageFlags(usage);
		}
		buffers.push_back({
			.size = (uint32_t)commandBuffer.m_bufferDescriptions[buffer].size,
			.usage = usageFlags,
		});
	}

	auto allocationIndex = resourceManager.createResources(images, buffers, ResourceManager::MemoryLocation::Device);

	m_images.append_range(std::views::repeat(ImageHandle {}, commandBuffer.m_imageCount));
	for (const auto& [resourceData, handle] :
		 std::views::zip(commandBuffer.m_imageDescriptions, resourceManager.getImages(allocationIndex))) {
		const auto& [index, desc] = resourceData;
		m_images[index] = handle;
	}
	for (const auto& [index, handle] : commandBuffer.m_externalImages) {
		m_images[index] = handle;
	}

	m_buffers.append_range(std::views::repeat(BufferHandle {}, commandBuffer.m_bufferCount));
	for (const auto& [resourceData, handle] :
		 std::views::zip(commandBuffer.m_bufferDescriptions, resourceManager.getBuffers(allocationIndex))) {
		const auto& [index, desc] = resourceData;
		m_buffers[index] = handle;
	}

	for (const auto& [index, handle] : commandBuffer.m_externalBuffers) {
		m_buffers[index] = handle;
	}

	for (const auto& operation : commandBuffer.m_operations) std::visit([&](const auto& c) { command(c); }, operation);

	for (int i = 0; i < commandBuffer.m_stagingBuffers.size(); i++) {
		m_transientAllocations.push_back(commandBuffer.m_stagingBuffers[i].allocation);
	}
	m_transientAllocations.push_back(allocationIndex);
}

void CommandBufferRunner::writeBarrier(
	std::span<const CommandBuffer::ImageIndex> imageIndices,
	std::span<const ResourceUsage::Type> imageUsages,
	std::span<const CommandBuffer::BufferIndex> bufferIndices,
	std::span<const ResourceUsage::Type> bufferUsages
) {
	auto buildImageBarrier =
		[&](const Image& image, ResourceUsage::Type previousUsage, ResourceUsage::Type currentUsage) {
			auto previousAccess = ResourceUsage::GetAccess(previousUsage);
			auto currentAccess = ResourceUsage::GetAccess(currentUsage);

			return vk::ImageMemoryBarrier2 {
				.srcStageMask = previousAccess.stage,
				.srcAccessMask = previousAccess.access,
				.dstStageMask = currentAccess.stage,
				.dstAccessMask = currentAccess.access,
				.oldLayout = previousAccess.layout,
				.newLayout = currentAccess.layout,
				.image = image.image,
				.subresourceRange = {
									 .aspectMask = image.getAspectFlags(),
									 .levelCount = image.mipLevels,
									 .layerCount = 1,
									 },
			};
		};

	auto images = imageIndices | std::views::transform([&](auto index) -> const Image& {
					  return m_resourceManager.getImage(m_images[index]);
				  });
	auto previousImageUsages = imageIndices | std::views::transform([&](auto index) { return m_imageUsages[index]; });

	auto imageBarriers = std::ranges::zip_transform_view(buildImageBarrier, images, previousImageUsages, imageUsages) |
						 std::ranges::to<std::vector>();

	std::ranges::for_each(std::views::zip(imageIndices, imageUsages), [&](const auto& image) {
		const auto& [index, usage] = image;
		m_imageUsages[index] = usage;
	});

	auto buildBufferBarriers =
		[&](const Buffer& buffer, ResourceUsage::Type previousUsage, ResourceUsage::Type currentUsage) {
			auto previousAccess = ResourceUsage::GetAccess(previousUsage);
			auto currentAccess = ResourceUsage::GetAccess(currentUsage);

			return vk::BufferMemoryBarrier2 {
				.srcStageMask = previousAccess.stage,
				.srcAccessMask = previousAccess.access,
				.dstStageMask = currentAccess.stage,
				.dstAccessMask = currentAccess.access,
				.buffer = buffer.buffer,
			};
		};

	auto buffers = bufferIndices | std::views::transform([&](auto index) -> const Buffer& {
					   return m_resourceManager.getBuffer(m_buffers[index]);
				   });
	auto previousBufferUsages =
		bufferIndices | std::views::transform([&](const auto& index) { return m_bufferUsages[index]; });

	auto bufferBarriers =
		std::ranges::zip_transform_view(buildBufferBarriers, buffers, previousBufferUsages, bufferUsages) |
		std::ranges::to<std::vector>();

	std::ranges::for_each(std::views::zip(bufferIndices, bufferUsages), [&](const auto& buffer) {
		const auto& [index, usage] = buffer;
		m_bufferUsages[index] = usage;
	});

	m_vulkanBuffer.pipelineBarrier2(
		vk::DependencyInfo {
			.bufferMemoryBarrierCount = (uint32_t)bufferBarriers.size(),
			.pBufferMemoryBarriers = bufferBarriers.data(),
			.imageMemoryBarrierCount = (uint32_t)imageBarriers.size(),
			.pImageMemoryBarriers = imageBarriers.data(),
		}
	);
}

void CommandBufferRunner::command(const CommandBuffer::BufferToBufferCopy& info) {
	writeBarrier(
		{},
		{},
		{ { info.origin, info.destination } },
		{ { ResourceUsage::Type::TransferSrc, ResourceUsage::Type::TransferDst } }
	);

	const auto& origin = m_resourceManager.getBuffer(m_buffers[info.origin]);
	const auto& destination = m_resourceManager.getBuffer(m_buffers[info.destination]);

	vk::BufferCopy region {.srcOffset = 0, .dstOffset = 0, .size = origin.size};

	m_vulkanBuffer.copyBuffer(origin.buffer, destination.buffer, 1, &region);
}

void CommandBufferRunner::command(const CommandBuffer::BufferToImageCopy& info) {
	writeBarrier(
		{{info.destination}},
		{{ResourceUsage::Type::TransferDst}},
		{{info.origin}},
		{{ResourceUsage::Type::TransferSrc}}
	);

	const auto& origin = m_resourceManager.getBuffer(m_buffers[info.origin]);
	const auto& destination = m_resourceManager.getImage(m_images[info.destination]);

	vk::BufferImageCopy region {
		.bufferOffset = info.region.originOffset,
		.imageSubresource =
			vk::ImageSubresourceLayers {
										.aspectMask = destination.getAspectFlags(),
										.mipLevel = (uint32_t)info.region.destinationMip,
										.baseArrayLayer = 0,
										.layerCount = 1,
										},
		.imageExtent = destination.size,
	};

	m_vulkanBuffer.copyBufferToImage(
		origin.buffer, destination.image, vk::ImageLayout::eTransferDstOptimal, 1, &region
	);
}

void CommandBufferRunner::command(const CommandBuffer::ImageClear& info) {
	writeBarrier({{info.image}}, {{ResourceUsage::Type::TransferDst}}, {}, {});

	const auto& image = m_resourceManager.getImage(m_images[info.image]);

	vk::ImageSubresourceRange range {
		.aspectMask = image.getAspectFlags(),
		.baseMipLevel = 0,
		.levelCount = 1,
		.baseArrayLayer = 0,
		.layerCount = 1,

	};
	if (image.getAspectFlags() & vk::ImageAspectFlagBits::eColor) {
		vk::ClearColorValue value {info.clearValue};
		m_vulkanBuffer.clearColorImage(image.image, vk::ImageLayout::eTransferDstOptimal, &value, 1, &range);
	} else {
		vk::ClearDepthStencilValue value {info.clearValue[0]};
		m_vulkanBuffer.clearDepthStencilImage(image.image, vk::ImageLayout::eTransferDstOptimal, &value, 1, &range);
	}
}
