#include "DuplicatePlan.hpp"
#include <iostream>
#include <limits>
#include <cstdlib>

using namespace PC::Duplicates;
#define CHECK(b) do { if (!(b)) { std::cerr << "Failed on line " << __LINE__ << ": " #b << '\n'; std::exit (1); } } while (false)

template <class T> struct Handle {
	T** h;
	explicit Handle (size_t n) :
		h (reinterpret_cast<T**> (BMAllocateHandle (static_cast<GSSize> (sizeof (T) * n), ALLOCATE_CLEAR, 0))) { CHECK (h); }
	~Handle () { BMKillHandle (reinterpret_cast<GSHandle*> (&h)); }
	T& operator[] (size_t i) { return (*h)[i]; }
};

API_Guid Id (UInt32 id) { API_Guid g = {}; g.time_low = id; return g; }

int main ()
{
	API_Element e = {};
	API_ElementMemo m = {};
	auto key = [&] (bool across = false) { return Signature ().Build (e, m, across, true); };
	e.header.type = API_LineID;
	e.header.layer = PC_AttrIndex (1);
	e.line.begC = { 0, 3 };
	e.line.endC = { 3, 5 };
	const auto line = key ();
	CHECK (!line.empty ());
	e.header.guid = Id (11);
	e.header.modiStamp = 1900;
	e.line.begC.x = -0.0;
	CHECK (key () == line);
	std::swap (e.line.begC, e.line.endC);
	CHECK (key () == line);
	CHECK (Signature ().Build (e, m, false, false) != line);
	e.line.arrowData.begArrow = true;
	const auto arrow = key ();
	std::swap (e.line.begC, e.line.endC);
	CHECK (key () != arrow);
	e.line.arrowData.begArrow = false;
	e.line.arrowData.endArrow = true;
	CHECK (key () == arrow);
	e.line.arrowData.endArrow = false;
	e.line.begC.x = .0000001;
	CHECK (key () != line);
	e.line.begC.x = 0;
	e.line.linePen.penIndex = 5;
	CHECK (key () != line);
	e.line.linePen.penIndex = 0;
	auto acrossKey = key (true);
	e.header.layer = PC_AttrIndex (12);
	CHECK (key () != line && key (true) == acrossKey);
	e.header.floorInd = 2;
	CHECK (key (true) != acrossKey);
	e.header.floorInd = 0;
	e.header.renovationFilterGuid = Id (2);
	CHECK (key (true) != acrossKey);
	e.line.begC.y = std::numeric_limits<double>::quiet_NaN ();
	CHECK (key ().empty ());

	e = {};
	e.header.type = API_TextID;
	CHECK (key ().empty ());
#if defined (ServerMainVers_2800)
	GS::UniString chars;
	auto setText = [&] (char digit) { chars = GS::UniString::Printf ("X%c", digit); m.textContent = &chars; };
#else
	Handle<char> chars (6);
	auto setText = [&] (char digit) { chars[0] = 'X'; chars[2] = digit; m.textContent = chars.h; };
#endif
	setText ('1');
	const auto original = key ();
	CHECK (!original.empty ());
	setText ('2');
	CHECK (key () != original);
	setText ('1');
	e.text.loc.x = 2;
	CHECK (key () != original);
	e.text.loc.x = 0;
	e.text.multiStyle = true;
	CHECK (key ().empty ());
	Handle<API_ParagraphType> paragraphs (1);
	paragraphs[0].run = reinterpret_cast<API_RunType*> (BMpAllClear (sizeof (API_RunType)));
	CHECK (paragraphs[0].run);
	m.paragraphs = paragraphs.h;
	const auto formatted = key ();
	paragraphs[0].run[0].font = 2;
	CHECK (!formatted.empty () && key () != formatted);
	BMKillPtr (reinterpret_cast<GSPtr*> (&paragraphs[0].run));

	e = {};
	m = {};
	setText ('1');
	e.header.type = API_LabelID;
	e.label.labelClass = APILblClass_Text;
	e.label.parent = Id (1);
	auto label = key ();
	e.label.parent = Id (2);
	CHECK (!label.empty () && key () != label);
	e.label.parent = Id (1);
	e.label.midC.y = 5;
	CHECK (key () != label);
	e.label.labelClass = APILblClass_Symbol;
	e.label.u.symbol.libInd = 1;
	Handle<API_AddParType> params (1);
	m.params = params.h;
	params[0].typeID = APIParT_RealNum;
	label = key ();
	params[0].value.real = 2;
	CHECK (!label.empty () && key () != label);
	params[0].typeID = APIParT_Dictionary;
	CHECK (key ().empty ());

	e = {};
	m = {};
	e.header.type = API_DimensionID;
	e.dimension.nDimElem = 2;
	CHECK (key ().empty ());
	Handle<API_DimElem> dims (2);
	m.dimElems = dims.h;
	dims[1].base.base.guid = Id (1);
	auto dimension = key ();
	CHECK (!dimension.empty ());
	dims[1].base.base.guid = Id (2);
	CHECK (key () != dimension);
	dims[1].base.base.guid = Id (1);
	dims[1].base.base.inIndex = 5;
	CHECK (key () != dimension);
	dims[1].base.base.inIndex = 0;
	GS::UniString value1 ("1000"), value2 ("1000"), changed ("1001");
	dims[1].note.contentUStr = &value1;
	dimension = key ();
	dims[1].note.contentUStr = &value2;
	CHECK (key () == dimension);
	dims[1].note.contentUStr = &changed;
	CHECK (key () != dimension);
	e.dimension.nDimElem = 3;
	CHECK (key ().empty ());

	e = {};
	m = {};
	Handle<API_Coord> coords (4);
	Handle<Int32> ends (2);
	Handle<API_PolyArc> arcs (1);
	m.coords = coords.h; m.pends = ends.h; m.parcs = arcs.h;
	ends[1] = 3;
	coords[1] = { 1, 2 }; coords[2] = { 7, 2 }; coords[3] = { 3, 4 };
	e.header.type = API_PolyLineID;
	e.polyLine.poly.nCoords = 3;
	e.polyLine.poly.nSubPolys = 1;
	e.polyLine.poly.nArcs = 1;
	arcs[0].begIndex = 1; arcs[0].endIndex = 2; arcs[0].arcAngle = .45;
	auto poly = key ();
	CHECK (!poly.empty ());
	arcs[0].arcAngle = .47;
	CHECK (key () != poly);
	ends[1] = 2;
	CHECK (key ().empty ());
	ends[1] = 3;
	e.header.type = API_HatchID;
	e.hatch.poly.nCoords = 3; e.hatch.poly.nSubPolys = 1; e.hatch.poly.nArcs = 1;
	auto hatch = key ();
	e.hatch.fillBGPen = 20;
	CHECK (!hatch.empty () && key () != hatch);

	e = {}; m = {};
	e.header.type = API_SplineID;
	m.coords = coords.h;
	Handle<API_SplineDir> dirs (4);
	m.bezierDirs = dirs.h;
	const auto spline = key ();
	dirs[0].dirAng = .2;
	CHECK (!spline.empty () && key () != spline);
	for (auto type : { API_RadialDimensionID, API_LevelDimensionID, API_AngleDimensionID,
					   API_ArcID, API_CircleID, API_HotspotID }) {
		e = {}; e.header.type = type;
		CHECK (!key ().empty ());
	}
	e.header.type = API_WallID;
	CHECK (key ().empty ());

	Match group = {};
	group.items = { {Id (1), 1, true, false, 1}, {Id (2), 3, false, false, 2}, {Id (3), 4, false, false, 3} };
	ChooseKeeper (group, {{ Id (3), LabelLink | DimensionLink }});
	CHECK (group.items[0].id == Id (3) && group.items[0].blocks == (LabelLink | DimensionLink));
	CHECK (!group.items[1].hidden && group.items[2].hidden);
	CHECK (CanHighlight (group.items[0]) && !CanHighlight (group.items[2]));
	Item copy = group.items[1], keep = group.items[0];
	CHECK (!RemovalBlocks (copy, keep, false, true));
	CHECK (RemovalBlocks (copy, keep, true, false) == UncheckedLinks);
	copy.groupId = Id (51);
	CHECK (RemovalBlocks (copy, keep, false, true) == InGroup);
	CHECK (RemovalBlocks (copy, keep, true, true) == OtherGroup);
	keep.groupId = Id (52);
	CHECK (RemovalBlocks (copy, keep, true, true) == OtherGroup);
	keep.groupId = copy.groupId;
	CHECK (!RemovalBlocks (copy, keep, true, true));
	CHECK (!SameItem (group.items[1], copy));
	for (const UInt32 flag : { LayerLock, Xref, ElementLock, Module, OwnedText, ReadOnly, LabelLink, DimensionLink }) {
		copy.blocks = flag;
		CHECK (CanHighlight (copy));
		CHECK (RemovalBlocks (copy, keep, true, true) == flag);
		CHECK (RemovalBlocks (copy, keep, false, true) == (InGroup | flag));
	}
	Item stale = group.items[1];
	++stale.stamp;
	CHECK (!SameItem (stale, group.items[1]));
	const std::set<API_Guid> before = { Id (1), Id (2), Id (3), Id (4) };
	const std::set<API_Guid> requested = { Id (1), Id (2) };
	CHECK (ExpectedRemoval (before, {Id (3), Id (4)}, requested));
	CHECK (!ExpectedRemoval (before, {Id (3)}, requested));
	CHECK (!ExpectedRemoval (before, {Id (2), Id (3), Id (4)}, requested));
	CHECK (!ExpectedRemoval (before, {Id (3), Id (5)}, requested));
	return 0;
}
