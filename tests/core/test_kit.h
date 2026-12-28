// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CavCoreRuntime.h"

#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <thread>

inline int GFailures = 0;
inline int GExpectations = 0;

#define EXPECT(Condition) \
	do \
	{ \
		++GExpectations; \
		if (!(Condition)) \
		{ \
			++GFailures; \
			std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #Condition); \
		} \
	} while (false)

inline int Report(const char* Name)
{
	std::printf("%s: %d expectations, %d failures\n", Name, GExpectations, GFailures);
	return GFailures == 0 ? 0 : 1;
}

inline void SleepMs(int Ms)
{
	std::this_thread::sleep_for(std::chrono::milliseconds(Ms));
}

inline double NowMs()
{
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

/** Pumps, as a game does each frame, until Done says so. */
inline bool PumpUntil(cavcore::Client& C, const std::function<bool()>& Done, int TimeoutMs = 600000)
{
	const double End = NowMs() + TimeoutMs;
	while (!Done())
	{
		if (NowMs() > End)
		{
			return false;
		}
		C.Pump();
		SleepMs(2);
	}
	return true;
}

/** Makes a call and waits for its end. */
inline cavcore::Reply CallAndWait(cavcore::Client& C, cavcore::Op Operation, const std::string& A = "", const std::string& B = "{}")
{
	cavcore::Reply Out;
	bool bDone = false;
	cavcore::Request Q;
	Q.Operation = Operation;
	Q.A = A;
	Q.B = B;
	cavcore::Handlers H;
	H.OnDone = [&](const cavcore::Reply& R)
	{
		Out = R;
		bDone = true;
	};
	C.Start(Q, H);
	if (!PumpUntil(C, [&]() { return bDone; }))
	{
		Out.Failure = cavcore::Error{"TEST-TIMEOUT", "no answer"};
	}
	return Out;
}
