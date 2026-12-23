#include "ProjectCleanerLayouts.hpp"
#include "ProjectCleanerDimCommon.hpp"
#include "LayoutNames.hpp"
#include "DGModule.hpp"
#include "DGListBox.hpp"
#include "DGStaticItem.hpp"
#include "DGPopUp.hpp"
#include "LayoutCsvFile.hpp"
#include <commdlg.h>
#include <set>

namespace {

namespace Transfer = PC::Layouts;
using LayoutString = GS::UniString;
static_assert (API_UniLongNameLen == Transfer::MaxName + 1, "Layout name size changed");
using Transfer::MaxBytes;
using Transfer::ReadCsv;
using Transfer::WriteCsv;

enum Label {
	Title = 1, Root, BookFailed, NoLayouts, NoMasters, Id, Name, Folder, Number, Notice, Exists,
	Repeated, Selected, Count, Pick, FileFailed, ClipFailed, ReadFailed, BadCsv, BadName, BadCount,
	Empty, Line, Copied, Saved, MasterPrompt, Confirm, CreateLabel, CancelLabel, Warning, Created, Stopped,
	Reason, OpenPlan, MasterLabel, Duplicates, Ready, InvalidChoice, AllLayouts, MoveFailed, OrderUnknown,
	MoveCommand, ReadFailedAfterCreate, Millimetres, FormatUnavailable, FormatChanged, MasterMismatch, FormatCheckFailed
};

LayoutString LayoutText (Label id) { return PC_GetResString (32572, id); }
LayoutString Num (size_t value) { return LayoutString::Printf ("%lu", static_cast<unsigned long> (value)); }
void LayoutMessage (const LayoutString& msg, bool error = true)
{
	DGAlert (error ? DG_ERROR : DG_INFORMATION, LayoutText (Title), PC_FormatSafe (msg), LayoutString (), "OK");
}

std::wstring Wide (const LayoutString& value)
{
	std::wstring result;
	result.reserve (value.GetLength ());
	for (UIndex i = 0; i < value.GetLength (); ++i) result += static_cast<wchar_t> (value[i]);
	return result;
}

struct Subset {
	API_Guid guid;
	LayoutString path;
	size_t first, past;
};

struct Master {
	API_DatabaseUnId database;
	LayoutString name;
	Transfer::MasterFormat format = {};
	bool hasFormat = false;

	bool ReadFormat (Transfer::MasterFormat& result) const
	{
		API_LayoutInfo settings = {};
		auto id = database;
		const GSErrCode err = PC_GetLayoutSets (&settings, &id);
		delete settings.customData;
		if (err != NoError || !(settings.sizeX > 0) || !(settings.sizeY > 0)) return false;
		result = {settings.sizeX, settings.sizeY, settings.leftMargin, settings.topMargin,
				  settings.rightMargin, settings.bottomMargin, settings.showMasterBelow};
		return true;
	}

	LayoutString DisplayName () const
	{
		if (!hasFormat) return name;
		return name + " (" + PC_FormatMm (format.width) + " x " + PC_FormatMm (format.height) +
			LayoutText (Millimetres) + ")";
	}
};

struct Book {
	std::vector<Subset> folders;
	std::vector<Transfer::Sheet> sheets;
	std::vector<LayoutString> paths;
	std::vector<Master> masters;

	bool Visit (API_NavigatorItem parent, size_t folder, int depth)
	{
		if (depth > 64) return false;
		GS::Array<API_NavigatorItem> children;
		if (PC_Navigator_GetChildren (&parent, &children) != NoError) return false;
		for (const auto& item : children) {
			if (item.itemType == API_LayoutNavItem) {
				if (sheets.size () >= Transfer::MaxRows) return false;
				sheets.push_back ({Wide (LayoutString (item.uiId)), Wide (LayoutString (item.uName))});
				paths.push_back (folder == 0 ? LayoutString () : folders[folder].path);
			} else if (item.itemType == API_SubSetNavItem || item.itemType == API_FolderNavItem) {
				if (folders.size () >= Transfer::MaxRows) return false;
				LayoutString path = folder == 0 ? LayoutString () : folders[folder].path + " / ";
				path.Append (LayoutString (item.uName));
				const size_t index = folders.size ();
				folders.push_back ({item.guid, path, sheets.size (), sheets.size ()});
				if (!Visit (item, index, depth + 1)) return false;
			} else if (item.itemType == API_BookNavItem) {
				// On maps with a virtual root, layouts belong to the book below it.
				folders[folder].guid = item.guid;
				if (!Visit (item, folder, depth + 1)) return false;
			}
		}
		folders[folder].past = sheets.size ();
		return true;
	}

	bool Load ()
	{
		API_NavigatorSet set = {};
		set.mapId = API_LayoutMap;
		Int32 index = 0;
		if (PC_Navigator_GetSet (&set, &index) != NoError) return false;
		API_NavigatorItem root = {};
		root.mapId = API_LayoutMap;
		root.guid = set.rootGuid;
		folders.push_back ({set.rootGuid, LayoutText (Root), 0, 0});
		return Visit (root, 0, 0);
	}

	bool LoadMasters ()
	{
		GS::Array<API_DatabaseUnId> ids;
		if (PC_GetMasterLayoutDatabases (&ids) != NoError || ids.GetSize () >= Transfer::MaxRows) return false;
		for (const auto& id : ids) {
			API_DatabaseInfo db = {};
			db.databaseUnId = id;
			if (PC_GetDatabaseInfo (&db) != NoError) continue;
			Master master {id, LayoutString (db.name)};
			master.hasFormat = master.ReadFormat (master.format);
			masters.push_back (master);
		}
		return !masters.empty ();
	}
};

bool ChooseCsv (bool save, std::wstring& path)
{
	wchar_t file[MAX_PATH] = {};
	if (save) wcscpy_s (file, L"Layouts.csv");
	OPENFILENAMEW dialog = {};
	dialog.lStructSize = sizeof (dialog);
	dialog.hwndOwner = GetActiveWindow ();
	dialog.lpstrFilter = L"CSV UTF-8 (*.csv)\0*.csv\0";
	dialog.nFilterIndex = 1;
	dialog.lpstrDefExt = L"csv";
	dialog.lpstrFile = file;
	dialog.nMaxFile = MAX_PATH;
	dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY |
		(save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
	if (!(save ? GetSaveFileNameW (&dialog) : GetOpenFileNameW (&dialog))) {
		if (CommDlgExtendedError () != 0) LayoutMessage (LayoutText (FileFailed));
		return false;
	}
	path = file;
	return true;
}

bool ReadClipboard (std::wstring& data)
{
	if (!OpenClipboard (GetActiveWindow ())) return false;
	HANDLE handle = GetClipboardData (CF_UNICODETEXT);
	const auto size = handle == nullptr ? 0 : GlobalSize (handle);
	const wchar_t* buffer = size > 0 && size <= MaxBytes ? static_cast<const wchar_t*> (GlobalLock (handle)) : nullptr;
	bool ok = false;
	if (buffer != nullptr) {
		const size_t capacity = size / sizeof (wchar_t);
		const size_t length = wcsnlen (buffer, capacity);
		ok = length < capacity;
		if (ok) data.assign (buffer, length);
		GlobalUnlock (handle);
	}
	CloseClipboard ();
	return ok;
}

void Columns (DG::ListBox& list, bool exporting)
{
	list.SetTabFieldCount (3);
	list.SetHeaderSynchronState (false);
	list.SetHeaderItemCount (3);
	const short width = list.GetItemWidth ();
	const short edges[] = {0, static_cast<short> (exporting ? 76 : 50), static_cast<short> (width - (exporting ? 185 : 155)), width};
	const Label labels[] = {exporting ? Id : Number, Name, exporting ? Folder : Notice};
	for (short col = 1; col <= 3; ++col) {
		list.SetHeaderItemText (col, LayoutText (labels[col - 1]));
		list.SetHeaderItemSize (col, edges[col] - edges[col - 1]);
		list.SetHeaderItemSizeableFlag (col, false);
		list.SetTabFieldProperties (col, edges[col - 1], edges[col], DG::ListBox::Left, DG::ListBox::EndTruncate, false, true);
	}
}

void AddOption (DG::PopUp& menu, const LayoutString& value)
{
	menu.AppendItem ();
	menu.SetItemText (menu.GetItemCount (), value);
}

void Folders (DG::PopUp& menu, const Book& book, bool exporting)
{
	for (size_t i = 0; i < book.folders.size (); ++i) {
		const auto& folder = book.folders[i];
		const auto name = i == 0 && exporting ? LayoutText (AllLayouts) : folder.path;
		AddOption (menu, exporting ? name + " (" + Num (folder.past - folder.first) + ")" : name);
	}
	menu.SelectItem (1);
}


class ExportDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::ListBoxObserver {
	DG::Button save, close, copy, select, clear;
	DG::MultiSelListBox list;
	DG::PopUp folder;
	DG::LeftText summary;
	const Book& book;
	bool complete = true;

	void Update ()
	{
		const short count = list.GetSelectedCount ();
		save.SetStatus (complete && count > 0);
		copy.SetStatus (complete && count > 0);
		summary.SetText (complete ? LayoutText (Selected) + Num (count) : LayoutText (BookFailed));
	}

	void ListBoxSelectionChanged (const DG::ListBoxSelectionEvent&) override { Update (); }

	void ButtonClicked (const DG::ButtonClickEvent& event) override
	{
		const auto button = event.GetSource ();
		if (button == &close) {
			PostCloseRequest (DG::ModalDialog::Cancel);
			return;
		}
		if (button == &select || button == &clear) {
			list.DeselectItem (DG::ListBox::AllItems);
			const short index = folder.GetSelectedItem ();
			if (button == &select && index > 0) {
				const auto& range = book.folders[index - 1];
				GS::Array<short> rows;
				for (size_t i = range.first; i < range.past; ++i) rows.Push (static_cast<short> (i + 1));
				if (!rows.IsEmpty ()) list.SelectItems (rows);
			}
			Update ();
			return;
		}
		if (!complete || (button != &save && button != &copy)) return;
		std::vector<short> indices;
		for (short row : list.GetSelectedItems ()) indices.push_back (row);
		std::sort (indices.begin (), indices.end ());
		std::vector<Transfer::Sheet> selection;
		for (short row : indices) {
			const auto& sheet = book.sheets[row - 1];
			if (!Transfer::ValidName (sheet.name)) {
				LayoutMessage (LayoutText (BadName) + "\n" + LayoutText (Line) + Num (row));
				return;
			}
			selection.push_back (sheet);
		}
		if (selection.empty ()) { LayoutMessage (LayoutText (Pick)); return; }
		if (button == &save) {
			std::wstring path;
			if (!ChooseCsv (true, path)) return;
			if (!WriteCsv (path, Transfer::Serialize (selection, true))) { LayoutMessage (LayoutText (FileFailed)); return; }
		} else if (!PC_CopyTextToClipboard (LayoutString (Transfer::Serialize (selection, false).c_str ()))) {
			LayoutMessage (LayoutText (ClipFailed));
			return;
		}
		summary.SetText (LayoutText (button == &save ? Saved : Copied) + Num (selection.size ()));
	}

public:
	explicit ExportDialog (const Book& data) :
		DG::ModalDialog (ACAPI_GetOwnResModule (), 32630, ACAPI_GetOwnResModule ()),
		save (GetReference (), 1), close (GetReference (), 2), copy (GetReference (), 3),
		select (GetReference (), 6), clear (GetReference (), 7), list (GetReference (), 4),
		folder (GetReference (), 5), summary (GetReference (), 8), book (data)
	{
		Folders (folder, book, true);
		list.DisableDraw ();
		Columns (list, true);
		for (size_t i = 0; i < book.sheets.size (); ++i) {
			if (!list.AppendItem ()) { complete = false; break; }
			const short row = list.GetItemCount ();
			list.SetTabItemText (row, 1, LayoutString (book.sheets[i].id.c_str ()));
			list.SetTabItemText (row, 2, LayoutString (book.sheets[i].name.c_str ()));
			list.SetTabItemText (row, 3, book.paths[i]);
		}
		list.DeselectItem (DG::ListBox::AllItems);
		list.EnableDraw ();
		list.Attach (*this);
		for (auto* b : {&save, &close, &copy, &select, &clear}) b->Attach (*this);
		select.SetStatus (complete);
		Update ();
	}

	~ExportDialog () override
	{
		list.Detach (*this);
		for (auto* b : {&save, &close, &copy, &select, &clear}) b->Detach (*this);
	}
};

// Include subsets as possible previous siblings, but never master layouts,
// the master folder, or descendants of a nested subset.
GSErrCode ReadLevel (const API_Guid& parent, std::vector<API_Guid>& order)
{
	API_NavigatorItem node = {};
	node.guid = parent;
	node.mapId = API_LayoutMap;
	GS::Array<API_NavigatorItem> children;
	const GSErrCode err = PC_Navigator_GetChildren (&node, &children);
	if (err != NoError) return err;
	order.clear ();
	for (const auto& item : children) {
		if (item.itemType == API_LayoutNavItem || item.itemType == API_SubSetNavItem || item.itemType == API_FolderNavItem)
			order.push_back (item.guid);
	}
	return NoError;
}

struct Plan {
	std::vector<std::wstring> names;
	size_t folder = 0, master = 0;
	bool confirmed = false;
};

class ImportDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::PopUpObserver {
	DG::Button create, cancel, open, paste;
	DG::SingleSelListBox list;
	DG::PopUp folder, master;
	DG::LeftText summary;
	const Book& book;
	Plan& plan;

	bool ValidSelection () const
	{
		return !plan.names.empty () && folder.GetSelectedItem () > 0 && master.GetSelectedItem () > 1;
	}

	void PopUpChanged (const DG::PopUpChangeEvent&) override { create.SetStatus (ValidSelection ()); }

	void LoadSource (bool csv)
	{
		std::wstring data;
		if (csv) {
			std::wstring path;
			if (!ChooseCsv (false, path)) return;
			if (!ReadCsv (path, data)) { LayoutMessage (LayoutText (ReadFailed)); return; }
		} else if (!ReadClipboard (data)) { LayoutMessage (LayoutText (ClipFailed)); return; }

		auto parsed = Transfer::Parse (data, csv);
		if (parsed.error != Transfer::Error::None) {
			Label message = BadCsv;
			if (parsed.error == Transfer::Error::Empty) message = Empty;
			if (parsed.error == Transfer::Error::Name) message = BadName;
			if (parsed.error == Transfer::Error::Count) message = BadCount;
			LayoutMessage (message == Empty ? LayoutText (message) : LayoutText (Line) + Num (parsed.line) + ". " + LayoutText (message));
			return;
		}
		std::set<std::wstring> existing, seen;
		for (const auto& sheet : book.sheets) existing.insert (sheet.name);
		size_t duplicates = 0;
		list.DisableDraw ();
		list.DeleteItem (DG::ListBox::AllItems);
		for (const auto& name : parsed.names) {
			if (!list.AppendItem ()) break;
			const short row = list.GetItemCount ();
			list.SetTabItemText (row, 1, Num (row));
			list.SetTabItemText (row, 2, LayoutString (name.c_str ()));
			const bool repeated = !seen.insert (name).second;
			if (repeated || existing.count (name)) {
				list.SetTabItemText (row, 3, LayoutText (repeated ? Repeated : Exists));
				++duplicates;
			}
		}
		list.EnableDraw ();
		if (static_cast<size_t> (list.GetItemCount ()) != parsed.names.size ()) {
			plan.names.clear ();
			create.Disable ();
			summary.SetText (LayoutText (BookFailed));
			return;
		}
		plan.names = std::move (parsed.names);
		summary.SetText (LayoutText (Count) + Num (plan.names.size ()) + LayoutText (Duplicates) + Num (duplicates));
		create.SetStatus (ValidSelection ());
	}

	void ButtonClicked (const DG::ButtonClickEvent& event) override
	{
		const auto button = event.GetSource ();
		if (button == &cancel) PostCloseRequest (DG::ModalDialog::Cancel);
		else if (button == &open || button == &paste) LoadSource (button == &open);
		else if (button == &create) {
			if (!ValidSelection ()) { LayoutMessage (LayoutText (InvalidChoice)); return; }
			plan.folder = folder.GetSelectedItem () - 1;
			plan.master = master.GetSelectedItem () - 2;
			const auto& selectedMaster = book.masters[plan.master];
			LayoutString details = LayoutText (Count) + Num (plan.names.size ()) + "\n" +
				LayoutText (Folder) + ": " + book.folders[plan.folder].path + "\n" +
				LayoutText (MasterLabel) + ": " + selectedMaster.DisplayName ();
			if (!selectedMaster.hasFormat) details.Append ("\n" + LayoutText (FormatUnavailable));
			details.Append ("\n\n" + LayoutText (Warning));
			if (DGAlert (DG_WARNING, LayoutText (Title), LayoutText (Confirm), PC_FormatSafe (details),
						 LayoutText (CreateLabel), LayoutText (CancelLabel)) == 1) {
				plan.confirmed = true;
				PostCloseRequest (DG::ModalDialog::Accept);
			}
		}
	}

public:
	ImportDialog (const Book& data, Plan& output) :
		DG::ModalDialog (ACAPI_GetOwnResModule (), 32631, ACAPI_GetOwnResModule ()),
		create (GetReference (), 1), cancel (GetReference (), 2), open (GetReference (), 3),
		paste (GetReference (), 4), list (GetReference (), 5), folder (GetReference (), 6),
		master (GetReference (), 7), summary (GetReference (), 8), book (data), plan (output)
	{
		Columns (list, false);
		Folders (folder, book, false);
		AddOption (master, LayoutText (MasterPrompt));
		for (const auto& item : book.masters) AddOption (master, item.DisplayName ());
		master.SelectItem (book.masters.size () == 1 ? 2 : 1);
		summary.SetText (LayoutText (Ready));
		create.Disable ();
		for (auto* b : {&create, &cancel, &open, &paste}) b->Attach (*this);
		master.Attach (*this);
		folder.Attach (*this);
	}

	~ImportDialog () override
	{
		for (auto* b : {&create, &cancel, &open, &paste}) b->Detach (*this);
		master.Detach (*this);
		folder.Detach (*this);
	}
};

} // namespace

GSErrCode Do_ExportLayoutNames ()
{
	Book book;
	if (!book.Load ()) LayoutMessage (LayoutText (BookFailed));
	else if (book.sheets.empty ()) LayoutMessage (LayoutText (NoLayouts), false);
	else ExportDialog (book).Invoke ();
	return NoError;
}

GSErrCode Do_ImportLayoutNames ()
{
	Book book;
	if (!book.Load ()) { LayoutMessage (LayoutText (BookFailed)); return NoError; }
	if (!book.LoadMasters ()) { LayoutMessage (LayoutText (NoMasters)); return NoError; }
	Plan plan;
	if (ImportDialog (book, plan).Invoke () != DG::ModalDialog::Accept || !plan.confirmed || plan.names.empty ())
		return NoError;

	// Database creation must run outside an undo session. Stop on the
	// first failure; never rename or delete anything to roll back a batch.
	const API_Guid destination = book.folders[plan.folder].guid;
	const Master& master = book.masters[plan.master];
	std::vector<API_Guid> expected, current;
	if (ReadLevel (destination, expected) != NoError) {
		LayoutMessage (LayoutText (BookFailed));
		return NoError;
	}
	size_t done = 0;
	for (const auto& name : plan.names) {
		API_DatabaseInfo sheet = {};
		sheet.typeID = APIWind_LayoutID;
		sheet.masterLayoutUnId = master.database;
		GS::ucscpy (sheet.name, name.c_str ());
		const GSErrCode err = PC_CreateLayoutAfter (&sheet, destination, expected.empty () ? nullptr : &expected.back ());
		if (err != NoError) {
			LayoutString details = LayoutText (Created) + Num (done) + "\n" + LayoutText (Stopped) + Num (done + 1) +
				" - " + LayoutString (name.c_str ()) + "\n" + LayoutText (Reason) + LayoutString::Printf ("%d", static_cast<int> (err));
			if (err == APIERR_NOPLAN) details.Append ("\n" + LayoutText (OpenPlan));
			LayoutMessage (details);
			return NoError;
		}
		++done;
		// Read back the master without ever applying settings to it. Do not
		// continue a batch if a formerly readable format can no longer be verified.
		if (master.hasFormat) {
			Transfer::MasterFormat actual = {};
			const bool readable = master.ReadFormat (actual);
			if (!readable || !master.format.Matches (actual)) {
				LayoutMessage (LayoutText (Created) + Num (done) + "\n" + master.DisplayName () + "\n" +
							   LayoutText (readable ? FormatChanged : FormatCheckFailed));
				return NoError;
			}
		}
		API_DatabaseInfo created = {};
		created.databaseUnId = sheet.databaseUnId;
		if (created.databaseUnId.elemSetId == APINULLGuid || PC_GetDatabaseInfo (&created) != NoError ||
			created.masterLayoutUnId.elemSetId != master.database.elemSetId) {
			LayoutMessage (LayoutText (Created) + Num (done) + "\n" + LayoutText (MasterMismatch) + "\n" + LayoutString (name.c_str ()));
			return NoError;
		}
		Label problem = ReadFailedAfterCreate;
		GSErrCode positionError = ReadLevel (destination, current);
		if (positionError != NoError || !Transfer::AppendCreatedLayout (expected, current,
			[&] (const API_Guid& added, const API_Guid& previous) {
				// AC26 requires an undo scope for positioning (APIERR_NEEDSUNDOSCOPE),
				// whereas creating a layout inside one is refused.
				problem = MoveFailed;
				positionError = ACAPI_CallUndoableCommand (LayoutText (MoveCommand), [&] () -> GSErrCode {
					return PC_MoveLayoutAfter (added, destination, previous);
				});
				if (positionError != NoError && positionError != APIERR_UNDOEMPTY) return false;

				// Verify after the scope closes, even if Archicad recorded no undo step.
				// Do not create another layout while the current position is uncertain.
				problem = OrderUnknown;
				std::vector<API_Guid> actual;
				const auto readError = ReadLevel (destination, actual);
				if (readError != NoError) positionError = readError;
				return readError == NoError && Transfer::IsAppended (expected, actual, added);
			})) {
			LayoutString details = LayoutText (Created) + Num (done) + "\n" + LayoutText (problem) +
				"\n" + LayoutText (Line) + Num (done) + " - " + LayoutString (name.c_str ());
			if (positionError != NoError)
				details.Append ("\n" + LayoutText (Reason) + LayoutString::Printf ("%d", static_cast<int> (positionError)));
			LayoutMessage (details);
			return NoError;
		}
	}
	LayoutMessage (LayoutText (Created) + Num (done), false);
	return NoError;
}
