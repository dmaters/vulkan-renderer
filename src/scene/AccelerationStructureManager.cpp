#include "AccelerationStructureManager.hpp"

#include <vector>

#include "CommandBuffer.hpp"
#include "Instance.hpp"
#include "resources/ResourceManager.hpp"

struct BLASAllocationSizes {
	std::vector<std::size_t> blas;
	std::vector<std::size_t> scratch;
};

static BLASAllocationSizes queryBLASAllocationInfo(std::span<Primitive> primitives) {
	auto& device = Instance::Get().device;

	std::vector<std::size_t> asBuffers;
	asBuffers.reserve(primitives.size());
	std::vector<std::size_t> scratchBuffers;
	scratchBuffers.reserve(primitives.size());

	for (auto& primitive : primitives) {
		vk::AccelerationStructureGeometryTrianglesDataKHR triangleLayout {
			.vertexFormat = vk::Format::eR32G32B32Sfloat,
			.indexType = vk::IndexType::eUint32,
		};

		vk::AccelerationStructureGeometryKHR geometry {
			.geometryType = vk::GeometryTypeKHR::eTriangles,
			.geometry = {.triangles = triangleLayout},
			.flags = vk::GeometryFlagBitsKHR::eOpaque,
		};
		vk::AccelerationStructureBuildGeometryInfoKHR geometryInfo {
			.type = vk::AccelerationStructureTypeKHR::eBottomLevel,
			.mode = vk::BuildAccelerationStructureModeKHR::eBuild,
			.geometryCount = 1,
			.pGeometries = &geometry,
		};

		auto sizes = device.getAccelerationStructureBuildSizesKHR(
			vk::AccelerationStructureBuildTypeKHR::eDevice, geometryInfo, primitive.indexCount / 3
		);

		asBuffers.push_back(sizes.accelerationStructureSize);
		scratchBuffers.push_back(sizes.buildScratchSize);
	}

	return BLASAllocationSizes {
		.blas = std::move(asBuffers),
		.scratch = std::move(scratchBuffers),
	};
}
struct TLASAllocationInfo {
	std::size_t tlas;
	std::size_t scratch;
	std::size_t instances;
};
static TLASAllocationInfo queryTLASAllocationInfo(std::size_t primitiveInstancesCount) {
	auto& device = Instance::Get().device;

	vk::AccelerationStructureGeometryKHR geometry {
		.geometryType = vk::GeometryTypeKHR::eInstances,
		.geometry = {.instances = vk::AccelerationStructureGeometryInstancesDataKHR {}},
	};
	vk::AccelerationStructureBuildGeometryInfoKHR tlasGeometryInfo {
		.type = vk::AccelerationStructureTypeKHR::eTopLevel,
		.mode = vk::BuildAccelerationStructureModeKHR::eBuild,
		.geometryCount = 1,
		.pGeometries = &geometry,
	};

	auto tlasSizes = device.getAccelerationStructureBuildSizesKHR(
		vk::AccelerationStructureBuildTypeKHR::eDevice, tlasGeometryInfo, primitiveInstancesCount
	);

	return {
		.tlas = tlasSizes.accelerationStructureSize,
		.scratch = tlasSizes.buildScratchSize,
		.instances = primitiveInstancesCount * sizeof(vk::AccelerationStructureInstanceKHR),
	};
}

void AccelerationStructureManager::addToScene(
	CommandBuffer& commandBuffer,
	BufferHandle vertexBuffer,
	BufferHandle indexBuffer,
	std::span<Primitive> primitives,
	std::span<glm::mat4> transforms
) {
	auto verticesIndex = commandBuffer.registerBuffer(vertexBuffer);
	auto indicesIndex = commandBuffer.registerBuffer(indexBuffer);

	auto blasInfo = queryBLASAllocationInfo(primitives);

	std::vector<ResourceManager::BufferDescription> blasDescriptions;
	blasDescriptions.reserve(blasInfo.blas.size());

	for (const auto& size : blasInfo.blas) {
		blasDescriptions.push_back({
			.size = (uint32_t)size,
			.usage = vk::BufferUsageFlagBits::eAccelerationStructureStorageKHR |
					 vk::BufferUsageFlagBits::eShaderDeviceAddress,
		});
	}
	auto blasAllocation =
		m_resourceManager.createResources({}, blasDescriptions, ResourceManager::MemoryLocation::Device);

	std::vector<CommandBuffer::BLASBuildInfo> blasBuildInfos;
	blasBuildInfos.reserve(primitives.size());
	auto blasBufferHandles = m_resourceManager.getBuffers(blasAllocation);

	std::vector<CommandBuffer::BufferIndex> blasIndices;
	blasIndices.reserve(blasBufferHandles.size());

	for (const auto& handle : blasBufferHandles) {
		auto blas = commandBuffer.registerBuffer(handle);
		blasIndices.push_back(blas);
		m_blases[handle.value] = nullptr;
	}
	for (int i = 0; i < primitives.size(); i++) {
		auto scratch = commandBuffer.createBuffer({.size = blasInfo.scratch[i]});

		blasBuildInfos.push_back({
			.blasBuffer = blasIndices[i],
			.scratch = scratch,
			.blas = &m_blases[blasBufferHandles[i].value],
			.primitive = {
						  .baseVertex = primitives[i].baseVertex,
						  .baseIndex = primitives[i].baseIndex,
						  .indexCount = primitives[i].indexCount,
						  .vertexCount = primitives[i].vertexCount,
						  },
		});
	}

	commandBuffer.buildBLAS(verticesIndex, indicesIndex, std::move(blasBuildInfos));

	auto tlasInfo = queryTLASAllocationInfo(primitives.size());
	auto tlasAllocation = m_resourceManager.createResources(
		{},
		{{
		    .size = (uint32_t) tlasInfo.tlas,
			.usage =  vk::BufferUsageFlagBits::eAccelerationStructureStorageKHR | vk::BufferUsageFlagBits::eShaderDeviceAddress,
		}},
		ResourceManager::MemoryLocation::Device
	);

	std::vector<CommandBuffer::BLASInstance> blasInstances;
	blasInstances.reserve(primitives.size());

	for (int i = 0; i < primitives.size(); i++) {
		blasInstances.push_back({
			.blasBuffer = blasIndices[i],
			.blas = &m_blases[blasBufferHandles[i].value],
			.position = &transforms[primitives[i].baseTransform],
		});
	}

	auto tlasIndex = commandBuffer.registerBuffer(m_resourceManager.getBuffers(tlasAllocation)[0]);
	auto tlasScratch = commandBuffer.createBuffer({.size = tlasInfo.scratch});

	m_tlas.emplace(nullptr);
	m_tlasAllocation = tlasAllocation;
	commandBuffer.buildTLAS(tlasIndex, tlasScratch, blasInstances, &(*m_tlas));
}
