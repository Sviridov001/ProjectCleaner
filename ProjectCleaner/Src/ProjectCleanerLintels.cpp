#include "ProjectCleanerLintels.hpp"
#include "ProjectCleanerDimCommon.hpp"
#include "LintelMark.hpp"
#include "DG.h"

namespace {

enum TextId {
	Found = 0, Title, GroupName, PropertyName, NoDoors, NoProperty, WrongType, WrongWindow,
	Selected, NewValues, Replacements, Unchanged, NoGeometry, NotEditable, Confirm,
	WriteAll, CancelButton, OnlyEmpty, Written, Failed, Kept, NoChanges, WriteError, Examples,
	Shared, ClearValues, Chains, ChainDoors, OnlyEmptyNote, Cleared, BlockedPair, ChainList, UnsupportedWall,
	SupportLengths
};

GS::UniString Text (TextId id)
{
	return PC_GetResString (32550, id);
}

void Count (GS::UniString& message, TextId id, USize value)
{
	if (!message.IsEmpty ())
		message.Append ("\n");
	message.Append (Text (id));
	PC_AppendNumber (message, value);
}

void Show (const GS::UniString& message)
{
	PC_ShowInfoAlert (PC_FormatSafe (Text (Title) + "\n" + message));
}

GS::UniString Key (GS::UniString name)
{
	name.Trim ();
	name.SetToLowerCase ();
	return name;
}

TextId FindDefinition (API_Guid& result)
{
	GS::Array<API_PropertyGroup> groups;
	if (ACAPI_Property_GetPropertyGroups (groups) != NoError)
		return NoProperty;
	const GS::UniString wantedGroup = Key (Text (GroupName));
	const GS::UniString wantedProperty = Key (Text (PropertyName));
	for (const auto& group : groups) {
		if (Key (group.name) != wantedGroup)
			continue;
		GS::Array<API_PropertyDefinition> definitions;
		if (ACAPI_Property_GetPropertyDefinitions (group.guid, definitions) != NoError)
			return NoProperty;
		for (const auto& definition : definitions) {
			if (Key (definition.name) != wantedProperty)
				continue;
			if (definition.collectionType != API_PropertySingleCollectionType ||
				definition.valueType != API_PropertyStringValueType) {
				return WrongType;
			}
			result = definition.guid;
			return Found;
		}
	}
	return NoProperty;
}

struct Door {
	API_Guid guid;
	double center;
	double width;
};

struct WallDoors {
	API_Guid owner;
	PC_CurrentStoryContext story;
	GS::Array<Door> doors;
};

struct Change {
	API_Guid guid;
	GS::UniString previous;
	API_VariantStatus previousStatus;
	bool needed;
};

struct Assignment {
	GS::UniString mark;
	Change doors[2]; // First receives the mark, second receives UserUndefined.
	USize count = 0;
	USize replacements = 0;
};

struct Batch {
	GS::Array<Assignment> pending;
	USize selected = 0, replacements = 0, unchanged = 0, noGeometry = 0, notEditable = 0, unsupported = 0;
	USize fill = 0, clear = 0, shared = 0, blockedPairs = 0, chains = 0, chainDoors = 0;
	bool canFillOnly = false;
	GS::UniString chainList;
	GS::UniString supportLengths;
};

// Group selected doors by host and story. Other openings are obstacles, never write targets.
void CollectSelection (bool onPlan, GS::Array<WallDoors>& walls, Batch& batch)
{
	API_SelectionInfo info = {};
	GS::Array<API_Neig> selection;
	const GSErrCode err = ACAPI_Selection_Get (&info, &selection, false, false, API_InsidePartially);
	if (info.marquee.coords != nullptr)
		BMKillHandle (reinterpret_cast<GSHandle*> (&info.marquee.coords));
	if (err != NoError)
		return;

	const auto current = PC_GetCurrentStoryContext ();
	GS::HashSet<API_Guid> seen;
	GS::HashTable<API_Guid, GS::Array<UIndex>> byWall;
	for (const auto& neig : selection) {
		if (seen.Contains (neig.guid))
			continue;
		seen.Add (neig.guid);
		API_Element elem = {};
		elem.header.guid = neig.guid;
		if (ACAPI_Element_Get (&elem) != NoError || elem.header.type != API_DoorID)
			continue;
		++batch.selected;
		const auto& door = elem.door;
		if (door.owner == APINULLGuid || !std::isfinite (door.openingBase.width) ||
			door.openingBase.width <= 0.0 || !std::isfinite (door.objLoc)) {
			++batch.noGeometry;
			continue;
		}
		PC_CurrentStoryContext story = {};
		if (onPlan && current.hasContext && PC_IsOpeningOnCurrentStory (elem, current)) {
			story = current;
		} else {
			story.hasContext = true;
			story.actStory = elem.header.floorInd;
		}
		if (!byWall.ContainsKey (door.owner))
			byWall.Add (door.owner, GS::Array<UIndex> ());
		auto& indices = byWall[door.owner];
		UIndex index = walls.GetSize ();
		for (const auto i : indices) {
			if (walls[i].story.actStory == story.actStory) {
				index = i;
				break;
			}
		}
		if (index == walls.GetSize ()) {
			WallDoors group;
			group.owner = door.owner;
			group.story = story;
			walls.Push (group);
			indices.Push (index);
		}
		walls[index].doors.Push ({ neig.guid, door.objLoc, door.openingBase.width });
	}
}

GS::UniString DoorId (const API_Guid& guid)
{
	API_ElementMemo memo = {};
	GS::UniString id;
	if (ACAPI_Element_GetMemo (guid, &memo, APIMemoMask_ElemInfoString) == NoError && memo.elemInfoString != nullptr)
		id = *memo.elemInfoString;
	ACAPI_DisposeElemMemoHdls (&memo);
	return id.IsEmpty () ? APIGuidToString (guid) : id;
}

GS::UniString CurrentMark (const API_Property& property)
{
	return property.value.variantStatus == API_VariantStatusNormal
		? property.value.singleVariant.variant.uniStringValue : GS::UniString ();
}

void PrepareSpan (const PC::LintelSpan& span, double thickness, const GS::Array<API_Guid>& selectedDoors,
				  const API_Guid& definition, Batch& batch)
{
	if (span.IsChain ()) {
		++batch.chains;
		batch.chainDoors += static_cast<USize> (span.doors.size ());
		if (!batch.chainList.IsEmpty ())
			batch.chainList.Append ("\n");
		for (size_t i = 0; i < span.doors.size (); ++i) {
			if (i > 0) batch.chainList.Append (" / ");
			batch.chainList.Append (DoorId (selectedDoors[span.doors[i]]));
		}
		return;
	}

	Assignment item = {};
	item.count = static_cast<USize> (span.doors.size ());
	if (batch.selected == item.count) {
		auto mm = [] (double metres) { return std::round ((std::max) (0.0, metres) * 1e6) / 1000.0; };
		batch.supportLengths = GS::UniString::Printf ("%.9g / %.9g", mm (span.leftSupport), mm (span.rightSupport));
		batch.supportLengths.ReplaceAll (".", ",");
	}
	const auto utf8 = PC::LintelMark (thickness, span.width, span.shortSides);
	item.mark = GS::UniString (utf8.c_str (), CC_UTF8);
	USize needed = 0;
	for (UIndex i = 0; i < item.count; ++i) {
		auto& change = item.doors[i];
		change.guid = selectedDoors[span.doors[i]];
		API_Property property;
		if (!ACAPI_Element_IsPropertyDefinitionAvailable (change.guid, definition) ||
			ACAPI_Element_GetPropertyValue (change.guid, definition, property) != NoError ||
			property.status != API_Property_HasValue) {
			++batch.notEditable;
			if (item.count == 2) ++batch.blockedPairs;
			return;
		}
		change.previousStatus = property.value.variantStatus;
		change.previous = CurrentMark (property);
		change.needed = i == 0 ? change.previous != item.mark : change.previousStatus != API_VariantStatusUserUndefined;
		if (!change.needed)
			continue;
		if (!ACAPI_Element_IsPropertyDefinitionValueEditable (change.guid, definition)) {
			++batch.notEditable;
			if (item.count == 2) ++batch.blockedPairs;
			return;
		}
		++needed;
		if (!change.previous.IsEmpty ())
			++item.replacements;
	}

	batch.unchanged += item.count - needed;
	if (needed == 0)
		return;
	if (item.count == 2) {
		++batch.shared;
		if (item.doors[1].needed) ++batch.clear;
	}
	if (item.doors[0].needed && item.doors[0].previous.IsEmpty ()) ++batch.fill;
	if (item.replacements == 0) batch.canFillOnly = true;
	batch.replacements += item.replacements;
	batch.pending.Push (item);
}

int WallMaterial (const API_WallType& wall)
{
	return wall.modelElemStructureType == API_BasicStructure ? PC_AttrToInt (wall.buildingMaterial) : 0;
}

struct AdjacentWall {
	API_Guid guid;
	API_Coord corners[4];
	API_Coord refBeg, refEnd;
	double ux, uy, bottom, top;
	int material;
	short story;

	bool Read (const API_Guid& wallGuid)
	{
		API_Element wall = {};
		wall.header.guid = wallGuid;
		if (ACAPI_Element_Get (&wall) != NoError || wall.header.type != API_WallID ||
			WallMaterial (wall.wall) <= 0 || !PC_BuildStraightWallQuad (wall, corners, ux, uy) ||
			std::fabs (wall.wall.thickness - wall.wall.thickness1) > 1e-6) return false;
		guid = wallGuid;
		material = WallMaterial (wall.wall);
		refBeg = wall.wall.begC;
		refEnd = wall.wall.endC;
		story = wall.header.floorInd;
		bottom = wall.wall.bottomOffset;
		top = bottom + wall.wall.height;
		return true;
	}

	bool CoversHeight (const PC_HostWallFrame& host) const
	{
		const auto& wall = host.wall.wall;
		return story == host.wall.header.floorInd && bottom <= wall.bottomOffset + 1e-6 &&
			top >= wall.bottomOffset + wall.height - 1e-6;
	}

	bool Parallel (const PC_HostWallFrame& host) const
	{
		return std::fabs (ux * host.uy - uy * host.ux) <= 1e-6;
	}

	void IncludeContinuation (const PC_HostWallFrame& host, const PC_CurrentStoryContext& context,
							  const PC::LintelWallEnds& joint, PC::LintelWallEnds& ends,
							  GS::HashSet<API_Guid>& checked) const
	{
		if (guid == host.wall.header.guid || !Parallel (host) || !CoversHeight (host)) return;
		const double mid = (host.nMin + host.nMax) * 0.5;
		const double sBeg = host.ToLocal (refBeg).s;
		const double sEnd = host.ToLocal (refEnd).s;
		const bool nearBeg = std::fabs (sBeg - host.L * 0.5) < std::fabs (sEnd - host.L * 0.5);
		PC::LintelContinuation support;
		if (!support.Init (joint, material, sBeg, sEnd,
						   host.ToLocal (corners[nearBeg ? 0 : 1]).n - mid,
						   host.ToLocal (corners[nearBeg ? 3 : 2]).n - mid,
						   (host.nMax - host.nMin) * 0.5)) return;
		// Read openings only after the wall passes the contact and width tests.
		if (checked.Contains (guid)) return;
		checked.Add (guid);
		API_Element other = {};
		other.header.guid = guid;
		PC_HostWallFrame frame = {};
		GS::Array<PC_WallOpeningInterval> openings;
		if (ACAPI_Element_Get (&other) != NoError || !frame.Init (other) ||
			!PC_CollectHostWallOpenings (frame, context, openings)) return;
		for (const auto& op : openings) support.ConsiderOpening (op.sMin, op.sMax);
		support.Apply (ends);
	}

	void IncludeTransverse (const PC_HostWallFrame& host, PC::LintelContact contact, PC::LintelWallEnds& ends) const
	{
		if (!ends.SameMaterial (material) || std::fabs (ux * host.ux + uy * host.uy) > 1e-6) return;
		if (contact == PC::LintelContact::Flush && !CoversHeight (host)) return;
		const auto beg = host.ToLocal (refBeg);
		const auto end = host.ToLocal (refEnd);
		const double mid = (host.nMin + host.nMax) * 0.5;
		const double halfWidth = (host.nMax - host.nMin) * 0.5;
		const auto a = host.ToLocal (corners[0]);
		const auto inner = host.ToLocal (corners[3]);
		contact = ends.ResolveContact (contact, beg.s, beg.n);
		contact = ends.ResolveContact (contact, end.s, end.n);
		const auto b = host.ToLocal (corners[1]);
		ends.IncludeJoint (material, contact, a.s, inner.s, a.n - mid, b.n - mid, halfWidth);
	}
};

// Two faces can touch without the reference lines meeting. Only load this
// fallback once per command, and only for a door still short at a wall end.
struct FlushWalls {
	bool loaded = false;
	std::vector<AdjacentWall> walls;

	const std::vector<AdjacentWall>& Get ()
	{
		if (!loaded) {
			loaded = true;
			GS::Array<API_Guid> guids;
			if (ACAPI_Element_GetElemList (API_WallID, &guids, APIFilt_OnVisLayer | APIFilt_IsVisibleByRenovation) != NoError)
				return walls;
			for (const auto& guid : guids) {
				AdjacentWall wall = {};
				if (wall.Read (guid)) walls.push_back (wall);
			}
		}
		return walls;
	}
};

PC::LintelWallEnds BearingEnds (const PC_HostWallFrame& frame, const WallDoors& group, FlushWalls& flush)
{
	PC::LintelWallEnds ends (frame.L, WallMaterial (frame.wall.wall));
	std::vector<AdjacentWall> continuations;
	API_WallRelation relation = {};
	const auto err = ACAPI_Element_GetRelations (frame.wall.header.guid, API_WallID, &relation, APIElemMask_FromFloorplan);
	if (err == NoError) {
		// The outline alone cannot establish the material of a corner.
		if (relation.coords != nullptr && *relation.coords != nullptr) {
			const auto size = BMGetHandleSize (reinterpret_cast<GSConstHandle> (relation.coords)) / sizeof (API_Coord);
			for (Int32 i = 1; i <= relation.connPoly.nCoords && static_cast<size_t> (i) < size; ++i)
				ends.ObserveOutline (frame.ToLocal ((*relation.coords)[i]).s);
		}
		auto include = [&] (API_ConnectionGuidItem** items, Int32 count, PC::LintelContact kind) {
			if (items == nullptr || *items == nullptr) return;
			for (Int32 i = 0; i < count; ++i) {
				const auto guid = (*items)[i].guid;
				AdjacentWall wall = {};
				if (!wall.Read (guid)) continue;
				if (wall.Parallel (frame)) continuations.push_back (wall);
				else wall.IncludeTransverse (frame, kind, ends);
			}
		};
		include (relation.conBeg, relation.nConBeg, PC::LintelContact::Start);
		include (relation.conEnd, relation.nConEnd, PC::LintelContact::End);
		include (relation.conRef, relation.nConRef, PC::LintelContact::Crossing);
		include (relation.con, relation.nCon, PC::LintelContact::Crossing);
		include (relation.conX, relation.nConX, PC::LintelContact::Crossing);
	}
	ACAPI_DisposeWallRelationHdls (&relation);
	// Freeze the transverse bounds before checking parallel segments. The
	// result must not depend on which wall Archicad enumerated first.
	auto joint = ends;
	GS::HashSet<API_Guid> checked;
	for (const auto& wall : continuations)
		wall.IncludeContinuation (frame, group.story, joint, ends, checked);
	for (const auto& door : group.doors) {
		if (PC::LintelBearing (ends, door.center, door.width).ShortSides () > 0) {
			const auto& walls = flush.Get ();
			for (const auto& wall : walls)
				wall.IncludeTransverse (frame, PC::LintelContact::Flush, joint);
			ends.start = (std::min) (ends.start, joint.start);
			ends.end = (std::max) (ends.end, joint.end);
			for (const auto& wall : continuations)
				wall.IncludeContinuation (frame, group.story, joint, ends, checked);
			for (const auto& wall : walls)
				wall.IncludeContinuation (frame, group.story, joint, ends, checked);
			break;
		}
	}
	return ends;
}

void CollectSegment (const WallDoors& group, GS::Array<API_Guid>& selectedDoors,
					 std::vector<PC::LintelSegment>& segments, FlushWalls& flush, Batch& batch)
{
	API_Element wall = {};
	wall.header.guid = group.owner;
	PC_HostWallFrame frame = {};
	GS::Array<PC_WallOpeningInterval> openings;
	if (ACAPI_Element_Get (&wall) != NoError || wall.header.type != API_WallID) {
		batch.noGeometry += group.doors.GetSize ();
		return;
	}
	if (WallMaterial (wall.wall) <= 0) {
		batch.unsupported += group.doors.GetSize ();
		return;
	}
	if (!frame.Init (wall) ||
		!std::isfinite (wall.wall.thickness) || wall.wall.thickness <= 0 ||
		std::fabs (wall.wall.thickness - wall.wall.thickness1) > 1e-6 ||
		!PC_CollectHostWallOpenings (frame, group.story, openings)) {
		batch.noGeometry += group.doors.GetSize ();
		return;
	}

	const auto ends = BearingEnds (frame, group, flush);
	std::vector<PC::LintelOpening> intervals;
	GS::HashSet<API_Guid> selected;
	for (UIndex i = 0; i < group.doors.GetSize (); ++i) {
		const auto& door = group.doors[i];
		const PC::LintelBearing bearing (ends, door.center, door.width);
		if (!bearing.IsValid ()) {
			++batch.noGeometry;
			continue;
		}
		selected.Add (door.guid);
		intervals.push_back ({ bearing.left, bearing.right, static_cast<int> (selectedDoors.GetSize ()) });
		selectedDoors.Push (door.guid);
	}
	if (intervals.empty ()) return;
	for (const auto& other : openings) {
		if (!selected.Contains (other.guid))
			intervals.push_back ({ other.sMin, other.sMax, -1 });
	}
	const auto middle = frame.FromLocal (0, (frame.nOut + frame.nInBeg) * 0.5);
	segments.push_back ({ group.story.actStory, middle.x, middle.y, frame.ux, frame.uy, frame.L,
						  { wall.wall.thickness, ends, std::move (intervals) } });
}

GS::UniString Summary (const Batch& batch)
{
	GS::UniString result;
	Count (result, Selected, batch.selected);
	if (!batch.supportLengths.IsEmpty ())
		result.Append ("\n" + Text (SupportLengths) + batch.supportLengths);
	if (batch.unchanged > 0) Count (result, Unchanged, batch.unchanged);
	if (batch.noGeometry > 0) Count (result, NoGeometry, batch.noGeometry);
	if (batch.unsupported > 0) Count (result, UnsupportedWall, batch.unsupported);
	if (batch.notEditable > 0) Count (result, NotEditable, batch.notEditable);
	if (batch.blockedPairs > 0) Count (result, BlockedPair, batch.blockedPairs);
	if (batch.chains > 0) {
		Count (result, Chains, batch.chains);
		Count (result, ChainDoors, batch.chainDoors);
	}
	return result;
}

void ShowSummary (GS::UniString summary, const Batch& batch)
{
	if (batch.chains > 0)
		summary.Append ("\n" + Text (ChainList) + "\n" + batch.chainList);
	Show (summary);
}

} // namespace

GSErrCode Do_AssignDoorLintels (void)
{
	API_WindowInfo window = {};
	if (PC_GetCurrentWindow (&window) != NoError ||
		(window.typeID != APIWind_FloorPlanID && window.typeID != APIWind_3DModelID)) {
		Show (Text (WrongWindow));
		return NoError;
	}
	Batch batch;
	GS::Array<WallDoors> walls;
	CollectSelection (window.typeID == APIWind_FloorPlanID, walls, batch);
	if (batch.selected == 0) {
		Show (Text (NoDoors));
		return NoError;
	}
	API_Guid definition = APINULLGuid;
	const TextId lookup = FindDefinition (definition);
	if (lookup != Found) {
		Show (Text (lookup));
		return NoError;
	}
	GS::Array<API_Guid> selectedDoors;
	std::vector<PC::LintelSegment> segments;
	FlushWalls flush;
	for (const auto& group : walls)
		CollectSegment (group, selectedDoors, segments, flush, batch);
	for (auto& run : PC::LintelRuns (segments)) {
		for (const auto& span : PC::LintelSpans (run.ends, std::move (run.openings)))
			PrepareSpan (span, run.thickness, selectedDoors, definition, batch);
	}
	GS::UniString summary = Summary (batch);
	if (batch.pending.IsEmpty ()) {
		ShowSummary (summary + "\n" + Text (NoChanges), batch);
		return NoError;
	}

	GS::UniString preview = summary;
	if (batch.shared > 0) Count (preview, Shared, batch.shared);
	Count (preview, NewValues, batch.fill);
	Count (preview, Replacements, batch.replacements);
	if (batch.clear > 0) Count (preview, ClearValues, batch.clear);
	preview.Append ("\n");
	preview.Append (Text (Examples));
	GS::HashSet<GS::UniString> marks;
	for (const auto& change : batch.pending) {
		if (marks.Contains (change.mark))
			continue;
		if (marks.GetSize () == 4) {
			preview.Append (" ...");
			break;
		}
		if (!marks.IsEmpty ()) preview.Append (" / ");
		preview.Append (change.mark);
		marks.Add (change.mark);
	}
	const bool offerEmpty = batch.replacements > 0 && batch.canFillOnly;
	if (offerEmpty && batch.shared > 0)
		preview.Append ("\n" + Text (OnlyEmptyNote));
	const short choice = DGAlert (DG_WARNING, Text (Title), Text (Confirm), preview,
		Text (WriteAll), Text (CancelButton), offerEmpty ? Text (OnlyEmpty) : GS::UniString ());
	if (choice != 1 && !(offerEmpty && choice == 3))
		return NoError;

	USize written = 0, cleared = 0, failed = 0, shared = 0;
	const GSErrCode err = ACAPI_CallUndoableCommand (Text (Title), [&] () -> GSErrCode {
		for (const auto& item : batch.pending) {
			// A shared mark and its companion must never be split by "only empty".
			if (choice == 3 && item.replacements != 0)
				continue;
			API_Property properties[2];
			bool valid = true;
			for (UIndex i = 0; i < item.count; ++i) {
				const auto& change = item.doors[i];
				const auto read = ACAPI_Element_GetPropertyValue (change.guid, definition, properties[i]);
				if (read != NoError || properties[i].status != API_Property_HasValue ||
					properties[i].value.variantStatus != change.previousStatus ||
					CurrentMark (properties[i]) != change.previous) {
					valid = false;
					break;
				}
			}
			if (!valid) {
				failed += item.count;
				continue;
			}
			for (UIndex i = 0; i < item.count; ++i) {
				if (!item.doors[i].needed)
					continue;
				auto& property = properties[i];
				property.isDefault = false;
				property.status = API_Property_HasValue;
				property.value.variantStatus = i == 0 ? API_VariantStatusNormal : API_VariantStatusUserUndefined;
				property.value.singleVariant.variant.type = API_PropertyStringValueType;
				property.value.singleVariant.variant.uniStringValue = i == 0 ? item.mark : GS::UniString ();
				const auto write = ACAPI_Element_SetProperty (item.doors[i].guid, property);
				if (write != NoError) {
					// Abort the undoable command instead of committing half a pair.
					if (item.count == 2) return write;
					++failed;
				} else if (i == 0) {
					++written;
				} else {
					++cleared;
				}
			}
			if (item.count == 2) ++shared;
		}
		return NoError;
	});
	if (err != NoError) {
		Show (Text (WriteError) + GS::UniString::Printf ("%d", (int) err));
		return err;
	}
	Count (summary, Written, written);
	if (shared > 0) Count (summary, Shared, shared);
	if (cleared > 0) Count (summary, Cleared, cleared);
	if (choice == 3) Count (summary, Kept, batch.replacements);
	if (failed > 0) Count (summary, Failed, failed);
	ShowSummary (summary, batch);
	return NoError;
}
