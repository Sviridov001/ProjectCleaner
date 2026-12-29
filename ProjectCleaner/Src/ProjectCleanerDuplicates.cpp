#include "DuplicatePlan.hpp"
#include "ProjectCleanerDimCommon.hpp"
#include "DGModule.hpp"
#include "DGListBox.hpp"
#include "DGStaticItem.hpp"
#include <memory>
#include <unordered_map>

namespace {
using namespace PC::Duplicates;
using String = GS::UniString;
const API_ElemTypeID types[] = {
	API_LineID, API_PolyLineID, API_ArcID, API_CircleID, API_SplineID, API_HatchID, API_HotspotID,
	API_TextID, API_LabelID, API_DimensionID, API_RadialDimensionID, API_AngleDimensionID, API_LevelDimensionID
};
constexpr short TypeCount = sizeof (types) / sizeof (types[0]);

enum Message {
	Title = 1, NeedPlan, Failed, Scanned, Skipped, Empty, Group, Element, Position, KeepLayer, CopyLayer,
	Status, Hidden, Grouped, Available, Groups, Copies, Selected, HiddenCopies, Confirm, DeleteLabel,
	CancelLabel, UndoTitle, Changed, Unexpected, Removed, UndoHint, TooMany, DeleteError, DifferentLayers,
	Survivor, Incomplete, ListFailed, CopyID, OriginalID, CopyFailed, Copied, Unsafe, ChooseType, ProtectionHint,
	LayerLocked, XrefLayer, ElementLocked, Hotlink, Owned, NotEditable, HasLabel, HasDimension,
	DifferentGroup, Unchecked, AvailableGrouped, RowCount, VisibleCount, GroupedCount, TemporarySuspend,
	SuspendFailed, RestoreFailed, AskSuspend, SuspendDetails, EnableSuspend, SelectionFailed, Highlighted,
	HiddenSkipped, Marquee, HiddenCount, OldSelectionLost, SuspensionOn, GroupChanged
};

String Msg (Message n) { return PC_GetResString (32582, n); }
String Num (size_t n) { String s; PC_AppendNumber (s, static_cast<UIndex> (n)); return s; }
void Show (const String& s, bool error = false)
{
	DGAlert (error ? DG_ERROR : DG_INFORMATION, Msg (Title), PC_FormatSafe (s), String (), "OK");
}

struct Options {
	bool enabled[TypeCount] = {};
	bool across = false;
};

class SearchDialog : public DG::ModalDialog, public DG::ButtonItemObserver {
	DG::Button ok, cancel, all, clear;
	DG::CheckBox across;
	std::unique_ptr<DG::CheckBox> checks[TypeCount];
	Options& options;
public:
	explicit SearchDialog (Options& o) :
		DG::ModalDialog (ACAPI_GetOwnResModule (), 32640, ACAPI_GetOwnResModule ()),
		ok (GetReference (), 1), cancel (GetReference (), 2), all (GetReference (), 3), clear (GetReference (), 4),
		across (GetReference (), 5), options (o)
	{
		for (auto b : { &ok, &cancel, &all, &clear }) b->Attach (*this);
		for (short i = 0; i < TypeCount; ++i) {
			checks[i].reset (new DG::CheckBox (GetReference (), static_cast<short> (i + 6)));
			checks[i]->SetState (true);
		}
		across.SetState (false);
	}
	~SearchDialog () override
	{
		for (auto b : { &ok, &cancel, &all, &clear }) b->Detach (*this);
	}
	void ButtonClicked (const DG::ButtonClickEvent& event) override
	{
		auto source = event.GetSource ();
		if (source == &all || source == &clear) {
			for (auto& check : checks) check->SetState (source == &all);
		} else if (source == &cancel) PostCloseRequest (DG::ModalDialog::Cancel);
		else if (source == &ok) {
			bool any = false;
			for (short i = 0; i < TypeCount; ++i) {
				options.enabled[i] = checks[i]->IsChecked ();
				any |= options.enabled[i];
			}
			if (!any) { Show (Msg (ChooseType)); return; }
			options.across = across.IsChecked ();
			PostCloseRequest (DG::ModalDialog::Accept);
		}
	}
};

struct Memo {
	API_ElementMemo value = {};
	~Memo () { ACAPI_DisposeElemMemoHdls (&value); }
};
struct Layer {
	String name;
	bool hidden, locked, xref;
};
struct Row { size_t group, copy; };
struct Preview {
	std::map<Int32, Layer> layers;
	std::vector<Match> groups;
	std::vector<Row> rows;
	std::map<API_Guid, UInt32> referenced;
	bool allowGrouped = false;
	size_t scanned = 0, skipped = 0;
	bool safe = true;

	String Summary () const
	{
		return Msg (Scanned) + Num (scanned) + "     " + Msg (Skipped) + Num (skipped) +
			"     " + Msg (Groups) + Num (groups.size ()) + "     " + Msg (Copies) + Num (rows.size ());
	}

	bool LoadLayer (API_AttributeIndex index)
	{
		const auto id = PC_AttrToInt (index);
		if (layers.count (id)) return true;
		API_Attribute a = {};
		String name;
		a.header.typeID = API_LayerID;
		a.header.index = index;
		a.header.uniStringNamePtr = &name;
		if (ACAPI_Attribute_Get (&a) != NoError) return false;
		const auto f = a.header.flags;
		layers.emplace (id, Layer { name, (f & APILay_Hidden) != 0, (f & APILay_Locked) != 0, (f & APILay_Xref) != 0 });
		return true;
	}
};

bool IsAnnotation (API_ElemTypeID t)
{
	return t == API_LabelID || t == API_DimensionID || t == API_RadialDimensionID ||
		t == API_AngleDimensionID || t == API_LevelDimensionID;
}

bool References (const API_Element& e, const API_ElementMemo& m, std::map<API_Guid, UInt32>& refs)
{
	auto mark = [&] (const API_Guid& id) { if (id != APINULLGuid) refs[id] |= e.header.type.typeID == API_LabelID ? LabelLink : DimensionLink; };
	switch (e.header.type.typeID) {
		case API_LabelID: mark (e.label.parent); break;
		case API_RadialDimensionID: mark (e.radialDimension.base.base.guid); break;
		case API_AngleDimensionID:
			for (const auto& b : e.angleDimension.base) mark (b.base.guid);
			break;
		case API_LevelDimensionID: mark (e.levelDimension.parentGuid); break;
		case API_DimensionID:
			if (e.dimension.nDimElem < 1 || !m.dimElems || !*m.dimElems ||
				BMGetHandleSize (reinterpret_cast<GSConstHandle> (m.dimElems)) != size_t (e.dimension.nDimElem) * sizeof (API_DimElem))
				return false;
			mark (e.dimension.arcBase.base.guid);
			for (Int32 i = 0; i < e.dimension.nDimElem; ++i) mark ((*m.dimElems)[i].base.base.guid);
			break;
		default: break;
	}
	return true;
}

API_Coord Location (const API_Element& e, const API_ElementMemo& m)
{
	switch (e.header.type.typeID) {
		case API_LineID: return e.line.begC;
		case API_ArcID: return e.arc.origC;
		case API_CircleID: return e.circle.origC;
		case API_HotspotID: return e.hotspot.pos;
		case API_TextID: return e.text.loc;
		case API_LabelID: return e.label.hasLeaderLine ? e.label.begC :
			(e.label.labelClass == APILblClass_Text ? e.label.u.text.loc : e.label.u.symbol.pos);
		case API_DimensionID: return e.dimension.refC;
		case API_RadialDimensionID: return e.radialDimension.endC;
		case API_LevelDimensionID: return e.levelDimension.loc;
		case API_AngleDimensionID: return e.angleDimension.pos;
		case API_PolyLineID:
		case API_HatchID: return (*m.coords)[1];
		case API_SplineID: return (*m.coords)[0];
		default: return {};
	}
}

bool ReadMemo (const API_Element& e, Memo& memo)
{
	const auto t = e.header.type.typeID;
	UInt64 mask = APIMemoMask_ElemInfoString;
	if (t == API_TextID || (t == API_LabelID && e.label.labelClass == APILblClass_Text))
		mask |= APIMemoMask_TextContentUni | APIMemoMask_ParagraphUni;
	else if (t == API_LabelID) mask |= APIMemoMask_AddPars;
	else if (t == API_DimensionID || t == API_SplineID) mask = APIMemoMask_All;
	else if (t == API_HatchID || t == API_PolyLineID) mask |= APIMemoMask_Polygon;
	else if (!e.header.hasMemo) return true;
	return ACAPI_Element_GetMemo (e.header.guid, &memo.value, mask) == NoError;
}

bool Scan (const Options& options, short story, Preview& result)
{
	std::map<Int32, bool> solidLines;
	auto isSolid = [&] (API_AttributeIndex index) {
		const auto id = PC_AttrToInt (index);
		auto found = solidLines.find (id);
		if (found != solidLines.end ()) return found->second;
		API_Attribute a = {};
		a.header.typeID = API_LinetypeID;
		a.header.index = index;
		const bool solid = ACAPI_Attribute_Get (&a) == NoError && a.linetype.type == APILine_SolidLine;
		solidLines.emplace (id, solid);
		return solid;
	};
	for (short ti = 0; ti < TypeCount; ++ti) {
		const auto type = types[ti];
		const bool annotation = IsAnnotation (type);
		// Read associations even when the owner is the only selected search type.
		if (!options.enabled[ti] && !annotation) continue;
		GS::Array<API_Guid> ids;
		if (ACAPI_Element_GetElemList (type, &ids, APIFilt_OnActFloor) != NoError) return false;
		std::unordered_map<std::string, std::vector<Item>> buckets;
		std::map<API_Guid, API_Coord> anchors;
		for (const auto& id : ids) {
			API_Element e = {};
			e.header.guid = id;
			Memo memo;
			if (ACAPI_Element_Get (&e) != NoError || e.header.type.typeID != type) {
				if (annotation) result.safe = false;
				if (options.enabled[ti]) ++result.skipped;
				continue;
			}
			if (e.header.floorInd != story) continue;
			if ((options.enabled[ti] || type == API_DimensionID) && !ReadMemo (e, memo)) {
				if (type == API_DimensionID) result.safe = false;
				if (options.enabled[ti]) ++result.skipped;
				if (type != API_DimensionID) References (e, memo.value, result.referenced);
				continue;
			}
			if (!References (e, memo.value, result.referenced)) result.safe = false;
			if (!options.enabled[ti]) continue;
			auto key = Signature ().Build (e, memo.value, options.across, type == API_LineID && isSolid (e.line.ltypeInd));
			const auto& h = e.header;
			if (key.empty () || !result.LoadLayer (h.layer)) { ++result.skipped; continue; }
			const Int32 layer = PC_AttrToInt (h.layer);
			const auto& info = result.layers.at (layer);
			// IsEditable is always false on hidden layers. Never reveal or unlock a layer.
			UInt32 blocks = 0;
			if (info.locked) blocks |= LayerLock;
			if (info.xref) blocks |= Xref;
			if (h.lockId != 0) blocks |= ElementLock;
			if (h.hotlinkGuid != APINULLGuid) blocks |= Module;
			if (type == API_TextID && e.text.owner != APINULLGuid) blocks |= OwnedText;
			if (!blocks && !info.hidden && !ACAPI_Element_Filter (id, APIFilt_IsEditable)) blocks |= ReadOnly;
			auto& group = buckets[std::move (key)];
			if (group.empty ()) anchors.emplace (id, Location (e, memo.value));
			group.push_back ({ id, layer, info.hidden, blocks, h.modiStamp, h.groupGuid });
			++result.scanned;
		}
		for (auto& bucket : buckets) {
			if (bucket.second.size () < 2) continue;
			const auto loc = anchors.at (bucket.second.front ().id);
			result.groups.push_back ({ bucket.first, std::move (bucket.second), type, loc });
		}
	}
	for (auto& group : result.groups) ChooseKeeper (group, result.referenced);
	std::sort (result.groups.begin (), result.groups.end (), [] (const Match& a, const Match& b) {
		return std::tie (a.type, a.location.x, a.location.y, a.items.front ().id) <
			   std::tie (b.type, b.location.x, b.location.y, b.items.front ().id);
	});
	for (size_t g = 0; g < result.groups.size (); ++g)
		for (size_t i = 1; i < result.groups[g].items.size (); ++i) result.rows.push_back ({ g, i });
	return true;
}

struct Request {
	std::vector<Row> rows;
	bool highlight = false;
};

class Report : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::ListBoxObserver, public DG::CheckItemObserver {
	DG::Button remove, close, copy, all, clear, keep;
	DG::MultiSelListBox list;
	DG::LeftText summary, counts, hint;
	DG::Button allRows, highlight;
	DG::CheckBox grouped;
	Preview& data;
	Request& pending;
	bool complete = false;

	String LayerName (const Item& item) const
	{
		auto name = data.layers.at (item.layer).name;
		if (item.hidden) name.Append (Msg (Hidden));
		return name;
	}

	UInt32 Blocks (Row row) const
	{
		const auto& items = data.groups[row.group].items;
		return RemovalBlocks (items[row.copy], items.front (), data.allowGrouped, data.safe);
	}

	String Reason (Row row) const
	{
		const auto flags = Blocks (row);
		if (!flags) return Msg (data.groups[row.group].items[row.copy].groupId == APINULLGuid ? Available : AvailableGrouped);
		static const struct { UInt32 flag; Message text; } reasons[] = {
			{ LayerLock, LayerLocked }, { Xref, XrefLayer }, { ElementLock, ElementLocked },
			{ Module, Hotlink }, { OwnedText, Owned }, { LabelLink, HasLabel }, { DimensionLink, HasDimension },
			{ InGroup, Grouped }, { OtherGroup, DifferentGroup }, { ReadOnly, NotEditable }, { UncheckedLinks, Unchecked }
		};
		String text;
		for (const auto& r : reasons) {
			if (!(flags & r.flag)) continue;
			if (!text.IsEmpty ()) text.Append (" · ");
			text.Append (Msg (r.text));
		}
		return text;
	}

	GS::Array<String> Cells (Row row) const
	{
		const auto& group = data.groups[row.group];
		const short index = static_cast<short> (std::find (types, types + TypeCount, group.type) - types);
		return { Num (row.group + 1), PC_GetResString (32583, index + 1),
				 String::Printf ("%.3f / %.3f", group.location.x, group.location.y),
				 LayerName (group.items.front ()), LayerName (group.items[row.copy]),
				 Reason (row) };
	}

	void RefreshRow (short index)
	{
		const auto cells = Cells (data.rows[index - 1]);
		for (short col = 1; col <= 6; ++col) list.SetTabItemText (index, col, cells[col - 1]);
	}

	void Update ()
	{
		const auto rows = list.GetSelectedItems ();
		size_t visible = 0, allowed = 0, hidden = 0;
		for (short i : rows) {
			const auto r = data.rows[i - 1];
			const auto& item = data.groups[r.group].items[r.copy];
			if (CanHighlight (item)) ++visible;
			if (!Blocks (r)) {
				++allowed;
				if (item.hidden) ++hidden;
			}
		}
		counts.SetText (Msg (RowCount) + Num (rows.GetSize ()) + "      " + Msg (VisibleCount) + Num (visible) +
			"      " + Msg (Selected) + Num (allowed) + "      " + Msg (HiddenCopies) + Num (hidden));
		if (rows.GetSize () == 1 && Blocks (data.rows[rows[0] - 1]))
			hint.SetText (Reason (data.rows[rows[0] - 1]));
		else if (!rows.IsEmpty () && visible == 0) hint.SetText (Msg (HiddenCount) + Num (rows.GetSize ()));
		else hint.SetText (Msg (data.safe ? ProtectionHint : Incomplete));
		remove.SetStatus (complete && allowed > 0);
		highlight.SetStatus (complete && visible > 0);
		keep.SetStatus (complete && rows.GetSize () == 1);
	}

	void CheckItemChanged (const DG::CheckItemChangeEvent&) override
	{
		data.allowGrouped = grouped.IsChecked ();
		// Expanding deletion rights must never silently expand an existing selection.
		list.DeselectItem (DG::ListBox::AllItems);
		list.DisableDraw ();
		for (short i = 1; i <= list.GetItemCount (); ++i) RefreshRow (i);
		list.EnableDraw ();
		Update ();
	}

	void ListBoxSelectionChanged (const DG::ListBoxSelectionEvent&) override { if (complete) Update (); }

	void CopyReport ()
	{
		String s;
		PC_AppendTsvRow (s, { Msg (Group), Msg (Element), Msg (Position), Msg (KeepLayer),
			Msg (CopyLayer), Msg (Status), Msg (CopyID), Msg (OriginalID) });
		for (auto r : data.rows) {
			auto cells = Cells (r);
			const auto& items = data.groups[r.group].items;
			cells.Push (APIGuidToString (items[r.copy].id));
			cells.Push (APIGuidToString (items.front ().id));
			PC_AppendTsvRow (s, cells);
		}
		copy.SetText (Msg (PC_CopyTextToClipboard (s) ? Copied : CopyFailed));
	}

	void ButtonClicked (const DG::ButtonClickEvent& ev) override
	{
		const auto b = ev.GetSource ();
		if (b == &close) PostCloseRequest (DG::ModalDialog::Cancel);
		else if (b == &copy) CopyReport ();
		else if (b == &all || b == &allRows || b == &clear) {
			list.DeselectItem (DG::ListBox::AllItems);
			if (b != &clear && complete) {
				GS::Array<short> selected;
				for (short i = 1; i <= list.GetItemCount (); ++i)
					if (b == &allRows || !Blocks (data.rows[i - 1])) selected.Push (i);
				if (!selected.IsEmpty ()) list.SelectItems (selected);
			}
			Update ();
		} else if (b == &keep && complete && list.GetSelectedCount () == 1) {
			const auto row = data.rows[list.GetSelectedItems ()[0] - 1];
			auto& group = data.groups[row.group];
			list.DeselectItem (DG::ListBox::AllItems);
			std::swap (group.items[0], group.items[row.copy]);
			for (short i = 1; i <= list.GetItemCount (); ++i)
				if (data.rows[i - 1].group == row.group) RefreshRow (i);
			Update ();
		} else if (b == &highlight && complete) {
			for (short i : list.GetSelectedItems ()) pending.rows.push_back (data.rows[i - 1]);
			pending.highlight = true;
			PostCloseRequest (DG::ModalDialog::Accept);
		} else if (b == &remove && complete) {
			bool mixed = false;
			size_t hidden = 0, members = 0;
			std::vector<Row> selected;
			for (short i : list.GetSelectedItems ()) {
				const auto r = data.rows[i - 1];
				if (Blocks (r)) continue;
				const auto& items = data.groups[r.group].items;
				if (items[r.copy].hidden) ++hidden;
				if (items[r.copy].groupId != APINULLGuid) ++members;
				if (items[r.copy].layer != items.front ().layer) mixed = true;
				selected.push_back (r);
			}
			if (selected.empty ()) return;
			String details = Msg (Selected) + Num (selected.size ()) + "      " + Msg (HiddenCopies) + Num (hidden);
			if (members) details.Append ("\n" + Msg (GroupedCount) + Num (members) + "\n" + Msg (TemporarySuspend));
			if (mixed) details.Append ("\n" + Msg (DifferentLayers));
			details.Append ("\n" + Msg (Survivor) + "\n" + Msg (UndoHint));
			if (DGAlert (DG_WARNING, Msg (Title), Msg (Confirm), PC_FormatSafe (details),
						 Msg (DeleteLabel), Msg (CancelLabel)) == 1) {
				pending.rows = std::move (selected);
				PostCloseRequest (DG::ModalDialog::Accept);
			}
		}
	}

public:
	Report (Preview& preview, Request& selected) :
		DG::ModalDialog (ACAPI_GetOwnResModule (), 32641, ACAPI_GetOwnResModule ()),
		remove (GetReference (), 1), close (GetReference (), 2), copy (GetReference (), 3),
		all (GetReference (), 4), clear (GetReference (), 5), keep (GetReference (), 6),
		list (GetReference (), 7), summary (GetReference (), 8), counts (GetReference (), 9),
		hint (GetReference (), 10), allRows (GetReference (), 13), highlight (GetReference (), 14),
		grouped (GetReference (), 15), data (preview), pending (selected)
	{
		for (auto b : { &remove, &close, &copy, &all, &clear, &keep, &allRows, &highlight }) b->Attach (*this);
		list.DisableDraw ();
		list.SetTabFieldCount (6);
		list.SetHeaderSynchronState (false);
		list.SetHeaderItemCount (6);
		const short edges[] = { 0, 60, 204, 344, 524, 704, list.GetItemWidth () };
		const Message headers[] = { Group, Element, Position, KeepLayer, CopyLayer, Status };
		for (short col = 1; col <= 6; ++col) {
			list.SetHeaderItemText (col, Msg (headers[col - 1]));
			list.SetHeaderItemSize (col, edges[col] - edges[col - 1]);
			list.SetHeaderItemSizeableFlag (col, false);
			list.SetTabFieldProperties (col, edges[col - 1], edges[col], DG::ListBox::Left, DG::ListBox::EndTruncate, false, true);
		}
		for (size_t i = 0; i < data.rows.size (); ++i) {
			if (!list.AppendItem ()) break;
			RefreshRow (list.GetItemCount ());
		}
		complete = size_t (list.GetItemCount ()) == data.rows.size ();
		all.SetStatus (data.safe && complete);
		allRows.SetStatus (complete);
		grouped.SetStatus (data.safe && complete);
		grouped.SetState (false);
		grouped.Attach (*this);
		list.DeselectItem (DG::ListBox::AllItems);
		list.EnableDraw ();
		list.Attach (*this);
		summary.SetText (complete ? data.Summary () : Msg (ListFailed));
		hint.SetText (Msg (data.safe ? ProtectionHint : Incomplete));
		Update ();
	}
	~Report () override
	{
		grouped.Detach (*this);
		list.Detach (*this);
		for (auto b : { &remove, &close, &copy, &all, &clear, &keep, &allRows, &highlight }) b->Detach (*this);
	}
};

bool ReadSuspension (bool& value)
{
#if defined (ServerMainVers_2800)
	return ACAPI_View_IsSuspendGroupOn (&value) == NoError;
#else
	return ACAPI_Environment (APIEnv_IsSuspendGroupOnID, &value, nullptr) == NoError;
#endif
}

// APITool_SuspendGroups is a toggle. Read before and after to avoid inverting
// an already active setting. This runs inside a command, as in the SDK sample.
bool SetSuspension (bool desired)
{
	bool current = false;
	if (!ReadSuspension (current)) return false;
	if (current == desired) return true;
#if defined (ServerMainVers_2800)
	if (ACAPI_Grouping_Tool ({}, APITool_SuspendGroups, nullptr) != NoError) return false;
#else
	if (ACAPI_Element_Tool ({}, APITool_SuspendGroups, nullptr) != NoError) return false;
#endif
	return ReadSuspension (current) && current == desired;
}

bool ChangeSuspension (bool desired)
{
	return ACAPI_CallUndoableCommand (Msg (AskSuspend), [&] () -> GSErrCode {
		return SetSuspension (desired) ? NoError : APIERR_CANCEL;
	}) == NoError;
}

bool ReadSelection (GS::Array<API_Neig>& items, bool& marquee)
{
	API_SelectionInfo info = {};
	const auto err = ACAPI_Selection_Get (&info, &items, false, false, API_InsidePartially);
	if (info.marquee.coords) BMKillHandle (reinterpret_cast<GSHandle*> (&info.marquee.coords));
	marquee = info.typeID != API_SelEmpty && info.typeID != API_SelElems;
	return err == NoError || err == APIERR_NOSEL;
}

bool ReplaceSelection (const GS::Array<API_Neig>& items)
{
#if defined (ServerMainVers_2800)
	if (ACAPI_Selection_DeselectAll () != NoError) return false;
	return items.IsEmpty () || ACAPI_Selection_Select (items, true) == NoError;
#else
	if (ACAPI_Element_DeselectAll () != NoError) return false;
	return items.IsEmpty () || ACAPI_Element_Select (items, true) == NoError;
#endif
}

bool SelectionMatches (const GS::Array<API_Neig>& expected)
{
	bool marquee = false;
	GS::Array<API_Neig> actual;
	if (!ReadSelection (actual, marquee) || marquee) return false;
	std::set<API_Guid> wanted, found;
	for (const auto& n : expected) wanted.insert (n.guid);
	for (const auto& n : actual) found.insert (n.guid);
	return wanted == found;
}

void Highlight (short story, const Preview& preview, const std::vector<Row>& pending)
{
	const auto ctx = PC_GetCurrentStoryContext ();
	if (!ctx.hasContext || ctx.actStory != story) { Show (Msg (Changed), true); return; }
	GS::Array<API_Neig> wanted, previous;
	bool needsSuspension = false;
	for (const auto& row : pending) {
		const auto& items = preview.groups[row.group].items;
		const auto& copy = items[row.copy];
		if (!CanHighlight (copy)) continue;
		for (auto item : { &copy, &items.front () }) {
			API_Elem_Head h = {};
			h.guid = item->id;
			if (ACAPI_Element_GetHeader (&h) != NoError || h.floorInd != story || h.modiStamp != item->stamp ||
				h.groupGuid != item->groupId || PC_AttrToInt (h.layer) != item->layer ||
				ACAPI_Element_Filter (item->id, APIFilt_OnVisLayer) == item->hidden) {
				Show (Msg (Changed), true); return;
			}
		}
		if (copy.groupId != APINULLGuid) needsSuspension = true;
		wanted.Push (API_Neig (copy.id));
	}
	if (wanted.IsEmpty ()) { Show (Msg (HiddenSkipped) + Num (pending.size ())); return; }
	bool marquee = false, suspended = false;
	if (!ReadSelection (previous, marquee)) { Show (Msg (SelectionFailed), true); return; }
	if (marquee) { Show (Msg (Marquee)); return; }
	if (needsSuspension && !ReadSuspension (suspended)) { Show (Msg (SuspendFailed), true); return; }
	const bool enable = needsSuspension && !suspended;
	if (enable) {
		if (DGAlert (DG_WARNING, Msg (Title), Msg (AskSuspend), Msg (SuspendDetails),
					 Msg (EnableSuspend), Msg (CancelLabel)) != 1) return;
		if (!ChangeSuspension (true)) { Show (Msg (SuspendFailed), true); return; }
	}
	// Some views and modules can expand a selection or reject individual items.
	// Never leave an expanded group selected as if it contained only duplicates.
	if (!ReplaceSelection (wanted) || !SelectionMatches (wanted)) {
		String message = Msg (SelectionFailed);
		if (enable && !ChangeSuspension (false)) message.Append ("\n" + Msg (RestoreFailed));
		if (!ReplaceSelection (previous) || !SelectionMatches (previous)) message.Append ("\n" + Msg (OldSelectionLost));
		Show (message, true);
		return;
	}
	const auto skipped = pending.size () - wanted.GetSize ();
	if (skipped || enable) {
		String message = Msg (Highlighted) + Num (wanted.GetSize ());
		if (skipped) message.Append ("\n" + Msg (HiddenSkipped) + Num (skipped));
		if (enable) message.Append ("\n" + Msg (SuspensionOn));
		Show (message);
	}
}

bool GroupMembers (const API_Guid& id, std::set<API_Guid>& members)
{
	GS::Array<API_Guid> ids;
#if defined (ServerMainVers_2800)
	if (ACAPI_Grouping_GetGroupedElems (id, &ids) != NoError) return false;
#else
	if (ACAPI_ElementGroup_GetGroupedElems (id, &ids) != NoError) return false;
#endif
	for (const auto& member : ids) members.insert (member);
	return !members.empty ();
}

bool Snapshot (std::set<API_Guid>& result)
{
	GS::Array<API_Guid> ids;
	if (ACAPI_Element_GetElemList (API_ZombieElemID, &ids, APIFilt_None) != NoError) return false;
	for (const auto& id : ids) result.insert (id);
	return true;
}

GSErrCode Remove (const Options& options, short story, const Preview& preview, const std::vector<Row>& pending)
{
	Message reason = Changed;
	bool restore = false;
	const auto err = ACAPI_CallUndoableCommand (Msg (UndoTitle), [&] () -> GSErrCode {
		const auto ctx = PC_GetCurrentStoryContext ();
		if (!ctx.hasContext || ctx.actStory != story) return APIERR_CANCEL;

		// Re-read geometry, annotations, layers and permissions after the modal preview.
		Preview now;
		if (!Scan (options, story, now) || !now.safe) return APIERR_CANCEL;
		std::map<API_Guid, std::pair<const Match*, const Item*>> index;
		for (const auto& group : now.groups)
			for (const auto& item : group.items) index.emplace (item.id, std::make_pair (&group, &item));

		GS::Array<API_Guid> ids;
		std::set<API_Guid> requested, survivors;
		std::map<API_Guid, std::set<API_Guid>> remaining;
		for (const auto& row : pending) {
			const auto& group = preview.groups[row.group];
			const auto& keep = group.items.front ();
			const auto& drop = group.items[row.copy];
			if (keep.id == drop.id || RemovalBlocks (drop, keep, preview.allowGrouped, preview.safe)) return APIERR_CANCEL;
			if (drop.groupId != APINULLGuid) {
				auto& members = remaining[drop.groupId];
				if ((members.empty () && !GroupMembers (drop.groupId, members)) ||
					!members.count (keep.id) || !members.erase (drop.id)) {
					reason = GroupChanged;
					return APIERR_CANCEL;
				}
			}
			for (auto item : { &keep, &drop }) {
				auto it = index.find (item->id);
				if (it == index.end () || it->second.first->key != group.key ||
					!SameItem (*item, *it->second.second) ||
					now.layers.at (item->layer).name != preview.layers.at (item->layer).name) return APIERR_CANCEL;
			}
			if (!requested.insert (drop.id).second) return APIERR_CANCEL;
			ids.Push (drop.id);
			survivors.insert (keep.id);
		}
		reason = Unsafe;
		std::set<API_Guid> before, after;
		if (ids.IsEmpty () || !Snapshot (before)) return APIERR_CANCEL;
		for (const auto& id : survivors)
			if (!before.count (id) || requested.count (id)) return APIERR_CANCEL;
		for (const auto& id : requested) if (!before.count (id)) return APIERR_CANCEL;
		if (!remaining.empty ()) {
			reason = SuspendFailed;
			bool suspended = false;
			if (!ReadSuspension (suspended)) return APIERR_CANCEL;
			restore = !suspended;
			if (!SetSuspension (true)) return APIERR_CANCEL;
		}
		reason = DeleteError;
		const GSErrCode code = ACAPI_Element_Delete (ids);
		if (restore && !SetSuspension (false)) { reason = RestoreFailed; return APIERR_CANCEL; }
		if (code != NoError) return code;
		// Abort and roll back the entire operation on a cascade or partial deletion.
		reason = Unexpected;
		if (!Snapshot (after) || !ExpectedRemoval (std::move (before), after, requested)) return APIERR_CANCEL;
		reason = GroupChanged;
		for (const auto& group : remaining) {
			std::set<API_Guid> actual;
			if (GroupMembers (group.first, actual)) {
				if (actual != group.second) return APIERR_CANCEL;
			} else {
				// Archicad may dissolve a group containing just one survivor.
				if (group.second.size () != 1) return APIERR_CANCEL;
				API_Elem_Head h = {};
				h.guid = *group.second.begin ();
				if (ACAPI_Element_GetHeader (&h) != NoError || h.groupGuid != APINULLGuid) return APIERR_CANCEL;
			}
		}
		return NoError;
	});
	if (restore) {
		bool suspended = false;
		if ((!ReadSuspension (suspended) || suspended) && !ChangeSuspension (false)) Show (Msg (RestoreFailed), true);
	}
	if (err == NoError) Show (Msg (Removed) + Num (pending.size ()) + "\n" + Msg (UndoHint));
	else Show (reason == DeleteError ? Msg (reason) + String::Printf ("%d", int (err)) : Msg (reason), true);
	return NoError;
}
} // namespace

GSErrCode Do_FindDuplicates ()
{
	API_WindowInfo window = {};
	if (PC_GetCurrentWindow (&window) != NoError || window.typeID != APIWind_FloorPlanID) {
		Show (Msg (NeedPlan)); return NoError;
	}
	const auto ctx = PC_GetCurrentStoryContext ();
	if (!ctx.hasContext) { Show (Msg (Failed), true); return NoError; }
	Options options;
	if (SearchDialog (options).Invoke () != DG::ModalDialog::Accept) return NoError;
	Preview preview;
	if (!Scan (options, ctx.actStory, preview)) { Show (Msg (Failed), true); return NoError; }
	if (preview.rows.empty ()) { Show (Msg (Empty) + "\n" + preview.Summary ()); return NoError; }
	if (preview.rows.size () > 30000) { Show (Msg (TooMany) + "\n" + preview.Summary ()); return NoError; }
	Request pending;
	if (Report (preview, pending).Invoke () != DG::ModalDialog::Accept || pending.rows.empty ()) return NoError;
	if (pending.highlight) { Highlight (ctx.actStory, preview, pending.rows); return NoError; }
	return Remove (options, ctx.actStory, preview, pending.rows);
}
