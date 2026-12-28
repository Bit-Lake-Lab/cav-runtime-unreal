// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavRuntimeTypes.h"

const FCavAnswer* FCavDecideResponse::Find(const FString& Id) const
{
	return Answers.FindByPredicate([&Id](const FCavAnswer& Answer) { return Answer.Id == Id; });
}
