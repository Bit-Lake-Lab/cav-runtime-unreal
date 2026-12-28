// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CavCoreApi.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>

namespace cavcore
{

/** The file operations a bundle needs, so that the engine reads the game's files its own way
 *  (from a .pak file, from an Android OBB...). Paths in the bundle are relative to it, with '/'. */
struct BundleFiles
{
	/** Reads a small text file of the bundle. */
	std::function<bool(const std::string& Relative, std::string& Out)> ReadSource;
	/** Copies a file of the bundle to an absolute path, making its folders. */
	std::function<bool(const std::string& Relative, const std::string& Target)> Copy;
	std::function<bool(const std::string& Path, std::string& Out)> ReadTarget;
	std::function<bool(const std::string& Path, const std::string& Text)> WriteTarget;
	/** A file's size, or -1. */
	std::function<std::int64_t(const std::string& Path)> TargetSize;
	/** Deletes a folder and all in it; nothing happens when it is not there. */
	std::function<bool(const std::string& Path)> DeleteFolder;
};

/**
 * Puts the models a game ships with (scripts/bundle-model.py) where the runtime can open them:
 * it writes to the folder it reads models from, which a game's own folder does not allow. They
 * are copied to Root once for each version of the bundle, and the version before is deleted.
 *
 * On success OutSource is the runtime's source and OutAliases maps each model's catalog id to
 * the reference it has in the bundle.
 */
bool InstallBundle(const BundleFiles& Files, const std::string& Root, std::string& OutSource,
	std::map<std::string, std::string>& OutAliases, Error& OutError);

} // namespace cavcore
