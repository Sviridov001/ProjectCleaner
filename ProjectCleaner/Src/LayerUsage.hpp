#pragma once

#include <unordered_map>

namespace PC {

enum class LayerSource : unsigned { Plan = 1, Layout = 2, OtherView = 4, Tool = 8 };

class LayerUsage {
	// Indices can have gaps. A layer may have more than one reason to be kept.
	std::unordered_map<int, unsigned> sources;

public:
	void Mark (int index, LayerSource source)
	{
		if (index > 0) sources[index] |= static_cast<unsigned> (source);
	}

	static bool CanRename (int index, bool xref)
	{
		return index > 1 && !xref;
	}

	bool IsUnused (int index, bool xref) const
	{
		return CanRename (index, xref) && sources.count (index) == 0;
	}

	unsigned Count (LayerSource source) const
	{
		unsigned count = 0;
		for (const auto& entry : sources)
			if ((entry.second & static_cast<unsigned> (source)) != 0) ++count;
		return count;
	}
};

} // namespace PC
