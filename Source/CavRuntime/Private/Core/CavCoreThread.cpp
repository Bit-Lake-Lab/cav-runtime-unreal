// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavCoreThread.h"

#include <memory>
#include <utility>

#if defined(_WIN32)
#include <process.h>
#include <cstdint>
#else
#include <pthread.h>
#endif

namespace cavcore
{

namespace thread_detail
{

constexpr unsigned StackSize = 8u << 20;

void Run(void* Param)
{
	const std::unique_ptr<std::function<void()>> Work(static_cast<std::function<void()>*>(Param));
#if defined(__APPLE__)
	pthread_setname_np("CavRuntime");
#endif
	(*Work)();
}

#if defined(_WIN32)
void __cdecl Enter(void* Param)
{
	Run(Param);
}
#else
void* Enter(void* Param)
{
	Run(Param);
	return nullptr;
}
#endif

} // namespace thread_detail

bool StartThread(std::function<void()> Work)
{
	auto Param = std::make_unique<std::function<void()>>(std::move(Work));
#if defined(_WIN32)
	if (_beginthread(&thread_detail::Enter, thread_detail::StackSize, Param.get()) == static_cast<std::uintptr_t>(-1))
	{
		return false;
	}
#else
	pthread_attr_t Attributes;
	if (pthread_attr_init(&Attributes) != 0)
	{
		return false;
	}
	pthread_attr_setstacksize(&Attributes, thread_detail::StackSize);
	pthread_attr_setdetachstate(&Attributes, PTHREAD_CREATE_DETACHED);
	pthread_t Thread;
	const int Failed = pthread_create(&Thread, &Attributes, &thread_detail::Enter, Param.get());
	pthread_attr_destroy(&Attributes);
	if (Failed != 0)
	{
		return false;
	}
#endif
	(void)Param.release();
	return true;
}

} // namespace cavcore
