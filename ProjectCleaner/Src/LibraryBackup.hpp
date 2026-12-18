#pragma once

#include "Array.hpp"
#include "File.hpp"
#include "FileSystem.hpp"
#include <cstring>
#include <ctime>
#include <vector>

namespace PC {
namespace LibraryBackup {

enum class Action { Cancel, Backup, Delete };

inline Action FromButton (short choice)
{
	// DGAlert uses button 2 for Escape. Do not assign any destructive action to it.
	if (choice == 1) return Action::Backup;
	if (choice == 3) return Action::Delete;
	return Action::Cancel;
}

struct Result {
	IO::Location folder;
	UIndex failedIndex = MaxUIndex;
};

inline bool NewFolder (const IO::Location& parent, IO::Location& folder)
{
	std::time_t now = std::time (nullptr);
	std::tm local = {};
	if (localtime_s (&local, &now) != 0) return false;
	char stamp[64] = {};
	if (!std::strftime (stamp, sizeof stamp, "ProjectCleaner_%Y-%m-%d_%H-%M-%S", &local)) return false;
	for (unsigned i = 0; i < 1000; ++i) {
		const auto name = i == 0 ? GS::UniString (stamp) : GS::UniString::Printf ("%s_%u", stamp, i);
		const IO::Location candidate (parent, IO::Name (name));
		if (candidate.GetStatus () != NoError || !parent.IsAncestorOf (candidate)) return false;
		const auto err = IO::fileSystem.CreateFolder (candidate);
		if (err == IO::FileSystem::TargetExists) continue;
		if (err != NoError) return false;
		folder = candidate;
		return true;
	}
	return false;
}

inline bool Destination (const IO::Location& embedded, const IO::Location& source,
						 const IO::Location& folder, IO::Location& target)
{
	// Use actual location components, never a library part's display name.
	if (!embedded.IsAncestorOf (source) || source.GetLocalLength () <= embedded.GetLocalLength ()) return false;
	target = folder;
	for (UIndex i = embedded.GetLocalLength (); i < source.GetLocalLength (); ++i) {
		IO::Name segment;
		if (source.GetLocalName (i, &segment) != NoError || segment.IsEmpty () || !segment.IsLegal () ||
			segment == "." || segment == "..") return false;
		const auto& text = segment.ToString ();
		if (text.Contains ("/") || text.Contains ("\\") || text.Contains (":") ||
			text.EndsWith (".") || text.EndsWith (" ")) return false;
		if (target.AppendToLocal (segment) != NoError || !folder.IsAncestorOf (target)) return false;
		if (i + 1 == source.GetLocalLength ()) break;
		const auto err = IO::fileSystem.CreateFolder (target);
		if (err != NoError && err != IO::FileSystem::TargetExists) return false;
		IO::FileSystem::EntryType type;
		if (IO::fileSystem.GetType (target, &type) != NoError || type != IO::FileSystem::Folder) return false;
	}
	return true;
}

// Use Archicad's IO channels so the embedded library can be a virtual file system.
inline bool Transfer (const IO::Location& source, const IO::Location& target, bool verify)
{
	IO::File input (source);
	UInt64 remaining = 0;
	if (input.GetStatus () != NoError || input.Open (IO::File::ReadMode) != NoError ||
		input.GetDataLength (&remaining) != NoError || remaining == 0) return false;
	if (!verify && IO::fileSystem.CreateFile (target) != NoError) return false;
	IO::File output (target);
	if (output.GetStatus () != NoError || output.Open (verify ? IO::File::ReadMode : IO::File::WriteMode) != NoError)
		return false;
	UInt64 length = 0;
	if (verify && (output.GetDataLength (&length) != NoError || length != remaining)) return false;
	constexpr USize chunk = 65536;
	std::vector<char> data (chunk), copy (verify ? chunk : 0);
	while (remaining > 0) {
		const USize n = remaining < chunk ? static_cast<USize> (remaining) : chunk;
		USize done = 0;
		if (input.ReadBin (data.data (), n, &done) != NoError || done != n) return false;
		done = 0;
		if (verify) {
			if (output.ReadBin (copy.data (), n, &done) != NoError || done != n ||
				std::memcmp (data.data (), copy.data (), n) != 0) return false;
		} else if (output.WriteBin (data.data (), n, &done) != NoError || done != n) {
			return false;
		}
		remaining -= n;
	}
	if (!verify && output.Flush () != NoError) return false;
	return output.Close () == NoError && input.Close () == NoError;
}

inline bool Create (const IO::Location& embedded, const IO::Location& parent,
					const GS::Array<IO::Location>& sources, Result& result)
{
	result = Result {};
	if (sources.IsEmpty () || embedded.IsEmpty () || parent.IsEmpty () || parent == embedded ||
		embedded.IsAncestorOf (parent) || !NewFolder (parent, result.folder)) return false;
	GS::Array<IO::Location> targets;
	for (UIndex i = 0; i < sources.GetSize (); ++i) {
		result.failedIndex = i;
		IO::Location target;
		if (!Destination (embedded, sources[i], result.folder, target) ||
			!Transfer (sources[i], target, false)) return false;
		targets.Push (target);
	}
	// Reopen every copy after the whole batch was written. Fail closed on any mismatch.
	for (UIndex i = 0; i < sources.GetSize (); ++i) {
		result.failedIndex = i;
		if (!Transfer (sources[i], targets[i], true)) return false;
	}
	result.failedIndex = MaxUIndex;
	return true;
}

} // namespace LibraryBackup
} // namespace PC
