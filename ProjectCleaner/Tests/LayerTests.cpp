#include "LayerUsage.hpp"
#include "ProjectCleanerPrefix.hpp"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::printf ("Failure at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int main ()
{
	using namespace PC;
	LayerUsage usage;
	usage.Mark (-1, LayerSource::Plan);
	usage.Mark (0, LayerSource::Tool);
	usage.Mark (4, LayerSource::Plan);
	usage.Mark (7, LayerSource::Tool);
	usage.Mark (7, LayerSource::Tool);
	usage.Mark (11, LayerSource::Layout);
	usage.Mark (12, LayerSource::OtherView);
	usage.Mark (50001, LayerSource::Layout);
	usage.Mark (50001, LayerSource::OtherView);
	CHECK (usage.Count (LayerSource::Tool) == 1);
	CHECK (usage.Count (LayerSource::Layout) == 2);
	CHECK (usage.Count (LayerSource::OtherView) == 2);
	CHECK (usage.Count (LayerSource::Plan) == 1);
	for (int index : { -1, 0, 1, 4, 7, 11, 12, 50001 })
		CHECK (!usage.IsUnused (index, false));
	CHECK (usage.IsUnused (8, false));
	CHECK (!usage.IsUnused (13, true));
	CHECK (usage.IsUnused (13, false));

	// Previously marked defaults and drawings may be restored, never marked again.
	PrefixPlan plan;
	auto add = [&] (int index, const char* name, bool xref = false) {
		return plan.Record (name, usage.IsUnused (index, xref), LayerUsage::CanRename (index, xref));
	};
	CHECK (!add (1, "_null_System"));
	CHECK (!add (2, "_null_Xref", true));
	CHECK (add (7, "_null_Default"));
	CHECK (add (11, "_null_Drawing"));
	CHECK (!add (8, "NoElementOrTool"));
	CHECK (!add (12, "Section"));
	CHECK (!add (13, "Empty"));
	CHECK (plan.addCount == 2 && plan.removeCount == 2 && plan.usedMarked == 2);
	GS::UniString name;
	CHECK (plan.MakeName (PrefixAction::Remove, "_null_Drawing", 256, name));
	CHECK (name == "Drawing");
	return 0;
}
