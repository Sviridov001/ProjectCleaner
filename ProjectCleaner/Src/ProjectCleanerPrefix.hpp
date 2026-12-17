#pragma once

#include "UniString.hpp"
#include "HashSet.hpp"

namespace PC {

enum class PrefixAction { Report, Add, Remove };

class PrefixPlan {
	GS::HashSet<GS::UniString> takenNames;
	const GS::UniString prefix = "_null_";

	static GS::UniString NameKey (const GS::UniString& name)
	{
		GS::UniString key = name.ToLowerCase ();
		key.Trim ();
		return key;
	}

public:
	USize addCount = 0;
	USize removeCount = 0;
	USize usedMarked = 0;
	USize skipped = 0;

	// Reserve every original name, even for the system layer and used items.
	// Return true only for items eligible for prefix removal.
	bool Record (const GS::UniString& name, bool unused, bool editable = true)
	{
		takenNames.Add (NameKey (name));
		if (!editable)
			return false;
		if (name.BeginsWith (prefix)) {
			++removeCount;
			if (!unused)
				++usedMarked;
			return true;
		}
		if (unused)
			++addCount;
		return false;
	}

	PrefixAction ActionForButton (short button) const
	{
		// DGAlert reserves button 2 for cancellation (report only).
		if (button == 1 && addCount > 0)
			return PrefixAction::Add;
		if (removeCount > 0 && button == (addCount > 0 ? 3 : 1))
			return PrefixAction::Remove;
		return PrefixAction::Report;
	}

	bool MakeName (PrefixAction action, const GS::UniString& oldName, USize capacity, GS::UniString& newName)
	{
		if (action == PrefixAction::Add && !oldName.BeginsWith (prefix)) {
			newName = prefix + oldName;
		} else if (action == PrefixAction::Remove && oldName.BeginsWith (prefix)) {
			newName = oldName;
			newName.Delete (0, prefix.GetLength ());
		} else {
			return false;
		}

		const GS::UniString key = NameKey (newName);
		if (key.IsEmpty () || newName.GetLength () >= capacity || takenNames.Contains (key)) {
			++skipped;
			return false;
		}
		takenNames.Add (key);
		return true;
	}
};

} // namespace PC
