#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <flat_map>
#include <glm/glm.hpp>
#include <variant>
#include <vector>
#include <vulkan/vulkan.hpp>

#include "StagingAllocation.hpp"
#include "rendergraph/ResourceUsage.hpp"
#include "resources/ResourceManager.hpp"
#include "utils/IndexVector.hpp"

class CommandBuffer {
public:
	enum class BufferIndex : uint32_t;
	enum class ImageIndex : uint32_t;

	using ResourceIndex = uint32_t;

	struct BufferDescription {
		std::size_t size;
	};

	struct ImageDescription {
		std::size_t width;
		std::size_t height;
		std::size_t depth;
		std::size_t miplevels;
		vk::Format format;
	};
	static const std::size_t StagingBufferSize = 1 << 28;

private:
	friend class CommandBufferRunner;

	struct BufferToBufferCopy;
	struct BufferToImageCopy;
	struct ImageClear;
	struct BuildBLAS;
	struct BuildTLAS;

	using Operation = std::variant<BufferToBufferCopy, BufferToImageCopy, ImageClear, BuildBLAS, BuildTLAS>;

	std::vector<Operation> m_operations;
	using OperationIndex = std::size_t;

	StagingAllocation& m_stagingAllocation;
	BufferIndex m_stagingAllocationIndex;

	std::flat_map<BufferIndex, BufferHandle> m_stagingBufferHandles;

	struct ResourceReference {
		OperationIndex operation;
		ResourceUsage::Type usage;
	};
	IndexVector<ImageIndex, std::vector<ResourceReference>> m_imageReferences;
	IndexVector<BufferIndex, std::vector<ResourceReference>> m_bufferReferences;

	std::flat_map<ImageIndex, ImageDescription> m_imageDescriptions;
	std::flat_map<BufferIndex, BufferDescription> m_bufferDescriptions;

	std::flat_map<ImageIndex, ImageHandle> m_externalImages;
	std::flat_map<BufferIndex, BufferHandle> m_externalBuffers;

	std::size_t m_imageCount = 1;
	std::size_t m_bufferCount = 1;

	ResourceManager& m_resourceManager;

public:
	CommandBuffer(ResourceManager& resourceManager, StagingAllocation& stagingAllocation);

	BufferIndex createBuffer(const BufferDescription& bufferDescription);
	ImageIndex createImage(const ImageDescription& description);

	BufferIndex registerBuffer(BufferHandle buffer);
	ImageIndex registerImage(ImageHandle image);

	struct BufferCopyRegion {
		std::size_t originOffset;
		std::size_t destinationOffset;
		std::size_t size;
	};
	void copy(BufferIndex origin, BufferIndex destination, const BufferCopyRegion& region);
	void copy(BufferIndex origin, BufferIndex destination);

	struct BufferImageCopyRegion {
		std::size_t bufferSize;
		std::size_t bufferOffset;
		std::size_t mipLevel;
	};
	void copy(BufferIndex origin, ImageIndex image, const BufferImageCopyRegion& region);
	void copy(BufferIndex origin, ImageIndex image);

	void uploadToBuffer(BufferIndex buffer, auto data, std::size_t offset = 0);
	void clear(ImageIndex image, const std::array<float, 4>& color);

	struct BLASBuildInfo {
		BufferIndex blasBuffer;
		BufferIndex scratch;
		vk::AccelerationStructureKHR* blas;

		struct Primitive {
			std::size_t baseVertex;
			std::size_t baseIndex;
			std::size_t indexCount;
			std::size_t vertexCount;
		};
		Primitive primitive;
	};
	void buildBLAS(BufferIndex vertexBuffer, BufferIndex indexBuffer, std::vector<BLASBuildInfo> buildInfos);

	struct BLASInstance {
		BufferIndex blasBuffer;
		vk::AccelerationStructureKHR* blas;
		glm::mat4* position;
	};

	void buildTLAS(
		BufferIndex tlasBuffer,
		BufferIndex scratch,
		std::vector<BLASInstance> instances,
		vk::AccelerationStructureKHR* tlas
	);
};

struct CommandBuffer::BufferToBufferCopy {
	BufferIndex origin;
	BufferIndex destination;

	struct CopyRegion {
		std::size_t originOffset;
		std::size_t destinationOffset;
		std::size_t size;
	};
	CopyRegion region;
};
struct CommandBuffer::BufferToImageCopy {
	BufferIndex origin;
	ImageIndex destination;
	struct CopyRegion {
		std::size_t originOffset;
		std::size_t size;
		std::size_t destinationMip;
	};
	CopyRegion region;
};

struct CommandBuffer::ImageClear {
	ImageIndex image;
	std::array<float, 4> clearValue;
};

struct CommandBuffer::BuildBLAS {
	BufferIndex vertexBuffer;
	BufferIndex indexBuffer;
	std::vector<BLASBuildInfo> buildInfo;
};
struct CommandBuffer::BuildTLAS {
	BufferIndex tlasBuffer;
	BufferIndex scratch;

	std::vector<BLASInstance> instances;

	vk::AccelerationStructureKHR* tlas;
};
