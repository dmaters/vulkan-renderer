#pragma once

#include <cstddef>
#include <vulkan/vulkan.hpp>

struct SubmissionHandle {
	vk::Semaphore semaphore;
	std::size_t syncValue;

	void wait();
};
