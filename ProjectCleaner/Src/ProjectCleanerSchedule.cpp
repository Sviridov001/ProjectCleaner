#include "ProjectCleanerSchedule.hpp"
#include "ProjectCleanerDimCommon.hpp"
#include "OpeningSchedule.hpp"
#include "DGModule.hpp"
#include "DGListBox.hpp"
#include "DGStaticItem.hpp"

namespace {

namespace Schedule = PC::Schedule;

enum Label {
	Title = 1, GroupName, PropertyName, NominalName, NumberHeader, SizeHeader, CountHeader,
	MissingTarget, WrongType, ScanFailed, EmptyProject, Total, Included, Changes, Excluded,
	Unavailable, BadSize, AlreadyCorrect, Written, Failed, Copied, CopyFailed, UndoError,
	NoEligible, ReadOnly, NominalFallback
};

GS::UniString Text (Label index) { return PC_GetResString (32560, index); }

GS::UniString Number (USize value)
{
	GS::UniString text;
	PC_AppendNumber (text, value);
	return text;
}

void Show (const GS::UniString& message)
{
	PC_ShowInfoAlert (PC_FormatSafe (Text (Title) + "\n" + message));
}

GS::UniString Key (GS::UniString name)
{
	name.Trim ();
	name.SetToLowerCase ();
	name.ReplaceAll (GS::UniString (u8"\u0451", CC_UTF8), GS::UniString (u8"\u0435", CC_UTF8));
	return name;
}

std::string Utf8 (const GS::UniString& text)
{
	return text.ToCStr (CC_UTF8).Get ();
}

bool FindTarget (API_PropertyDefinition& target)
{
	GS::Array<API_PropertyGroup> groups;
	if (ACAPI_Property_GetPropertyGroups (groups) != NoError) {
		Show (Text (ScanFailed));
		return false;
	}
	const auto groupName = Key (Text (GroupName));
	const auto propertyName = Key (Text (PropertyName));
	for (const auto& group : groups) {
		if (Key (group.name) != groupName) continue;
		GS::Array<API_PropertyDefinition> definitions;
		if (ACAPI_Property_GetPropertyDefinitions (group.guid, definitions) != NoError) {
			Show (Text (ScanFailed));
			return false;
		}
		for (const auto& def : definitions) {
			if (Key (def.name) != propertyName) continue;
			const bool numeric = def.valueType == API_PropertyIntegerValueType ||
				(def.valueType == API_PropertyRealValueType && def.measureType == API_PropertyDefaultMeasureType);
			if (def.collectionType != API_PropertySingleCollectionType ||
				(def.valueType != API_PropertyStringValueType && !numeric)) {
				Show (Text (WrongType));
				return false;
			}
			target = def;
			return true;
		}
	}
	Show (Text (MissingTarget));
	return false;
}

bool HasNumber (const API_Property& property)
{
	if (property.status != API_Property_HasValue || property.value.variantStatus != API_VariantStatusNormal)
		return false;
	const auto& value = property.value.singleVariant.variant;
	switch (value.type) {
		case API_PropertyStringValueType: {
			auto text = value.uniStringValue;
			text.Trim ();
			return Schedule::IsNumber (Utf8 (text));
		}
		case API_PropertyIntegerValueType: return value.intValue >= 0;
		case API_PropertyRealValueType: return value.doubleValue >= 0 && std::isfinite (value.doubleValue)
			&& std::floor (value.doubleValue) == value.doubleValue;
		default: return false;
	}
}

bool SameNumber (const API_Variant& a, const API_Variant& b)
{
	if (a.type != b.type) return false;
	switch (a.type) {
		case API_PropertyStringValueType: return a.uniStringValue == b.uniStringValue;
		case API_PropertyIntegerValueType: return a.intValue == b.intValue;
		case API_PropertyRealValueType: return a.doubleValue == b.doubleValue;
		default: return false;
	}
}

API_Variant NewNumber (API_VariantType type, int number)
{
	API_Variant value;
	value.type = type;
	if (type == API_PropertyStringValueType)
		value.uniStringValue = GS::UniString (Schedule::FormatOpeningNumber (number).c_str (), CC_UTF8);
	else if (type == API_PropertyIntegerValueType) value.intValue = number;
	else value.doubleValue = number;
	return value;
}

// Some Archicad versions expose nominal W x H only as a schedule field.
// In that case use nominal door quantities, never the clear opening or leaf size.
class NominalSizes {
	API_Guid combined = APINULLGuid;
	bool searched = false;

	void FindCombined (const API_Guid& door)
	{
		GS::Array<API_PropertyDefinition> defs;
		if (ACAPI_Element_GetPropertyDefinitions (door, API_PropertyDefinitionFilter_All, defs) != NoError)
			return;
		searched = true;
		const auto wanted = Schedule::Compact (Utf8 (Key (Text (NominalName))));
		for (const auto& def : defs) {
			if (def.collectionType != API_PropertySingleCollectionType || def.valueType != API_PropertyStringValueType)
				continue;
			const auto key = Schedule::Compact (Utf8 (Key (def.name)));
			if (key == wanted || key == "nominalwxh" || key == "nominalwxhsize") {
				combined = def.guid;
				break;
			}
		}
	}

public:
	USize fromQuantities = 0;

	bool Read (const API_Guid& door, Schedule::Size& size)
	{
		if (!searched) FindCombined (door);
		if (combined != APINULLGuid && ACAPI_Element_IsPropertyDefinitionAvailable (door, combined)) {
			API_Property property;
			return ACAPI_Element_GetPropertyValue (door, combined, property) == NoError &&
				property.status == API_Property_HasValue && property.value.variantStatus == API_VariantStatusNormal &&
				Schedule::ParseSize (Utf8 (property.value.singleVariant.variant.uniStringValue), size);
		}
		API_QuantityPar params = {};
		API_ElementQuantity elem = {};
		API_Quantities quantities = {};
		quantities.elements = &elem;
		API_QuantitiesMask mask;
		ACAPI_ELEMENT_QUANTITY_MASK_CLEAR (mask);
		ACAPI_ELEMENT_QUANTITY_MASK_SET (mask, door, nWidth1);
		ACAPI_ELEMENT_QUANTITY_MASK_SET (mask, door, nHeight1);
		ACAPI_ELEMENT_QUANTITY_MASK_SET (mask, door, nWidth2);
		ACAPI_ELEMENT_QUANTITY_MASK_SET (mask, door, nHeight2);
		if (ACAPI_Element_GetQuantities (door, &params, &quantities, &mask) != NoError)
			return false;
		const auto& q = elem.door;
		if (!Schedule::FromMetres (q.nWidth1, q.nHeight1, size) &&
			!Schedule::FromMetres (q.nWidth2, q.nHeight2, size))
			return false;
		++fromQuantities;
		return true;
	}
};

struct Door {
	API_Guid guid;
	API_Variant previous;
};

struct Change {
	Door door;
	API_Variant next;
};

struct Row {
	GS::UniString number, size, count;
};

struct Preview {
	std::vector<Row> rows;
	std::vector<Change> pending;
	USize total = 0, included = 0, excluded = 0, unavailable = 0, badSize = 0, locked = 0, fromQuantities = 0;

	GS::UniString Summary () const
	{
		return Text (Total) + Number (total) + "     " + Text (Included) + Number (included) +
			"     " + Text (Changes) + Number (static_cast<USize> (pending.size ()));
	}

	GS::UniString Skipped () const
	{
		return Text (Excluded) + Number (excluded) + "     " + Text (Unavailable) + Number (unavailable) +
			"     " + Text (BadSize) + Number (badSize);
	}

	GS::UniString Details () const
	{
		return Text (ReadOnly) + Number (locked) + "     " + Text (NominalFallback) + Number (fromQuantities);
	}

	GS::UniString Clipboard () const
	{
		GS::UniString result;
		PC_AppendTsvRow (result, { Text (NumberHeader), Text (SizeHeader), Text (CountHeader) });
		for (const auto& row : rows)
			PC_AppendTsvRow (result, { row.number, row.size, row.count });
		return result;
	}
};

bool CanWriteNumber (const API_Guid& guid, const API_Guid& property)
{
	if (!ACAPI_Element_IsPropertyDefinitionValueEditable (guid, property)) return false;
	if (ACAPI_Element_Filter (guid, APIFilt_IsEditable)) return true;

	// IsEditable also rejects invisible layers. Check the host layer without changing visibility.
	API_Element door = {};
	door.header.guid = guid;
	if (ACAPI_Element_Get (&door) != NoError) return false;
	API_Elem_Head wall = {};
	wall.guid = door.door.owner;
	if (ACAPI_Element_GetHeader (&wall) != NoError) return false;
	API_Attribute layer = {};
	layer.header.typeID = API_LayerID;
	layer.header.index = wall.layer;
	if (ACAPI_Attribute_Get (&layer) != NoError) return false;
	return (layer.header.flags & (APILay_Hidden | APILay_Locked)) == APILay_Hidden;
}

bool Scan (const API_PropertyDefinition& target, Preview& preview)
{
	GS::Array<API_Guid> doors;
	if (ACAPI_Element_GetElemList (API_DoorID, &doors, APIFilt_None) != NoError) {
		Show (Text (ScanFailed));
		return false;
	}
	if (doors.IsEmpty ()) {
		Show (Text (EmptyProject));
		return false;
	}
	preview.total = doors.GetSize ();
	Schedule::Groups<Door> groups;
	NominalSizes nominal;
	for (const auto& guid : doors) {
		API_Property property;
		if (ACAPI_Element_GetPropertyValue (guid, target.guid, property) != NoError ||
			property.status != API_Property_HasValue) {
			++preview.unavailable;
			continue;
		}
		if (!HasNumber (property)) {
			++preview.excluded;
			continue;
		}
		Schedule::Size size;
		if (!nominal.Read (guid, size)) {
			++preview.badSize;
			continue;
		}
		groups.Add (size, { guid, property.value.singleVariant.variant });
		++preview.included;
	}
	preview.fromQuantities = nominal.fromQuantities;
	groups.Enumerate ([&] (int number, const Schedule::Size& size, const std::vector<Door>& members) {
		const auto dimensions = Schedule::Millimetres (size.first) + u8"\u00d7" + Schedule::Millimetres (size.second);
		const auto next = NewNumber (target.valueType, number);
		const auto label = next.type == API_PropertyStringValueType ? next.uniStringValue : Number (number);
		preview.rows.push_back ({ label, GS::UniString (dimensions.c_str (), CC_UTF8),
								  Number (static_cast<USize> (members.size ())) });
		for (const auto& door : members) {
			if (SameNumber (door.previous, next)) continue;
			if (!CanWriteNumber (door.guid, target.guid)) {
				++preview.locked;
				continue;
			}
			preview.pending.push_back ({ door, next });
		}
	});
	if (preview.rows.empty ()) {
		Show (Text (NoEligible) + "\n" + preview.Skipped ());
		return false;
	}
	return true;
}

class ScheduleDialog : public DG::ModalDialog, public DG::ButtonItemObserver {
	DG::Button apply, cancel, copy;
	DG::SingleSelListBox list;
	DG::LeftText summary, skipped, details;
	const Preview& preview;

public:
	explicit ScheduleDialog (const Preview& data) :
		DG::ModalDialog (ACAPI_GetOwnResModule (), 32620, ACAPI_GetOwnResModule ()),
		apply (GetReference (), 1), cancel (GetReference (), 2), copy (GetReference (), 3),
		list (GetReference (), 4), summary (GetReference (), 5), skipped (GetReference (), 6),
		details (GetReference (), 7), preview (data)
	{
		apply.Attach (*this);
		cancel.Attach (*this);
		copy.Attach (*this);
		apply.SetStatus (!preview.pending.empty ());
		summary.SetText (preview.Summary ());
		skipped.SetText (preview.Skipped ());
		details.SetText (preview.Details ());
		list.DisableDraw ();
		list.SetTabFieldCount (3);
		list.SetHeaderSynchronState (false);
		list.SetHeaderItemCount (3);
		const short width = list.GetItemWidth ();
		const short edges[] = { 0, static_cast<short> (width / 4), static_cast<short> (3 * width / 4), width };
		const Label headers[] = { NumberHeader, SizeHeader, CountHeader };
		for (short col = 1; col <= 3; ++col) {
			list.SetHeaderItemText (col, Text (headers[col - 1]));
			list.SetHeaderItemSize (col, edges[col] - edges[col - 1]);
			list.SetHeaderItemSizeableFlag (col, false);
			list.SetHeaderItemStyle (col, DG::ListBox::Center, DG::ListBox::EndTruncate);
			list.SetTabFieldProperties (col, edges[col - 1], edges[col], DG::ListBox::Center,
										DG::ListBox::EndTruncate, false, true);
		}
		for (const auto& row : preview.rows) {
			if (!list.AppendItem ()) {
				apply.Disable ();
				summary.SetText (Text (ScanFailed));
				break;
			}
			const short index = list.GetItemCount ();
			list.SetTabItemText (index, 1, row.number);
			list.SetTabItemText (index, 2, row.size);
			list.SetTabItemText (index, 3, row.count);
		}
		list.EnableDraw ();
	}

	~ScheduleDialog () override
	{
		copy.Detach (*this);
		cancel.Detach (*this);
		apply.Detach (*this);
	}

	void ButtonClicked (const DG::ButtonClickEvent& event) override
	{
		if (event.GetSource () == &apply)
			PostCloseRequest (DG::ModalDialog::Accept);
		else if (event.GetSource () == &cancel)
			PostCloseRequest (DG::ModalDialog::Cancel);
		else if (event.GetSource () == &copy) {
			if (PC_CopyTextToClipboard (preview.Clipboard ()))
				copy.SetText (Text (Copied));
			else
				Show (Text (CopyFailed));
		}
	}
};

} // namespace

GSErrCode Do_CreateOpeningSchedule (void)
{
	// All floors are in the floor-plan database, regardless of the active view.
	API_DatabaseInfo saved = {};
	if (PC_GetCurrentDatabase (&saved) != NoError) {
		Show (Text (ScanFailed));
		return NoError;
	}
	const bool switchDatabase = saved.typeID != APIWind_FloorPlanID;
	if (switchDatabase) {
		API_DatabaseInfo plan = {};
		plan.typeID = APIWind_FloorPlanID;
		if (PC_ChangeCurrentDatabase (&plan) != NoError) {
			Show (Text (ScanFailed));
			return NoError;
		}
	}
	struct RestoreDatabase {
		API_DatabaseInfo* db;
		~RestoreDatabase () { if (db != nullptr) PC_ChangeCurrentDatabase (db); }
	} restore { switchDatabase ? &saved : nullptr };

	API_PropertyDefinition target;
	Preview preview;
	if (!FindTarget (target) || !Scan (target, preview))
		return NoError;
	if (ScheduleDialog (preview).Invoke () != DG::ModalDialog::Accept || preview.pending.empty ())
		return NoError;

	USize written = 0, failed = 0;
	const auto err = ACAPI_CallUndoableCommand (Text (Title), [&] () -> GSErrCode {
		for (const auto& change : preview.pending) {
			const API_Guid& guid = change.door.guid;
			API_Property property;
			// Do not overwrite text, undefined values or edits made since the preview.
			if (ACAPI_Element_GetPropertyValue (guid, target.guid, property) != NoError ||
				!HasNumber (property) || !SameNumber (change.door.previous, property.value.singleVariant.variant) ||
				!CanWriteNumber (guid, target.guid)) {
				++failed;
				continue;
			}
			property.isDefault = false;
			property.value.singleVariant.variant = change.next;
			if (ACAPI_Element_SetProperty (guid, property) == NoError)
				++written;
			else
				++failed;
		}
		return NoError;
	});
	if (err != NoError) {
		Show (Text (UndoError) + GS::UniString::Printf ("%d", (int) err));
		return err;
	}
	const USize unchanged = preview.included - preview.locked - static_cast<USize> (preview.pending.size ());
	Show (Text (Written) + Number (written) + "\n" + Text (AlreadyCorrect) + Number (unchanged) +
		"\n" + Text (ReadOnly) + Number (preview.locked) + "\n" + Text (Failed) + Number (failed) +
		"\n" + preview.Skipped ());
	return NoError;
}
