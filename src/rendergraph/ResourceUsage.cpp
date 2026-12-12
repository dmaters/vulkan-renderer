#include "ResourceUsage.hpp"

using namespace ResourceUsage;

std::optional<vk::DescriptorType> ResourceUsage::GetDescriptorType(ResourceUsage::Type usage, bool isBuffer) {
	switch (usage) {
		case ResourceUsage::Type::SampledRead:
			return vk::DescriptorType::eSampledImage;
		case ResourceUsage::Type::ShaderWrite:
			return isBuffer ? vk::DescriptorType::eStorageBuffer : vk::DescriptorType::eStorageImage;
		case ResourceUsage::Type::ShaderRead:
			return isBuffer ? vk::DescriptorType::eStorageBuffer : vk::DescriptorType::eSampledImage;
		case ResourceUsage::Type::StorageBufferWrite:
		case ResourceUsage::Type::StorageBufferRead:
			return vk::DescriptorType::eStorageBuffer;
		case ResourceUsage::Type::UniformBuffer:
			return vk::DescriptorType::eUniformBuffer;
		case ResourceUsage::Type::AccellerationStructureRead:
			return vk::DescriptorType::eAccelerationStructureKHR;
		default:
			return std::nullopt;
	}
}

Access ResourceUsage::GetAccess(Type type) {
	switch (type) {
		case Type::SampledRead:
			return {
				.stage = vk::PipelineStageFlagBits2::eFragmentShader | vk::PipelineStageFlagBits2::eComputeShader,
				.access = vk::AccessFlagBits2::eShaderSampledRead,
				.layout = vk::ImageLayout::eShaderReadOnlyOptimal,
			};
		case Type::ShaderRead:
			return {
				.stage = vk::PipelineStageFlagBits2::eComputeShader,
				.access = vk::AccessFlagBits2::eShaderRead,
				.layout = vk::ImageLayout::eGeneral,
			};
		case Type::ShaderWrite:
			return {
				.stage = vk::PipelineStageFlagBits2::eComputeShader | vk::PipelineStageFlagBits2::eRayTracingShaderKHR,
				.access = vk::AccessFlagBits2::eShaderWrite,
				.layout = vk::ImageLayout::eGeneral,
			};
		case Type::ColorAttachmentWrite:
			return {
				.stage = vk::PipelineStageFlagBits2::eColorAttachmentOutput,
				.access = vk::AccessFlagBits2::eColorAttachmentWrite,
				.layout = vk::ImageLayout::eColorAttachmentOptimal,
			};
		case Type::DepthStencilRead:
		case Type::DepthStencilWrite:
			return {
				.stage =
					vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
				.access = vk::AccessFlagBits2::eDepthStencilAttachmentRead |
						  vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
				.layout = vk::ImageLayout::eDepthStencilAttachmentOptimal,
			};
		case Type::VertexBuffer:
			return {
				.stage = vk::PipelineStageFlagBits2::eVertexInput,
				.access = vk::AccessFlagBits2::eVertexAttributeRead,
				.layout = vk::ImageLayout::eUndefined,
			};
		case Type::IndexBuffer:
			return {
				.stage = vk::PipelineStageFlagBits2::eIndexInput,
				.access = vk::AccessFlagBits2::eIndexRead,
				.layout = vk::ImageLayout::eUndefined,
			};
		case Type::UniformBuffer:
			return {
				.stage = vk::PipelineStageFlagBits2::eVertexShader | vk::PipelineStageFlagBits2::eFragmentShader |
						 vk::PipelineStageFlagBits2::eRayTracingShaderKHR,
				.access = vk::AccessFlagBits2::eUniformRead,
				.layout = vk::ImageLayout::eUndefined,
			};
		case Type::StorageBufferWrite:
			return {
				.stage = vk::PipelineStageFlagBits2::eComputeShader | vk::PipelineStageFlagBits2::eRayTracingShaderKHR,
				.access = vk::AccessFlagBits2::eShaderStorageWrite,
				.layout = vk::ImageLayout::eUndefined,
			};
		case Type::StorageBufferRead:
			return {
				.stage = vk::PipelineStageFlagBits2::eComputeShader | vk::PipelineStageFlagBits2::eRayTracingShaderKHR,
				.access = vk::AccessFlagBits2::eShaderStorageRead,
				.layout = vk::ImageLayout::eUndefined,
			};
		case Type::TransferSrc:
			return {
				.stage = vk::PipelineStageFlagBits2::eTransfer,
				.access = vk::AccessFlagBits2::eTransferRead,
				.layout = vk::ImageLayout::eTransferSrcOptimal,
			};
		case Type::TransferDst:
			return {
				.stage = vk::PipelineStageFlagBits2::eTransfer,
				.access = vk::AccessFlagBits2::eTransferWrite,
				.layout = vk::ImageLayout::eTransferDstOptimal,

			};
		case Type::IndirectBufferRead:
			return {
				.stage = vk::PipelineStageFlagBits2::eDrawIndirect,
				.access = vk::AccessFlagBits2::eIndirectCommandRead,
				.layout = vk::ImageLayout::eUndefined,
			};

		default:
			return {};
	}
}

bool ResourceUsage::IsReadAccess(ResourceUsage::Type type) {
	switch (type) {
		case Type::SampledRead:
		case Type::ShaderRead:
		case Type::DepthStencilRead:
		case Type::VertexBuffer:
		case Type::IndexBuffer:
		case Type::UniformBuffer:
		case Type::StorageBufferRead:
		case Type::IndirectBufferRead:
			return true;
		default:
			return false;
	}
}

vk::ImageUsageFlags ResourceUsage::GetImageUsageFlags(Type type) {
	switch (type) {
		case Type::SampledRead:
		case Type::ShaderRead:
			return vk::ImageUsageFlagBits::eSampled;
		case Type::ShaderWrite:
			return vk::ImageUsageFlagBits::eStorage;
		case Type::ColorAttachmentWrite:
			return vk::ImageUsageFlagBits::eColorAttachment;
		case Type::DepthStencilRead:
		case Type::DepthStencilWrite:
			return vk::ImageUsageFlagBits::eDepthStencilAttachment;
		case Type::TransferSrc:
			return vk::ImageUsageFlagBits::eTransferSrc;
		case Type::TransferDst:
			return vk::ImageUsageFlagBits::eTransferDst;
		default:
			return {};
	}
}
vk::BufferUsageFlags ResourceUsage::GetBufferUsageFlags(Type type) {
	switch (type) {
		case Type::StorageBufferWrite:
		case Type::StorageBufferRead:
		case Type::ShaderWrite:
			return vk::BufferUsageFlagBits::eStorageBuffer;
		case Type::VertexBuffer:
			return vk::BufferUsageFlagBits::eVertexBuffer;
		case Type::IndexBuffer:
			return vk::BufferUsageFlagBits::eIndexBuffer;
		case Type::UniformBuffer:
			return vk::BufferUsageFlagBits::eUniformBuffer;
		case Type::IndirectBufferRead:
			return vk::BufferUsageFlagBits::eIndirectBuffer;
		case Type::TransferSrc:
			return vk::BufferUsageFlagBits::eTransferSrc;
		case Type::TransferDst:
			return vk::BufferUsageFlagBits::eTransferDst;
		case Type::AccellerationStructureRead:
			return vk::BufferUsageFlagBits::eAccelerationStructureStorageKHR |
				   vk::BufferUsageFlagBits::eAccelerationStructureBuildInputReadOnlyKHR;
		default:
			return {};
	}
}
