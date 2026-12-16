#include "../ComputePass.hpp"
#include "rendergraph/BuildContext.hpp"
#include "rendergraph/RenderGraphPasses.hpp"
#include "rendergraph/SetupContext.hpp"

using namespace rendergraph::passes;

struct HBAOData {
	TaskIndex sceneData;
	TaskIndex gbuffer;
	TaskIndex hdrOutput;

	MaterialIndex material;
};

static Task::Dependencies setup(Task::SetupContext& context) {
	auto data = context.getData<HBAOData>();

	return {
		.inputs =
			{
					 {context.getReference(data.sceneData, core::SceneDataSlots::Camera),
				 ResourceUsage::Type::UniformBuffer},
					 {context.getReference(data.gbuffer, core::GBufferSlots::WorldPos), ResourceUsage::Type::SampledRead},
					 {context.getReference(data.gbuffer, core::GBufferSlots::Depth), ResourceUsage::Type::SampledRead},
					 },
		.outputs = {
					 {context.getReference(data.hdrOutput, 0), ResourceUsage::Type::ShaderWrite},
					 },
	};
}

TaskIndex rendergraph::passes::post_processing::hbao(
	PassBuildContext& context, TaskIndex sceneData, TaskIndex gbuffer, TaskIndex hdrOutput
) {
	auto material = context.materialManager.registerComputeMaterial(
		"hbao",
		{"resources/shaders/pipelines/hbao.slang"},
		{
			{vk::DescriptorType::eUniformBuffer},
			{vk::DescriptorType::eSampledImage},
			{vk::DescriptorType::eSampledImage},
			{vk::DescriptorType::eStorageImage},
		}
	);

	return context.taskRegister.addTask(
		"hbao",
		{.setup = setup,
		 .build =
			 [](Task::BuildContext& context) {
				 auto& size = context.getOutput<Image&>(0).size;
				 ComputePass(
					 context, context.getData<HBAOData>().material, glm::uvec3(size.width / 8, size.height / 4, 1)
				 );
			 }},
		HBAOData {
			.sceneData = sceneData,
			.gbuffer = gbuffer,
			.hdrOutput = hdrOutput,
			.material = material,
		}
	);
}
