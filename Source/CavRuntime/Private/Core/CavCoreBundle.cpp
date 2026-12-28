// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavCoreBundle.h"

#include "CavCoreJson.h"

namespace cavcore
{

namespace bundle_detail
{

/** Whether a name from the manifest stays inside the folder it is joined to. */
bool IsInside(const std::string& Relative)
{
	return !Relative.empty() && Relative[0] != '/' && Relative.find("..") == std::string::npos
		&& Relative.find(':') == std::string::npos && Relative.find('\\') == std::string::npos;
}

} // namespace bundle_detail

bool InstallBundle(const BundleFiles& Files, const std::string& Root, std::string& OutSource,
	std::map<std::string, std::string>& OutAliases, Error& OutError)
{
	std::string Text;
	Json Manifest;
	std::string Why;
	if (!Files.ReadSource("bundle.json", Text) || !Json::Parse(Text, Manifest, Why))
	{
		OutError = Error{"CAV-E-BUNDLE", "the bundled models have no bundle.json that can be read"};
		return false;
	}
	const std::string& Id = Manifest["id"].AsString();
	if (Manifest["format"].AsInt() != 1 || !bundle_detail::IsInside(Id) || Id.find('/') != std::string::npos)
	{
		OutError = Error{"CAV-E-BUNDLE", "bundle.json is not of a kind this plugin reads"};
		return false;
	}
	const std::string Current = Root + "/current";
	const std::string Folder = Root + "/" + Id;
	std::string Installed;
	Files.ReadTarget(Current, Installed);
	const std::string& FirstFile = Manifest["files"].At(0)["path"].AsString();
	if (Installed != Id || Files.TargetSize(Folder + "/" + FirstFile) < 0)
	{
		// Another version, one that was deleted, or a copy cut half way (current is written last).
		for (const Json& File : Manifest["files"].GetItems())
		{
			const std::string& Path = File["path"].AsString();
			if (!bundle_detail::IsInside(Path))
			{
				OutError = Error{"CAV-E-BUNDLE", "bundle.json names a file outside the bundle"};
				return false;
			}
			const std::string Target = Folder + "/" + Path;
			const std::int64_t Bytes = File["bytes"].AsInt(-1);
			if (!Files.Copy(Path, Target) || Files.TargetSize(Target) != Bytes)
			{
				OutError = Error{"CAV-E-BUNDLE", "the bundled file " + Path + " could not be copied to " + Target
						+ " (is there room for it?)"};
				return false;
			}
		}
		if (!Files.WriteTarget(Current, Id))
		{
			OutError = Error{"CAV-E-BUNDLE", "could not write " + Current};
			return false;
		}
		if (!Installed.empty() && Installed != Id && bundle_detail::IsInside(Installed) && Installed.find('/') == std::string::npos)
		{
			Files.DeleteFolder(Root + "/" + Installed);
		}
	}
	OutSource = Folder + "/" + Manifest["source"].AsString();
	for (const Json& M : Manifest["models"].GetItems())
	{
		OutAliases[M["id"].AsString()] = M["ref"].AsString();
	}
	return true;
}

} // namespace cavcore
