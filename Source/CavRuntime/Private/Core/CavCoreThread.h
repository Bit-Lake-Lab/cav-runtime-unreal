// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include <functional>

namespace cavcore
{

/** Runs Work on a detached thread with a stack as large as a main thread's: the system's default
 *  for other threads is 512 KB on macOS and iOS. False when the system refuses a thread. */
bool StartThread(std::function<void()> Work);

} // namespace cavcore
