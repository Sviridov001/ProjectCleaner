#pragma once
#include "DuplicateSignature.hpp"
#include <map>
#include <set>
#include <tuple>

namespace PC { namespace Duplicates {

enum Block : UInt32 {
	LayerLock = 1, Xref = 2, ElementLock = 4, Module = 8, OwnedText = 16,
	ReadOnly = 32, LabelLink = 64, DimensionLink = 128, InGroup = 256,
	OtherGroup = 512, UncheckedLinks = 1024
};

struct Item {
	API_Guid id;
	Int32 layer;
	bool hidden;
	UInt32 blocks;
	UInt64 stamp;
	API_Guid groupId = {};
};

inline UInt32 RemovalBlocks (const Item& copy, const Item& keep, bool allowGrouped, bool safe)
{
	UInt32 result = copy.blocks;
	if (!safe) result |= UncheckedLinks;
	if (copy.groupId != APINULLGuid) {
		if (!allowGrouped) result |= InGroup;
		else if (copy.groupId != keep.groupId) result |= OtherGroup;
	}
	return result;
}

inline bool CanHighlight (const Item& copy)
{
	return !copy.hidden;
}

struct Match {
	std::string key;
	std::vector<Item> items;
	API_ElemTypeID type;
	API_Coord location;
};

inline void ChooseKeeper (Match& group, const std::map<API_Guid, UInt32>& referenced)
{
	for (auto& item : group.items) {
		const auto link = referenced.find (item.id);
		if (link != referenced.end ()) item.blocks |= link->second;
	}

	// Prefer a visible survivor. Within the same visibility keep the instance
	// that cannot be removed, then use a stable, reproducible layer / GUID order.
	std::sort (group.items.begin (), group.items.end (), [] (const Item& a, const Item& b) {
		return std::make_tuple (a.hidden, !a.blocks, a.groupId == APINULLGuid, a.layer, a.id) <
			   std::make_tuple (b.hidden, !b.blocks, b.groupId == APINULLGuid, b.layer, b.id);
	});
}

inline bool SameItem (const Item& a, const Item& b)
{
	return a.id == b.id && a.stamp == b.stamp && a.layer == b.layer &&
		   a.hidden == b.hidden && a.blocks == b.blocks && a.groupId == b.groupId;
}

inline bool ExpectedRemoval (std::set<API_Guid> before, const std::set<API_Guid>& after,
							 const std::set<API_Guid>& requested)
{
	for (const auto& id : requested)
		if (before.erase (id) != 1) return false;
	return before == after;
}
} }
