#include "ProjectCleanerPrefix.hpp"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::printf ("Failure at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int main ()
{
	using PC::PrefixAction;
	using PC::PrefixPlan;
	GS::UniString name;
	const GS::UniString original ("А3 • Разрезы_null_1", CC_UTF8);
	PrefixPlan add;
	CHECK (!add.Record ("ARCHICAD", false, false));
	CHECK (!add.Record (original, true));
	CHECK (!add.Record ("Used", false));
	CHECK (add.addCount == 1 && add.removeCount == 0);
	CHECK (add.ActionForButton (1) == PrefixAction::Add);
	CHECK (add.ActionForButton (2) == PrefixAction::Report);
	CHECK (add.MakeName (PrefixAction::Add, original, 256, name));
	CHECK (name == GS::UniString ("_null_") + original);
	CHECK (!add.MakeName (PrefixAction::Add, name, 256, name));

	// A previously unused item is now in use. Removal must still be offered.
	PrefixPlan restore;
	CHECK (restore.Record (name, false));
	CHECK (restore.addCount == 0 && restore.removeCount == 1 && restore.usedMarked == 1);
	CHECK (restore.ActionForButton (1) == PrefixAction::Remove);
	CHECK (restore.ActionForButton (2) == PrefixAction::Report);
	GS::UniString restored;
	CHECK (restore.MakeName (PrefixAction::Remove, name, 256, restored));
	CHECK (restored == original);
	CHECK (!restore.MakeName (PrefixAction::Remove, restored, 256, name));

	PrefixPlan mixed;
	CHECK (!mixed.Record ("A", true));
	CHECK (mixed.Record ("_null_B", true));
	CHECK (mixed.Record ("_null_a", false));
	CHECK (!mixed.Record ("_null_System", false, false));
	CHECK (mixed.addCount == 1 && mixed.removeCount == 2 && mixed.usedMarked == 1);
	CHECK (mixed.ActionForButton (0) == PrefixAction::Report);
	CHECK (mixed.ActionForButton (1) == PrefixAction::Add);
	CHECK (mixed.ActionForButton (2) == PrefixAction::Report);
	CHECK (mixed.ActionForButton (3) == PrefixAction::Remove);
	CHECK (!mixed.MakeName (PrefixAction::Report, "_null_B", 256, name));
	CHECK (!mixed.MakeName (PrefixAction::Remove, "_null_a", 256, name));
	CHECK (!mixed.MakeName (PrefixAction::Add, "A", 256, name));
	CHECK (!mixed.MakeName (PrefixAction::Remove, "_null_", 256, name));
	CHECK (!mixed.MakeName (PrefixAction::Remove, "_null_  ", 256, name));
	CHECK (!mixed.MakeName (PrefixAction::Add, "Long", 10, name));
	CHECK (mixed.skipped == 5);
	CHECK (mixed.MakeName (PrefixAction::Add, "Long", 11, name));
	CHECK (mixed.MakeName (PrefixAction::Remove, "_null__null_X", 256, name));
	CHECK (name == "_null_X");
	CHECK (!mixed.MakeName (PrefixAction::Remove, "_NULL_X", 256, name));
	return 0;
}
