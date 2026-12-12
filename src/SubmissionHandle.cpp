#include "SubmissionHandle.hpp"

#include "Instance.hpp"
void SubmissionHandle::wait() {
	auto _ = Instance::Get().device.waitSemaphores(
		vk::SemaphoreWaitInfo {
			.semaphoreCount = 1,
			.pSemaphores = &semaphore,
			.pValues = &syncValue,
		},
		UINT64_MAX
	);
}
