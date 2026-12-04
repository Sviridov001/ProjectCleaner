// *****************************************************************************
// Project Cleaner - Add-On for ArchiCAD 26 / 28
// Scan and delete unused views in the View Map
// *****************************************************************************

#include	"APIEnvir.h"
#include	"ACAPinc.h"
#include	"APIdefs_Navigator.h"
#include	"APIdefs_LibraryParts.h"
#include	"DG.h"

#include	"Folder.hpp"
#include	"Name.hpp"

#include	<functional>
#include	<cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include	"Windows.h"

#include	"ProjectCleanerPalette.hpp"
#include	"ProjectCleanerCompat.hpp"
#include	"ProjectCleanerUpdater.hpp"
#include	"ProjectCleanerVersion.h"
#include	"DGModule.hpp"

// =============================================================================
// Resource IDs
// =============================================================================

#define MENU_RES_CLEANUP	32500	// "Очистка проекта"
#define MENU_RES_ANALYSIS	32510	// "Анализ выделения"
#define MENU_RES_CREATE		32520	// "Создание из штриховок"
#define MENU_RES_DIMS		32530	// "Размеры стен"
#define MENU_RES_SERVICE	32540	// "Сервис"

#define PROMPT_RES_CLEANUP	32502
#define PROMPT_RES_ANALYSIS	32511
#define PROMPT_RES_CREATE	32521
#define PROMPT_RES_DIMS		32531
#define PROMPT_RES_SERVICE	32541

#define STR_RES_ADDON_INFO	32000
#define STR_RES_REPORT		32501

// Report strings (STR# 32501)
#define RS_SCAN_TITLE		1	// scan finished title
#define RS_TOTAL_VIEWS		2	// "Total views: "
#define RS_UNUSED_COUNT		3	// "Unused views: "
#define RS_LIST_HEADER		4	// "Candidates:"
#define RS_NO_PROBLEM		5	// "No unused views found."
#define RS_ABOUT_BODY		6	// about text
#define RS_DELETE_TITLE		7	// delete confirmation title
#define RS_DELETE_COUNT		8	// "Views to delete: "
#define RS_DELETE_WARNING	9	// irreversibility warning
#define RS_DELETE_BUTTON	10	// "Delete"
#define RS_CANCEL_BUTTON	11	// "Cancel"
#define RS_DELETED_COUNT	12	// "Deleted views: "
#define RS_DELETE_ERRORS	13	// "Failed to delete: "
#define RS_NOTHING_DELETE	14	// "Nothing to delete."
#define RS_LIB_TITLE		15	// library scan finished title
#define RS_LIB_TOTAL		16	// "Total library parts: "
#define RS_LIB_EMBEDDED		17	// "Embedded library parts: "
#define RS_LIB_UNUSED		18	// "Unused embedded parts: "
#define RS_LIB_LIST_HEADER	19	// "List:"
#define RS_LIB_NONE			20	// "No unused embedded parts."
#define RS_LIB_WARNING		21	// indirect usage warning
#define RS_LIB_NO_LIBRARY	22	// "No embedded library in this project."
#define RS_LIBDEL_TITLE		23	// library delete confirmation title
#define RS_LIBDEL_COUNT		24	// "Parts to delete: "
#define RS_LIBDEL_WARNING	25	// irreversibility + indirect usage warning
#define RS_LIBDEL_KEEP		26	// "Delete (keep .gsm files)"
#define RS_LIBDEL_FULL		27	// "Delete completely"
#define RS_LIBDEL_DELETED	29	// "Deleted parts: "
#define RS_LIBDEL_ERRORS	30	// "Failed to delete: "
#define RS_LIBDEL_NOTHING	31	// "Nothing to delete."
#define RS_LIBDEL_KEPT		32	// ".gsm files kept on disk."
#define RS_FOLDERS_DELETED	46	// "Empty folders deleted: "
#define RS_HATCH_TITLE		47	// hatch area report title
#define RS_HATCH_NO_SEL		48	// "No hatches selected."
#define RS_HATCH_TYPE_0		49	// "Drafting"
#define RS_HATCH_TYPE_1		50	// "Cut"
#define RS_HATCH_TYPE_2		51	// "Cover"
#define RS_HATCH_PEN		52	// "Pen "
#define RS_HATCH_COUNT		53	// "Count"
#define RS_HATCH_AREA		54	// "Area, m²"
#define RS_HATCH_TOTAL		55	// "TOTAL"
#define RS_LINE_TITLE		56	// line length report title
#define RS_LINE_NO_SEL		57	// "No lines selected."
#define RS_LINE_COUNT		58	// "elements: "
#define RS_LINE_LENGTH		59	// "length, m"
#define RS_LAYER_TITLE		60	// layer scan title
#define RS_LAYER_TOTAL		61	// "Total layers: "
#define RS_LAYER_UNUSED		62	// "Unused layers: "
#define RS_LAYER_LIST		63	// "Candidates:"
#define RS_LAYER_NONE		64	// "No unused layers found."
#define RS_LAYER_HIDDEN		65	// " (hidden)"
#define RS_LAYER_LOCKED		66	// " (locked)"
#define RS_LAYER_WARNING	67	// deletion warning
#define RS_LAYERDEL_TITLE	68	// delete confirmation title
#define RS_LAYERDEL_COUNT	69	// "Layers to delete: "
#define RS_LAYERDEL_DONE	70	// "Deleted layers: "
#define RS_LAYERDEL_FAIL	71	// "Failed to delete: "
#define RS_LAYERDEL_NOTHING	72	// "Nothing to delete."
#define RS_STAT_TITLE		73	// statistics title
#define RS_STAT_TOTAL		74	// "Total elements: "
#define RS_STAT_BY_TYPE		75	// "By type:"
#define RS_STAT_LAYERS		76	// "Layers: "
#define RS_LAYERDEL_RENAME	77	// rename title
#define RS_LAYERDEL_RENAMED	78	// "Renamed layers: "
#define RS_LAYERDEL_RENFAIL	79	// "Failed to rename: "
#define RS_LAYER_PROMPT_MSG	80	// "Add _null_ prefix?"
#define RS_LAYER_PROMPT_YES	81	// "Add prefix"
#define RS_LAYER_PROMPT_NO	82	// "No, report only"
#define RS_ZONE_TITLE		83	// zone creation report title
#define RS_ZONE_NO_SEL		84	// "No hatches selected."
#define RS_ZONE_CREATED		85	// "Created zones: "
#define RS_ZONE_FAIL		86	// "Failed to create: "
#define RS_MASTER_TITLE		87	// master layout scan title
#define RS_MASTER_TOTAL		88	// "Total master layouts: "
#define RS_MASTER_UNUSED	89	// "Unused master layouts: "
#define RS_MASTER_LIST		90	// "Candidates for renaming:"
#define RS_MASTER_NONE		91	// "No unused master layouts found."
#define RS_MASTER_PROMPT_MSG	92	// "Add _null_ prefix?"
#define RS_MASTER_PROMPT_YES	93	// "Add prefix"
#define RS_MASTER_PROMPT_NO	94	// "No, report only"
#define RS_MASTER_RENAME_TITLE	95	// rename title
#define RS_MASTER_RENAMED	96	// "Renamed master layouts: "
#define RS_MASTER_RENFAIL	97	// "Failed to rename: "
#define RS_SLAB_TITLE		98	// slab creation report title
#define RS_SLAB_NO_SEL		99	// "No hatches selected."
#define RS_SLAB_CREATED		100	// "Created slabs: "
#define RS_SLAB_FAIL		101	// "Failed to create: "
#define RS_DIMCHAIN_TITLE	102	// dimension chain report title
#define RS_DIMCHAIN_NO_SEL	103	// "No walls selected."
#define RS_DIMCHAIN_CREATED	104	// "Created chains: "
#define RS_DIMCHAIN_SKIPPED	105	// "Skipped (curved/no openings): "
#define RS_WALLCHAIN_TITLE	106	// wall thickness chain title
#define RS_WALLCHAIN_NO_SEL	107	// "No parallel walls selected."
#define RS_WALLCHAIN_CREATED	108	// "Created chains: "
#define RS_WALLCHAIN_SKIPPED	109	// "Skipped (non-parallel/curved): "
#define RS_WALLCHAIN_PROMPT	110	// "Place the dimension line:"
#define RS_WALLCHAIN_FAIL	111	// "Failed to create dimension, error code: "
#define RS_WALLCHAIN_NOASSOC	112	// "Warning: wall face association was not verified."
#define RS_MEASURE_EMPTY_SEL	113	// "Nothing is selected."
#define RS_MEASURE_WRONG_WINDOW	114	// "Measurement works on the floor plan, ..."
#define RS_HATCH_ONLY_MODEL	115	// "Only model parts / drawings are selected, no drawn hatches."
#define RS_LINE_ONLY_MODEL	116	// "Only model parts / drawings are selected, no drawn lines."
#define RS_WALL_VOLUME_TITLE	117	// wall volume report title
#define RS_WALL_VOLUME_NO_SEL	118	// "No walls selected."
#define RS_WALL_VOLUME_WRONG_WINDOW	119	// "Volume works on floor plan and 3D."
#define RS_WALL_VOLUME		120	// "Volume, m?"
#define RS_SCAN_MORE_PREFIX	121	// "... and N more"
#define RS_SCAN_CLIPBOARD_NOTE	122	// "Full list copied to clipboard."
#define RS_TBL_NUM			123	// "#"
#define RS_TBL_NAME			124	// "Name"
#define RS_TBL_YES			125	// "Yes"
#define RS_TBL_NO			126	// "No"
#define RS_TBL_LAYER_NAME	127	// "Layer name"
#define RS_TBL_HIDDEN		128	// "Hidden"
#define RS_TBL_LOCKED		129	// "Locked"
#define RS_TBL_VIEW_ID		130	// "ID"
#define RS_TBL_VIEW_NAME	131	// "View name"
#define RS_TBL_TYPE			132	// "Type"
#define RS_TBL_FOLDER		133	// "Folder"
#define RS_VIEWTYPE_STORY	134
#define RS_VIEWTYPE_SECTION	135
#define RS_VIEWTYPE_ELEVATION	136
#define RS_VIEWTYPE_INTELEV	137
#define RS_VIEWTYPE_DETAIL	138
#define RS_VIEWTYPE_WORKSHEET	139
#define RS_VIEWTYPE_3DDOC	140
#define RS_VIEWTYPE_PERSPECTIVE	141
#define RS_VIEWTYPE_AXONOMETRY	142
#define RS_VIEWTYPE_CAMERA	143
#define RS_VIEWTYPE_SCHEDULE	144
#define RS_VIEWTYPE_LIST	145
#define RS_VIEWTYPE_OTHER	146
#define RS_TBL_LIB_NAME		147	// "Part name"
#define RS_TBL_LIB_PATH		148	// "Library path"
#define RS_LIBTYPE_OBJECT	149
#define RS_LIBTYPE_WINDOW	150
#define RS_LIBTYPE_DOOR		151
#define RS_LIBTYPE_LAMP		152
#define RS_LIBTYPE_ZONE		153
#define RS_LIBTYPE_LABEL	154
#define RS_LIBTYPE_MACRO	155
#define RS_LIBTYPE_SKYLIGHT	156
#define RS_LIBTYPE_OPENING	157
#define RS_LIBTYPE_PICT		158
#define RS_LIBTYPE_OTHER	159
#define RS_TBL_MASTER_NAME	160	// "Master layout name"
#define RS_TBL_WIDTH_MM		161	// "Width, mm"
#define RS_TBL_HEIGHT_MM	162	// "Height, mm"
#define RS_DOORPIER_TITLE	181	// door piers dimensioning title
#define RS_DOORPIER_NO_SEL	182	// "No doors selected."
#define RS_DOORPIER_CREATED	183	// "Created pier dimensions: "
#define RS_DOORPIER_SKIPPED	184	// "Skipped doors (non-straight walls / wrong story): "
#define RS_DOORPIER_NONE	185	// "No abutting walls found near selected doors."

static const UInt32 kMaxScanReportItems = 10;

// =============================================================================
// Resource helpers
// =============================================================================

static GS::UniString	GetResString (Int32 resId, Int32 stringIndex)
{
	GS::UniString result;
	RSGetIndString (&result, resId, stringIndex, ACAPI_GetOwnResModule ());
	return result;
}

static void AppendNumber (GS::UniString& target, UIndex number)
{
	target.Append (GS::UniString::Printf ("%lu", (unsigned long) number));
}

// ACAPI_WriteReport treats the first argument as a printf-style format string,
// so any '%' inside the message text must be escaped.
static GS::UniString	FormatSafe (const GS::UniString& text)
{
	GS::UniString result = text;
	result.ReplaceAll ("%", "%%");
	return result;
}

static GS::UniString	SanitizeTsvCell (const GS::UniString& value)
{
	GS::UniString result = value;
	result.ReplaceAll ("\t", " ");
	result.ReplaceAll ("\r", " ");
	result.ReplaceAll ("\n", " ");
	return result;
}

static void	AppendTsvRow (GS::UniString& target, const GS::Array<GS::UniString>& cells)
{
	if (!target.IsEmpty ())
		target.Append ("\r\n");

	for (UIndex i = 0; i < cells.GetSize (); i++) {
		if (i > 0)
			target.Append ("\t");
		target.Append (SanitizeTsvCell (cells[i]));
	}
}

static void	AppendCompactPreviewList (GS::UniString& report,
									  const GS::UniString& listHeader,
									  const GS::Array<GS::UniString>& displayLines,
									  UInt32 totalCount)
{
	report.Append ("\n\n");
	report.Append (listHeader);

	const UInt32 previewCount = displayLines.GetSize ();
	const UInt32 limit = (previewCount < kMaxScanReportItems) ? previewCount : kMaxScanReportItems;
	for (UIndex i = 0; i < limit; i++) {
		report.Append ("\n- ");
		report.Append (displayLines[i]);
	}

	if (totalCount > kMaxScanReportItems) {
		report.Append ("\n");
		report.Append (GetResString (STR_RES_REPORT, RS_SCAN_MORE_PREFIX));
		AppendNumber (report, totalCount - kMaxScanReportItems);
	}
}

static GS::UniString	FormatMm (double val)
{
	const double rounded = floor (val + 0.5);
	if (fabs (val - rounded) < 0.05)
		return GS::UniString::Printf ("%.0f", rounded);
	return GS::UniString::Printf ("%.1f", val);
}

// Forward declarations: helpers are defined after the commands that use them
static void	CopyTextToClipboard (const GS::UniString& text);
static void	ShowInfoAlert (const GS::UniString& text);
static bool	IsMeasurementDatabaseType (API_WindowTypeID typeID);
static bool	IsWallVolumeWindowActive (API_WindowTypeID typeID);
static GS::UniString	GetWallStructureName (const API_WallType& wall);
static GS::UniString	GetFillName (API_AttributeIndex fillInd);
static GS::UniString	GetLineTypeName (API_AttributeIndex ltypeInd);
static API_ElemTypeID	GetElementTypeID (const API_Guid& guid);
static GSErrCode	GetMeasurementMemo (const API_Guid& guid, API_ElementMemo* memo);
static bool		IsModelOrDrawingPart (API_ElemTypeID typeID);
static void		DisposeSelectionInfo (API_SelectionInfo& selInfo);
static double	CalcPolygonArea (const API_HatchType& hatch, const API_ElementMemo& memo, GS::UniString* debugOut);

// =============================================================================
// Navigator tree helpers
// =============================================================================

static bool	GetMapRootItem (API_NavigatorMapID mapId, API_NavigatorItem* rootItem)
{
	API_NavigatorSet set;
	BNZeroMemory (&set, sizeof (API_NavigatorSet));
	set.mapId = mapId;

	Int32 setIndex = 0;
	if (PC_Navigator_GetSet (&set, &setIndex) != NoError)
		return false;

	BNZeroMemory (rootItem, sizeof (API_NavigatorItem));
	rootItem->guid = set.rootGuid;
	rootItem->mapId = mapId;
	return true;
}

static GSErrCode	CollectNavigatorItems (const API_NavigatorItem& parent, Int32 depth,
										   const GS::UniString& currentFolder,
										   GS::Array<API_NavigatorItem>* outItems,
										   GS::Array<GS::UniString>* outFolders = nullptr)
{
	if (depth > 64 || outItems == nullptr)
		return NoError;

	GS::Array<API_NavigatorItem> children;
	API_NavigatorItem parentCopy = parent;

	GSErrCode err = PC_Navigator_GetChildren (&parentCopy, &children);
	if (err != NoError)
		return err;

	for (const API_NavigatorItem& child : children) {
		outItems->Push (child);
		if (outFolders != nullptr)
			outFolders->Push (currentFolder);

		GS::UniString nextFolder = currentFolder;
		if (child.itemType == API_FolderNavItem || child.itemType == API_CameraSetNavItem) {
			GS::UniString childName (child.uName);
			if (!childName.IsEmpty ()) {
				if (!nextFolder.IsEmpty ())
					nextFolder.Append (" / ");
				nextFolder.Append (childName);
			}
		}

		GSErrCode childErr = CollectNavigatorItems (child, depth + 1, nextFolder, outItems, outFolders);
		if (childErr != NoError)
			return childErr;
	}
	return NoError;
}

// =============================================================================
// Core scan: views of the Public View Map that are not referenced
// by any drawing placed in the Layout Book
// =============================================================================

struct UnusedViewInfo {
	API_NavigatorItem	item;
	GS::UniString		folder;
};

static GS::UniString	GetViewTypeName (API_NavigatorItemTypeID itemType)
{
	switch (itemType) {
		case API_StoryNavItem:				return GetResString (STR_RES_REPORT, RS_VIEWTYPE_STORY);
		case API_SectionNavItem:			return GetResString (STR_RES_REPORT, RS_VIEWTYPE_SECTION);
		case API_ElevationNavItem:			return GetResString (STR_RES_REPORT, RS_VIEWTYPE_ELEVATION);
		case API_InteriorElevationNavItem:	return GetResString (STR_RES_REPORT, RS_VIEWTYPE_INTELEV);
		case API_DetailDrawingNavItem:		return GetResString (STR_RES_REPORT, RS_VIEWTYPE_DETAIL);
		case API_WorksheetDrawingNavItem:	return GetResString (STR_RES_REPORT, RS_VIEWTYPE_WORKSHEET);
		case API_DocumentFrom3DNavItem:		return GetResString (STR_RES_REPORT, RS_VIEWTYPE_3DDOC);
		case API_PerspectiveNavItem:		return GetResString (STR_RES_REPORT, RS_VIEWTYPE_PERSPECTIVE);
		case API_AxonometryNavItem:			return GetResString (STR_RES_REPORT, RS_VIEWTYPE_AXONOMETRY);
		case API_CameraNavItem:
		case API_CameraSetNavItem:			return GetResString (STR_RES_REPORT, RS_VIEWTYPE_CAMERA);
		case API_ScheduleNavItem:			return GetResString (STR_RES_REPORT, RS_VIEWTYPE_SCHEDULE);
		case API_ListNavItem:
		case API_TextListNavItem:			return GetResString (STR_RES_REPORT, RS_VIEWTYPE_LIST);
		default:							return GetResString (STR_RES_REPORT, RS_VIEWTYPE_OTHER);
	}
}

static GSErrCode	ScanUnusedViews (UIndex* totalViews, GS::Array<UnusedViewInfo>* unusedViews)
{
	// 1. Collect all items of the Public View Map
	GS::Array<API_NavigatorItem> viewModelItems;
	GS::Array<GS::UniString> viewFolders;
	{
		API_NavigatorItem root;
		if (!GetMapRootItem (API_PublicViewMap, &root))
			return Error;
		GSErrCode err = CollectNavigatorItems (root, 0, GS::UniString (), &viewModelItems, &viewFolders);
		if (err != NoError)
			return err;
	}

	// 2. Collect GUIDs referenced from the Layout Book (placed drawings)
	GS::Array<API_Guid> usedGuids;
	{
		GS::Array<API_NavigatorItem> layoutItems;
		API_NavigatorItem root;
		if (!GetMapRootItem (API_LayoutMap, &root))
			return Error;
		GSErrCode err = CollectNavigatorItems (root, 0, GS::UniString (), &layoutItems);
		if (err != NoError)
			return err;

		for (const API_NavigatorItem& item : layoutItems) {
			if (item.itemType == API_DrawingNavItem && item.sourceGuid != APINULLGuid)
				usedGuids.Push (item.sourceGuid);
		}
	}

	// 3. Views that are not referenced anywhere = cleanup candidates
	*totalViews = 0;
	unusedViews->Clear ();
	for (UIndex i = 0; i < viewModelItems.GetSize (); i++) {
		const API_NavigatorItem& item = viewModelItems[i];
		if (item.itemType == API_FolderNavItem)
			continue;
		(*totalViews)++;
		if (!usedGuids.Contains (item.guid))
			unusedViews->Push ({ item, viewFolders[i] });
	}
	return NoError;
}

// =============================================================================
// Embedded library scanner
// =============================================================================

static void	AddUsedLibInd (GS::HashSet<Int32>& usedLibInds, Int32 libInd)
{
	if (libInd > 0)
		usedLibInds.Add (libInd);
}

static void	AddUsedMarkerLibInd (GS::HashSet<Int32>& usedLibInds, const API_Guid& markerGuid)
{
	if (markerGuid == APINULLGuid)
		return;
	API_Element mk = {};
	mk.header.guid = markerGuid;
	if (ACAPI_Element_Get (&mk) == NoError && mk.header.type == API_ObjectID)
		AddUsedLibInd (usedLibInds, mk.object.libInd);
}

static void	CollectElementsOfType (API_ElemTypeID elemType,
								   const std::function<void (const API_Element&)>& onElem)
{
	GS::Array<API_Guid> elemList;
	if (ACAPI_Element_GetElemList (elemType, &elemList) != NoError)
		return;

	for (const API_Guid& elemGuid : elemList) {
		API_Element element = {};
		element.header.guid = elemGuid;
		if (ACAPI_Element_Get (&element) == NoError)
			onElem (element);
	}
}

static void	CollectUsedCurtainWallLibInds (GS::HashSet<Int32>& usedLibInds)
{
	CollectElementsOfType (API_CurtainWallID, [&] (const API_Element& cwElem) {
		AddUsedLibInd (usedLibInds, cwElem.curtainWall.cornerFrameData.libInd);
		AddUsedLibInd (usedLibInds, cwElem.curtainWall.boundaryFrameData.libInd);
		AddUsedLibInd (usedLibInds, cwElem.curtainWall.junctionData.libInd);
		AddUsedLibInd (usedLibInds, cwElem.curtainWall.accessoryData.libInd);

		API_ElementMemo memo = {};
		if (ACAPI_Element_GetMemo (cwElem.header.guid, &memo) == NoError) {
			if (memo.cWallFrames != nullptr) {
				for (UInt32 i = 0; i < cwElem.curtainWall.nFrames; i++)
					AddUsedLibInd (usedLibInds, memo.cWallFrames[i].libInd);
			}
			if (memo.cWallFrameDefaults != nullptr) {
				for (UInt32 i = 0; i < cwElem.curtainWall.nFrameDefaults; i++)
					AddUsedLibInd (usedLibInds, memo.cWallFrameDefaults[i].libInd);
			}
			if (memo.cWallPanels != nullptr) {
				for (UInt32 i = 0; i < cwElem.curtainWall.nPanels; i++) {
					if (!memo.cWallPanels[i].hidden && memo.cWallPanels[i].hasSymbol)
						AddUsedLibInd (usedLibInds, memo.cWallPanels[i].libInd);
				}
			}
			if (memo.cWallPanelDefaults != nullptr) {
				for (UInt32 i = 0; i < cwElem.curtainWall.nPanelDefaults; i++)
					AddUsedLibInd (usedLibInds, memo.cWallPanelDefaults[i].libInd);
			}
			if (memo.cWallJunctions != nullptr) {
				for (UInt32 i = 0; i < cwElem.curtainWall.nJunctions; i++)
					AddUsedLibInd (usedLibInds, memo.cWallJunctions[i].libInd);
			}
			if (memo.cWallAccessories != nullptr) {
				for (UInt32 i = 0; i < cwElem.curtainWall.nAccessories; i++)
					AddUsedLibInd (usedLibInds, memo.cWallAccessories[i].libInd);
			}
			ACAPI_DisposeElemMemoHdls (&memo);
		}
	});
}

static void	CollectUsedLibIndsInCurrentDatabase (bool isModelDb, GS::HashSet<Int32>& usedLibInds)
{
	CollectElementsOfType (API_ObjectID,	[&] (const API_Element& e) { AddUsedLibInd (usedLibInds, e.object.libInd); });
	CollectElementsOfType (API_LampID,		[&] (const API_Element& e) { AddUsedLibInd (usedLibInds, e.lamp.libInd); });
	CollectElementsOfType (API_LabelID,		[&] (const API_Element& e) {
		if (e.label.labelClass == APILblClass_Symbol)
			AddUsedLibInd (usedLibInds, e.label.u.symbol.libInd);
	});
	CollectElementsOfType (API_DrawingID,	[&] (const API_Element& e) { AddUsedLibInd (usedLibInds, e.drawing.title.libInd); });
	CollectElementsOfType (API_DetailID,	[&] (const API_Element& e) { AddUsedMarkerLibInd (usedLibInds, e.detail.markId); });
	CollectElementsOfType (API_WorksheetID,	[&] (const API_Element& e) { AddUsedMarkerLibInd (usedLibInds, e.worksheet.markId); });
	CollectElementsOfType (API_ChangeMarkerID, [&] (const API_Element& e) { AddUsedMarkerLibInd (usedLibInds, e.changeMarker.markerGuid); });

	if (!isModelDb)
		return;

	CollectElementsOfType (API_DoorID, [&] (const API_Element& e) {
		AddUsedLibInd (usedLibInds, e.door.openingBase.libInd);
		AddUsedMarkerLibInd (usedLibInds, e.door.openingBase.markGuid);
	});
	CollectElementsOfType (API_WindowID, [&] (const API_Element& e) {
		AddUsedLibInd (usedLibInds, e.window.openingBase.libInd);
		AddUsedMarkerLibInd (usedLibInds, e.window.openingBase.markGuid);
	});
	CollectElementsOfType (API_SkylightID, [&] (const API_Element& e) {
		AddUsedLibInd (usedLibInds, e.skylight.openingBase.libInd);
		AddUsedMarkerLibInd (usedLibInds, e.skylight.openingBase.markGuid);
	});
	CollectElementsOfType (API_ZoneID,		[&] (const API_Element& e) { AddUsedLibInd (usedLibInds, e.zone.libInd); });
	CollectElementsOfType (API_CutPlaneID,	[&] (const API_Element& e) {
		AddUsedMarkerLibInd (usedLibInds, e.cutPlane.segment.begMarkerId);
		AddUsedMarkerLibInd (usedLibInds, e.cutPlane.segment.midMarkerId);
		AddUsedMarkerLibInd (usedLibInds, e.cutPlane.segment.endMarkerId);
	});
	CollectElementsOfType (API_ElevationID,	[&] (const API_Element& e) {
		AddUsedMarkerLibInd (usedLibInds, e.elevation.segment.begMarkerId);
		AddUsedMarkerLibInd (usedLibInds, e.elevation.segment.midMarkerId);
		AddUsedMarkerLibInd (usedLibInds, e.elevation.segment.endMarkerId);
	});
	CollectElementsOfType (API_InteriorElevationID, [&] (const API_Element& e) {
		AddUsedMarkerLibInd (usedLibInds, e.interiorElevation.markerGuid);
		API_ElementMemo memo = {};
		if (ACAPI_Element_GetMemo (e.header.guid, &memo) == NoError) {
			if (memo.intElevSegments != nullptr) {
				for (UInt32 i = 0; i < e.interiorElevation.nSegments; i++) {
					AddUsedMarkerLibInd (usedLibInds, memo.intElevSegments[i].begMarkerId);
					AddUsedMarkerLibInd (usedLibInds, memo.intElevSegments[i].midMarkerId);
					AddUsedMarkerLibInd (usedLibInds, memo.intElevSegments[i].endMarkerId);
				}
			}
			ACAPI_DisposeElemMemoHdls (&memo);
		}
	});
	CollectUsedCurtainWallLibInds (usedLibInds);
}

class SavedDatabaseGuard {
private:
	API_DatabaseInfo	saved;
	bool				hasSaved;

public:
	SavedDatabaseGuard ():
		hasSaved (false)
	{
		BNZeroMemory (&saved, sizeof (saved));
		hasSaved = (PC_GetCurrentDatabase (&saved) == NoError);
	}

	~SavedDatabaseGuard ()
	{
		if (hasSaved)
			PC_ChangeCurrentDatabase (&saved);
	}

	const API_DatabaseInfo&	GetSaved () const	{ return saved; }
	bool					HasSaved () const	{ return hasSaved; }
};

static void	CollectUsedLibIndsAcrossAllDatabases (GS::HashSet<Int32>& usedLibInds)
{
	SavedDatabaseGuard dbGuard;

	// Floor Plan (model)
	if (dbGuard.HasSaved () && dbGuard.GetSaved ().typeID == APIWind_FloorPlanID) {
		CollectUsedLibIndsInCurrentDatabase (true, usedLibInds);
	} else {
		API_DatabaseInfo floorDb = {};
		floorDb.typeID = APIWind_FloorPlanID;
		if (PC_ChangeCurrentDatabase (&floorDb) == NoError)
			CollectUsedLibIndsInCurrentDatabase (true, usedLibInds);
	}

	struct DbGroupSpec {
		GSErrCode			(*getDbs) (GS::Array<API_DatabaseUnId>*);
		API_DatabaseTypeID	dbTypeID;
		bool				isModelDb;
	};
	static const DbGroupSpec kDbGroups[] = {
		{ PC_GetLayoutDatabases,			APIWind_LayoutID,				false },
		{ PC_GetMasterLayoutDatabases,		APIWind_MasterLayoutID,			false },
		{ PC_GetSectionDatabases,			APIWind_SectionID,				true  },
		{ PC_GetElevationDatabases,			APIWind_ElevationID,			true  },
		{ PC_GetInteriorElevationDatabases,	APIWind_InteriorElevationID,	true  },
		{ PC_GetDetailDatabases,			APIWind_DetailID,				true  },
		{ PC_GetWorksheetDatabases,			APIWind_WorksheetID,			true  },
		{ PC_GetDocumentFrom3DDatabases,	APIWind_DocumentFrom3DID,		true  }
	};

	for (const DbGroupSpec& spec : kDbGroups) {
		GS::Array<API_DatabaseUnId> dbIds;
		if (spec.getDbs (&dbIds) != NoError)
			continue;
		for (const API_DatabaseUnId& dbId : dbIds) {
			API_DatabaseInfo dbInfo = {};
			dbInfo.typeID = spec.dbTypeID;
			dbInfo.databaseUnId = dbId;
			if (PC_ChangeCurrentDatabase (&dbInfo) == NoError)
				CollectUsedLibIndsInCurrentDatabase (spec.isModelDb, usedLibInds);
		}
	}
}

static GSErrCode	GetEmbeddedLibraryLocation (IO::Location* embeddedLocation, bool* found)
{
	GS::Array<API_LibraryInfo> libraries;
	Int32 embeddedIndex = -1;
	*found = false;

	GSErrCode err = PC_GetLibraries (&libraries, &embeddedIndex);
	if (err != NoError)
		return err;

	if (embeddedIndex >= 0 && embeddedIndex < (Int32) libraries.GetSize ()) {
		*embeddedLocation = libraries[embeddedIndex].location;
		*found = true;
		return NoError;
	}

	for (const API_LibraryInfo& lib : libraries) {
		if (lib.libraryType == API_EmbeddedLibrary) {
			*embeddedLocation = lib.location;
			*found = true;
			break;
		}
	}
	return NoError;
}

struct EmbeddedLibPartInfo {
	Int32				index;
	API_LibTypeID		typeID;
	GS::UniString		name;
	GS::UniString		relPath;
	IO::Location		location;
};

static GS::UniString	GetEmbeddedRelPath (const IO::Location& embeddedLocation, const IO::Location& partLocation)
{
	const USize rootLen = embeddedLocation.GetLocalLength ();
	const USize partLen = partLocation.GetLocalLength ();
	if (partLen > rootLen) {
		GS::UniString rel;
		for (UIndex i = rootLen; i < partLen; i++) {
			IO::Name seg;
			if (partLocation.GetLocalName (i, &seg) != NoError)
				break;
			if (!rel.IsEmpty ())
				rel.Append ("/");
			rel.Append (seg.ToString ());
		}
		if (!rel.IsEmpty ())
			return rel;
	}
	return partLocation.ToDisplayText ();
}

static GS::UniString	GetLibTypeName (API_LibTypeID typeID)
{
	switch (typeID) {
		case APILib_ObjectID:			return GetResString (STR_RES_REPORT, RS_LIBTYPE_OBJECT);
		case APILib_WindowID:			return GetResString (STR_RES_REPORT, RS_LIBTYPE_WINDOW);
		case APILib_DoorID:				return GetResString (STR_RES_REPORT, RS_LIBTYPE_DOOR);
		case APILib_LampID:				return GetResString (STR_RES_REPORT, RS_LIBTYPE_LAMP);
		case APILib_RoomID:				return GetResString (STR_RES_REPORT, RS_LIBTYPE_ZONE);
		case APILib_LabelID:			return GetResString (STR_RES_REPORT, RS_LIBTYPE_LABEL);
		case APILib_MacroID:			return GetResString (STR_RES_REPORT, RS_LIBTYPE_MACRO);
		case APILib_SkylightID:			return GetResString (STR_RES_REPORT, RS_LIBTYPE_SKYLIGHT);
		case APILib_OpeningSymbolID:	return GetResString (STR_RES_REPORT, RS_LIBTYPE_OPENING);
		case APILib_PictID:				return GetResString (STR_RES_REPORT, RS_LIBTYPE_PICT);
		default:						return GetResString (STR_RES_REPORT, RS_LIBTYPE_OTHER);
	}
}

struct LibPartDepIndex {
	Int32											libCount = 0;
	GS::Array<API_LibTypeID>						typeByIdx;
	GS::Array<GS::UniString>						parentUnIdByIdx;
	GS::HashTable<GS::UniString, Int32>				unIdToIdx;
	GS::HashTable<GS::UniString, GS::Array<Int32>>	nameToIndices;
};

static bool	IsNullUnIdStr (const GS::UniString& s)
{
	if (s.IsEmpty ())
		return true;
	for (UIndex i = 0; i < s.GetLength (); i++) {
		GS::uchar_t c = s[i];
		if (c != '0' && c != '-')
			return false;
	}
	return true;
}

static GS::UniString	NormalizeLibNameKey (const GS::UniString& raw)
{
	GS::UniString key = raw;
	key.Trim ();
	key.ReplaceAll ("\\", "/");
	const UIndex slashPos = key.FindLast ('/');
	if (slashPos != MaxUIndex && slashPos + 1 < key.GetLength ())
		key = key.GetSubstring (slashPos + 1, key.GetLength () - (slashPos + 1));
	key.Trim ();
	key.SetToLowerCase ();
	return key;
}

static void	AddNameKeyIndex (GS::HashTable<GS::UniString, GS::Array<Int32>>& map,
							 const GS::UniString& rawName, Int32 libInd)
{
	const GS::UniString key = NormalizeLibNameKey (rawName);
	if (key.IsEmpty ())
		return;

	auto addKey = [&] (const GS::UniString& k) {
		if (k.IsEmpty ())
			return;
		if (!map.ContainsKey (k)) {
			GS::Array<Int32> arr;
			arr.Push (libInd);
			map.Add (k, arr);
		} else if (!map[k].Contains (libInd)) {
			map[k].Push (libInd);
		}
	};

	addKey (key);
	const UIndex dotPos = key.FindLast ('.');
	if (dotPos != MaxUIndex && dotPos > 0)
		addKey (key.GetPrefix (dotPos));
}

static GSErrCode	CollectEmbeddedLibParts (GS::Array<EmbeddedLibPartInfo>* embeddedParts,
											 UIndex* totalParts,
											 bool* hasEmbedded,
											 LibPartDepIndex* depIndex = nullptr)
{
	*totalParts = 0;
	*hasEmbedded = false;
	embeddedParts->Clear ();

	IO::Location embeddedLocation;
	GSErrCode err = GetEmbeddedLibraryLocation (&embeddedLocation, hasEmbedded);
	if (err != NoError)
		return err;
	if (!*hasEmbedded)
		return NoError;

	Int32 libCount = 0;
	err = PC_LibPart_GetNum (&libCount);
	if (err != NoError)
		return err;

	if (depIndex != nullptr) {
		depIndex->libCount = libCount;
		depIndex->typeByIdx.SetSize ((UIndex) libCount + 1);
		depIndex->parentUnIdByIdx.SetSize ((UIndex) libCount + 1);
		for (Int32 k = 0; k <= libCount; k++)
			depIndex->typeByIdx[(UIndex) k] = API_ZombieLibID;
	}

	for (Int32 i = 1; i <= libCount; i++) {
		API_LibPart libPart;
		BNZeroMemory (&libPart, sizeof (API_LibPart));
		libPart.index = i;
		if (PC_LibPart_Get (&libPart) != NoError)
			continue;

		(*totalParts)++;
		if (depIndex != nullptr) {
			depIndex->typeByIdx[(UIndex) i] = libPart.typeID;
			GS::UniString ownId = GS::UniString (libPart.ownUnID).ToLowerCase ();
			GS::UniString parentId = GS::UniString (libPart.parentUnID).ToLowerCase ();
			depIndex->parentUnIdByIdx[(UIndex) i] = parentId;
			if (!IsNullUnIdStr (ownId) && !depIndex->unIdToIdx.ContainsKey (ownId))
				depIndex->unIdToIdx.Add (ownId, i);
			AddNameKeyIndex (depIndex->nameToIndices, GS::UniString (libPart.docu_UName), i);
			AddNameKeyIndex (depIndex->nameToIndices, GS::UniString (libPart.file_UName), i);
		}
		if (libPart.location != nullptr && embeddedLocation.IsAncestorOf (*libPart.location)) {
			EmbeddedLibPartInfo info;
			info.index = i;
			info.typeID = libPart.typeID;
			info.name = GS::UniString (libPart.docu_UName);
			if (info.name.IsEmpty ())
				info.name = GS::UniString (libPart.file_UName);
			info.location = *libPart.location;
			info.relPath = GetEmbeddedRelPath (embeddedLocation, info.location);
			embeddedParts->Push (info);
		}
		if (libPart.location != nullptr)
			delete libPart.location;
	}
	return NoError;
}

static bool	CanLibPartHaveGdlSections (API_LibTypeID typeID)
{
	switch (typeID) {
		case APILib_WindowID:
		case APILib_DoorID:
		case APILib_ObjectID:
		case APILib_LampID:
		case APILib_RoomID:
		case APILib_LabelID:
		case APILib_MacroID:
		case APILib_PropertyID:
		case APILib_SkylightID:
		case APILib_OpeningSymbolID:
			return true;
		default:
			return false;
	}
}

static void	ScanGdlScriptForLibRefs (const GS::UniString& script,
									 const GS::HashTable<GS::UniString, GS::Array<Int32>>& nameToIndices,
									 const std::function<void (Int32)>& onRef)
{
	bool inComment = false;
	GS::uchar_t quoteChar = 0;
	GS::UniString token;

	auto resolveToken = [&] () {
		const GS::UniString key = NormalizeLibNameKey (token);
		if (!key.IsEmpty ()) {
			if (nameToIndices.ContainsKey (key)) {
				for (Int32 idx : nameToIndices[key])
					onRef (idx);
			}
			const UIndex dotPos = key.FindLast ('.');
			if (dotPos != MaxUIndex && dotPos > 0) {
				const GS::UniString stem = key.GetPrefix (dotPos);
				if (nameToIndices.ContainsKey (stem)) {
					for (Int32 idx : nameToIndices[stem])
						onRef (idx);
				}
			}
		}
		token.Clear ();
	};

	const USize len = script.GetLength ();
	for (USize i = 0; i < len; i++) {
		const GS::uchar_t ch = script[i];
		if (ch == '\r' || ch == '\n') {
			inComment = false;
			if (quoteChar != 0) {
				quoteChar = 0;
				token.Clear ();
			}
			continue;
		}
		if (inComment)
			continue;

		if (quoteChar != 0) {
			if (ch == quoteChar) {
				quoteChar = 0;
				resolveToken ();
			} else {
				token.Append (ch);
			}
		} else {
			if (ch == '!') {
				inComment = true;
			} else if (ch == '"' || ch == '\'') {
				quoteChar = ch;
				token.Clear ();
			}
		}
	}
}

static void	ExpandUsedLibIndsWithDependencies (const LibPartDepIndex& depIndex,
											   GS::HashSet<Int32>& usedLibInds)
{
	GS::Array<Int32> queue;
	for (const Int32& idx : usedLibInds)
		queue.Push (idx);

	auto enqueue = [&] (Int32 idx) {
		if (idx > 0 && idx <= depIndex.libCount && !usedLibInds.Contains (idx)) {
			usedLibInds.Add (idx);
			queue.Push (idx);
		}
	};

	static const GSType kScriptSections[] = {
		API_Sect1DScript,
		API_Sect2DScript,
		API_Sect3DScript,
		API_SectPRScript,
		API_SectUIScript,
		API_SectVLScript,
		API_SectFWMScript,
		API_SectBWMScript
	};

	for (UIndex q = 0; q < queue.GetSize (); q++) {
		const Int32 cur = queue[q];
		if (cur <= 0 || cur > depIndex.libCount)
			continue;

		const GS::UniString& parentId = depIndex.parentUnIdByIdx[(UIndex) cur];
		if (!IsNullUnIdStr (parentId) && depIndex.unIdToIdx.ContainsKey (parentId))
			enqueue (depIndex.unIdToIdx[parentId]);

		if (!CanLibPartHaveGdlSections (depIndex.typeByIdx[(UIndex) cur]))
			continue;

		for (const GSType sectType : kScriptSections) {
			API_LibPartSection section = {};
			section.sectType = sectType;
			GS::UniString script;
			if (PC_LibPart_GetSection (cur, &section, nullptr, &script) == NoError && !script.IsEmpty ())
				ScanGdlScriptForLibRefs (script, depIndex.nameToIndices, enqueue);
		}
	}
}

// Recursively delete folders that became empty inside the embedded library.
// Bottom-up traversal; the root folder itself is never deleted.
static UInt32	DeleteEmptyLibFoldersRecursive (const IO::Location& folderLoc)
{
	UInt32 deletedCount = 0;
	GS::Array<IO::Name> subFolderNames;
	{
		IO::Folder folder (folderLoc);
		if (folder.GetStatus () != NoError)
			return 0;
		folder.Enumerate ([&subFolderNames] (const IO::Name& name, bool isFolder) {
			if (isFolder)
				subFolderNames.Push (name);
		});
	}

	for (const IO::Name& name : subFolderNames) {
		IO::Location subLoc (folderLoc, name);
		deletedCount += DeleteEmptyLibFoldersRecursive (subLoc);

		bool isEmpty = false;
		{
			IO::Folder subFolder (subLoc);
			if (subFolder.GetStatus () == NoError)
				subFolder.IsEmpty (&isEmpty);
		}
		if (isEmpty) {
			bool keepGSM = false;
			bool silentMode = true;
			IO::Location subLocCopy = subLoc;
			if (PC_DeleteEmbeddedLibItem (&subLocCopy, keepGSM, silentMode) == NoError)
				deletedCount++;
		}
	}
	return deletedCount;
}

static GSErrCode	ScanUnusedEmbeddedLibParts (UIndex* totalParts,
											  UIndex* totalEmbedded,
											  GS::Array<EmbeddedLibPartInfo>* unusedParts,
											  bool* hasEmbedded)
{
	*totalEmbedded = 0;
	unusedParts->Clear ();

	GS::HashSet<Int32> usedLibInds;
	CollectUsedLibIndsAcrossAllDatabases (usedLibInds);

	GS::Array<EmbeddedLibPartInfo> embeddedParts;
	LibPartDepIndex depIndex;
	GSErrCode err = CollectEmbeddedLibParts (&embeddedParts, totalParts, hasEmbedded, &depIndex);
	if (err != NoError)
		return err;

	if (*hasEmbedded)
		ExpandUsedLibIndsWithDependencies (depIndex, usedLibInds);

	for (const EmbeddedLibPartInfo& info : embeddedParts) {
		(*totalEmbedded)++;
		if (!usedLibInds.Contains (info.index))
			unusedParts->Push (info);
	}
	return NoError;
}

GSErrCode Do_ScanDeleteEmbeddedLibrary (void)
{
	UIndex totalParts = 0;
	UIndex totalEmbedded = 0;
	GS::Array<EmbeddedLibPartInfo> unusedParts;
	bool hasEmbedded = false;
	GSErrCode err = ScanUnusedEmbeddedLibParts (&totalParts, &totalEmbedded, &unusedParts, &hasEmbedded);
	if (err != NoError)
		return err;

	GS::UniString title = GetResString (STR_RES_REPORT, RS_LIB_TITLE);
	if (!hasEmbedded) {
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_LIB_NO_LIBRARY)));
		return NoError;
	}

	// Report
	GS::UniString report = GetResString (STR_RES_REPORT, RS_LIB_TOTAL);
	AppendNumber (report, totalParts);
	report.Append ("\n");
	report.Append (GetResString (STR_RES_REPORT, RS_LIB_EMBEDDED));
	AppendNumber (report, totalEmbedded);
	report.Append ("\n");
	report.Append (GetResString (STR_RES_REPORT, RS_LIB_UNUSED));
	AppendNumber (report, unusedParts.GetSize ());

	if (unusedParts.IsEmpty ()) {
		report.Append ("\n");
		report.Append (GetResString (STR_RES_REPORT, RS_LIB_NONE));
		report.Append ("\n\n");
		report.Append (GetResString (STR_RES_REPORT, RS_LIB_WARNING));
		ShowInfoAlert (FormatSafe (title + "\n" + report));
		return NoError;
	}

	GS::Array<GS::UniString> previewLines;
	GS::UniString clip;
	AppendTsvRow (clip, {
		GetResString (STR_RES_REPORT, RS_TBL_NUM),
		GetResString (STR_RES_REPORT, RS_TBL_LIB_NAME),
		GetResString (STR_RES_REPORT, RS_TBL_TYPE),
		GetResString (STR_RES_REPORT, RS_TBL_LIB_PATH)
	});
	for (UIndex i = 0; i < unusedParts.GetSize (); i++) {
		const EmbeddedLibPartInfo& part = unusedParts[i];
		if (previewLines.GetSize () < kMaxScanReportItems)
			previewLines.Push (part.name);
		AppendTsvRow (clip, {
			GS::UniString::Printf ("%lu", (unsigned long) (i + 1)),
			part.name,
			GetLibTypeName (part.typeID),
			part.relPath
		});
	}
	CopyTextToClipboard (clip);

	AppendCompactPreviewList (report, GetResString (STR_RES_REPORT, RS_LIB_LIST_HEADER), previewLines, unusedParts.GetSize ());
	report.Append ("\n\n");
	report.Append (GetResString (STR_RES_REPORT, RS_LIB_WARNING));
	report.Append ("\n");
	report.Append (GetResString (STR_RES_REPORT, RS_SCAN_CLIPBOARD_NOTE));
	ShowInfoAlert (FormatSafe (title + "\n" + report));

	// Confirm delete
	GS::UniString confirmText = GetResString (STR_RES_REPORT, RS_LIBDEL_COUNT);
	AppendNumber (confirmText, unusedParts.GetSize ());
	confirmText.Append ("\n\n");
	confirmText.Append (GetResString (STR_RES_REPORT, RS_LIBDEL_WARNING));

	GS::UniString confirmTitle = GetResString (STR_RES_REPORT, RS_LIBDEL_TITLE);
	short button = DGAlert (DG_WARNING,
							confirmTitle,
							confirmText,
							GS::UniString (),
							GetResString (STR_RES_REPORT, RS_LIBDEL_KEEP),
							GetResString (STR_RES_REPORT, RS_LIBDEL_FULL),
							GetResString (STR_RES_REPORT, RS_CANCEL_BUTTON));
	if (button != 1 && button != 2)
		return NoError;

	bool keepGSM = (button == 2);
	bool silentMode = true;

	GS::Array<IO::Location> locations;
	for (const EmbeddedLibPartInfo& part : unusedParts) {
		locations.Push (part.location);
	}

	err = PC_DeleteEmbeddedLibItems (&locations, keepGSM, silentMode);

	// Verification scan
	UIndex totalPartsAfter = 0;
	UIndex totalEmbeddedAfter = 0;
	GS::Array<EmbeddedLibPartInfo> unusedPartsAfter;
	bool hasEmbeddedAfter = false;
	ScanUnusedEmbeddedLibParts (&totalPartsAfter, &totalEmbeddedAfter, &unusedPartsAfter, &hasEmbeddedAfter);

	UInt32 requestedCount = unusedParts.GetSize ();
	UInt32 remainingCount = unusedPartsAfter.GetSize ();
	UInt32 deleted = (requestedCount > remainingCount) ? (requestedCount - remainingCount) : 0;
	UInt32 failed = requestedCount - deleted;

	GS::UniString result;
	if (deleted > 0) {
		result.Append (GetResString (STR_RES_REPORT, RS_LIBDEL_DELETED));
		AppendNumber (result, deleted);
	}
	if (failed > 0) {
		if (!result.IsEmpty ())
			result.Append ("\n");
		result.Append (GetResString (STR_RES_REPORT, RS_LIBDEL_ERRORS));
		AppendNumber (result, failed);
	}
	if (deleted == 0 && failed == 0) {
		result.Append (GetResString (STR_RES_REPORT, RS_LIBDEL_NOTHING));
	}

	if (deleted > 0) {
		IO::Location embeddedRootLoc;
		bool hasEmbeddedRoot = false;
		if (GetEmbeddedLibraryLocation (&embeddedRootLoc, &hasEmbeddedRoot) == NoError && hasEmbeddedRoot) {
			UInt32 deletedFolders = DeleteEmptyLibFoldersRecursive (embeddedRootLoc);
			if (deletedFolders > 0) {
				result.Append ("\n");
				result.Append (GetResString (STR_RES_REPORT, RS_FOLDERS_DELETED));
				AppendNumber (result, deletedFolders);
			}
		}
	}

	if (keepGSM && deleted > 0) {
		result.Append ("\n");
		result.Append (GetResString (STR_RES_REPORT, RS_LIBDEL_KEPT));
	}
	ShowInfoAlert (FormatSafe (confirmTitle + "\n" + result));
	return NoError;
}

// =============================================================================
// Commands
// =============================================================================

GSErrCode Do_ScanDeleteUnusedViews (void)
{
	UIndex totalViews = 0;
	GS::Array<UnusedViewInfo> unusedViews;
	GSErrCode err = ScanUnusedViews (&totalViews, &unusedViews);
	if (err != NoError)
		return err;

	// Report
	GS::UniString title = GetResString (STR_RES_REPORT, RS_SCAN_TITLE);
	GS::UniString report = GetResString (STR_RES_REPORT, RS_TOTAL_VIEWS);
	AppendNumber (report, totalViews);
	report.Append ("\n");
	report.Append (GetResString (STR_RES_REPORT, RS_UNUSED_COUNT));
	AppendNumber (report, unusedViews.GetSize ());

	if (unusedViews.IsEmpty ()) {
		report.Append ("\n");
		report.Append (GetResString (STR_RES_REPORT, RS_NO_PROBLEM));
		ShowInfoAlert (FormatSafe (title + "\n" + report));
		return NoError;
	}

	GS::Array<GS::UniString> previewLines;
	GS::UniString clip;
	AppendTsvRow (clip, {
		GetResString (STR_RES_REPORT, RS_TBL_NUM),
		GetResString (STR_RES_REPORT, RS_TBL_VIEW_ID),
		GetResString (STR_RES_REPORT, RS_TBL_VIEW_NAME),
		GetResString (STR_RES_REPORT, RS_TBL_TYPE),
		GetResString (STR_RES_REPORT, RS_TBL_FOLDER)
	});
	for (UIndex i = 0; i < unusedViews.GetSize (); i++) {
		const UnusedViewInfo& view = unusedViews[i];
		GS::UniString viewName (view.item.uName);
		GS::UniString viewId (view.item.uiId, CC_UTF8);
		if (previewLines.GetSize () < kMaxScanReportItems)
			previewLines.Push (viewName);
		AppendTsvRow (clip, {
			GS::UniString::Printf ("%lu", (unsigned long) (i + 1)),
			viewId,
			viewName,
			GetViewTypeName (view.item.itemType),
			view.folder
		});
	}
	CopyTextToClipboard (clip);

	AppendCompactPreviewList (report, GetResString (STR_RES_REPORT, RS_LIST_HEADER), previewLines, unusedViews.GetSize ());
	report.Append ("\n\n");
	report.Append (GetResString (STR_RES_REPORT, RS_SCAN_CLIPBOARD_NOTE));
	ShowInfoAlert (FormatSafe (title + "\n" + report));

	// Confirm delete
	GS::UniString confirmText = GetResString (STR_RES_REPORT, RS_DELETE_COUNT);
	AppendNumber (confirmText, unusedViews.GetSize ());
	confirmText.Append ("\n\n");
	confirmText.Append (GetResString (STR_RES_REPORT, RS_DELETE_WARNING));

	GS::UniString confirmTitle = GetResString (STR_RES_REPORT, RS_DELETE_TITLE);
	short button = DGAlert (DG_WARNING,
							confirmTitle,
							confirmText,
							GS::UniString (),
							GetResString (STR_RES_REPORT, RS_DELETE_BUTTON),
							GetResString (STR_RES_REPORT, RS_CANCEL_BUTTON));
	if (button != 1)
		return NoError;

	// Delete
	UInt32 deleted = 0;
	UInt32 failed = 0;
	bool silentMode = true;
	for (const UnusedViewInfo& view : unusedViews) {
		API_Guid viewGuid = view.item.guid;
		GSErrCode delErr = PC_Navigator_DeleteView (&viewGuid, &silentMode);
		if (delErr == NoError)
			deleted++;
		else
			failed++;
	}

	GS::UniString result = GetResString (STR_RES_REPORT, RS_DELETED_COUNT);
	AppendNumber (result, deleted);
	if (failed > 0) {
		result.Append ("\n");
		result.Append (GetResString (STR_RES_REPORT, RS_DELETE_ERRORS));
		AppendNumber (result, failed);
	}
	ShowInfoAlert (FormatSafe (confirmTitle + "\n" + result));
	return NoError;
}

static void	CopyTextToClipboard (const GS::UniString& text)
{
	if (!OpenClipboard (nullptr))
		return;
	EmptyClipboard ();
	Int32 len = text.GetLength ();
	HGLOBAL hMem = GlobalAlloc (GMEM_MOVEABLE, (len + 1) * sizeof (wchar_t));
	if (hMem != nullptr) {
		wchar_t* pMem = (wchar_t*) GlobalLock (hMem);
		for (Int32 i = 0; i < len; i++)
			pMem[i] = text[i];
		pMem[len] = 0;
		GlobalUnlock (hMem);
		SetClipboardData (CF_UNICODETEXT, hMem);
	}
	CloseClipboard ();
}

// Shows a modal info dialog with a custom title instead of the default
// "Warning" alert produced by ACAPI_WriteReport (..., true).
static void	ShowInfoAlert (const GS::UniString& text)
{
	DG::CustomAlert (0, ACAPI_GetOwnResModule (), "Информация о Элементе", text, GS::UniString (), "OK");
}

// =============================================================================
// Shared helpers for the measurement commands (hatch area / line length / wall volume)
// =============================================================================

struct HatchGroupKey {
	API_AttributeIndex	fillInd;
	short				fillPenIndex;

	bool operator== (const HatchGroupKey& other) const {
		return fillInd == other.fillInd && fillPenIndex == other.fillPenIndex;
	}
};

struct HatchGroupData {
	UInt32	count;
	double	area;		// m²
};

struct LineGroupKey {
	API_AttributeIndex	ltypeInd;
	short				penIndex;

	bool operator== (const LineGroupKey& other) const {
		return ltypeInd == other.ltypeInd && penIndex == other.penIndex;
	}
};

struct LineGroupData {
	UInt32	count;
	double	length;		// m
};

static bool	IsMeasurementDatabaseType (API_WindowTypeID typeID)
{
	switch (typeID) {
		case APIWind_FloorPlanID:
		case APIWind_SectionID:
		case APIWind_ElevationID:
		case APIWind_InteriorElevationID:
		case APIWind_DetailID:
		case APIWind_WorksheetID:
		case APIWind_LayoutID:
		case APIWind_MasterLayoutID:
		case APIWind_DocumentFrom3DID:
			return true;
		default:
			return false;
	}
}

static bool	IsWallVolumeWindowActive (API_WindowTypeID typeID)
{
	return typeID == APIWind_FloorPlanID || typeID == APIWind_3DModelID;
}

class MeasurementDatabaseGuard {
private:
	API_DatabaseInfo	saved;
	bool				switched;

public:
	MeasurementDatabaseGuard ():
		switched (false)
	{
		BNZeroMemory (&saved, sizeof (saved));

		API_WindowInfo windowInfo = {};
		if (PC_GetCurrentWindow (&windowInfo) != NoError)
			return;

		if (PC_GetCurrentDatabase (&saved) != NoError)
			return;

		API_DatabaseInfo target = {};
		target.typeID = windowInfo.typeID;
		target.index = windowInfo.index;
		target.databaseUnId = windowInfo.databaseUnId;
		target.linkedElement = windowInfo.linkedElement;

		bool sameDatabase = (saved.typeID == target.typeID);
		if (sameDatabase &&
			target.typeID != APIWind_FloorPlanID &&
			target.typeID != APIWind_3DModelID) {
			sameDatabase = (saved.databaseUnId == target.databaseUnId);
		}

		if (!sameDatabase)
			switched = (PC_ChangeCurrentDatabase (&target) == NoError);
	}

	~MeasurementDatabaseGuard ()
	{
		Restore ();
	}

	void	Restore ()
	{
		if (!switched)
			return;

		PC_ChangeCurrentDatabase (&saved);
		switched = false;
	}

	bool	WasSwitched () const	{ return switched; }
};

static void	DisposeSelectionInfo (API_SelectionInfo& selInfo)
{
	if (selInfo.marquee.coords != nullptr)
		BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
	selInfo.marquee.coords = nullptr;
}

static API_ElemTypeID	GetElementTypeID (const API_Guid& guid)
{
	API_Elem_Head head = {};
	head.guid = guid;
	if (ACAPI_Element_GetHeader (&head) != NoError)
		return API_ZombieElemID;

	return head.type.typeID;
}

static GSErrCode	GetMeasurementMemo (const API_Guid& guid, API_ElementMemo* memo)
{
	BNZeroMemory (memo, sizeof (API_ElementMemo));

	GSErrCode err = ACAPI_Element_GetMemo (guid, memo, APIMemoMask_All);
	if (err == NoError && memo->coords != nullptr)
		return NoError;

	ACAPI_DisposeElemMemoHdls (memo);
	BNZeroMemory (memo, sizeof (API_ElementMemo));

	return ACAPI_Element_GetMemo (guid, memo, APIMemoMask_Polygon);
}

static bool	IsModelOrDrawingPart (API_ElemTypeID typeID)
{
	return typeID == API_SectElemID ||
		   typeID == API_DrawingID ||
		   typeID == API_HotlinkID ||
		   typeID == API_PictureID;
}

static bool	ArcGetOrigo (const API_Coord& begC, const API_Coord& endC, double angle, API_Coord& origo)
{
	double halfAngle = angle / 2.0;
	double sinHalf = sin (halfAngle);
	if (fabs (sinHalf) < 1e-10)
		return false;

	double dx = endC.x - begC.x;
	double dy = endC.y - begC.y;
	double chord = sqrt (dx * dx + dy * dy);
	if (chord < 1e-10)
		return false;

	double R = chord / (2.0 * sinHalf);
	double d = R * cos (halfAngle);

	double mx = (begC.x + endC.x) / 2.0;
	double my = (begC.y + endC.y) / 2.0;
	double nx = -dy / chord;
	double ny = dx / chord;

	if (halfAngle > 0.0) {
		origo.x = mx + d * nx;
		origo.y = my + d * ny;
	} else {
		origo.x = mx - d * nx;
		origo.y = my - d * ny;
	}

	return true;
}

static bool	PointInsideContour (const API_Coord& pt,
							   const API_ElementMemo& memo, Int32 start, Int32 end)
{
	bool inside = false;
	for (Int32 i = start, j = end; i <= end; j = i++) {
		const API_Coord& a = (*memo.coords)[i];
		const API_Coord& b = (*memo.coords)[j];
		if (((a.y > pt.y) != (b.y > pt.y)) &&
			(pt.x < (b.x - a.x) * (pt.y - a.y) / (b.y - a.y) + a.x))
			inside = !inside;
	}
	return inside;
}

static double	CalcPolygonArea (const API_HatchType& hatch, const API_ElementMemo& memo, GS::UniString* debugOut)
{
	Int32 nCoords = hatch.poly.nCoords;
	Int32 nSubPolys = hatch.poly.nSubPolys;
	Int32 nArcs = hatch.poly.nArcs;

	if (nCoords < 3 || memo.coords == nullptr || memo.pends == nullptr)
		return 0.0;

	if (debugOut)
		*debugOut = GS::UniString::Printf ("coords=%d subPolys=%d arcs=%d", (int)nCoords, (int)nSubPolys, (int)nArcs);

	double totalArea = 0.0;
	Int32 subPolyStart = 1;

	GS::Array<double> contourAreas;
	GS::Array<Int32> contourStarts, contourEnds;
	for (Int32 sp = 1; sp <= nSubPolys; sp++) {
		Int32 subPolyEnd = (*memo.pends)[sp];
		contourStarts.Push (subPolyStart);
		contourEnds.Push (subPolyEnd);

		double area = 0.0;
		for (Int32 i = subPolyStart; i <= subPolyEnd; i++) {
			const API_Coord& p1 = (*memo.coords)[i];
			const API_Coord& p2 = (*memo.coords)[i < subPolyEnd ? i + 1 : subPolyStart];
			area += (p2.x + p1.x) * (p2.y - p1.y) * 0.5;
		}

		if (nArcs > 0 && memo.parcs != nullptr) {
			for (Int32 a = 0; a < nArcs; a++) {
				const API_PolyArc& arc = (*memo.parcs)[a];
				if (arc.begIndex >= subPolyStart && arc.endIndex <= subPolyEnd) {
					const API_Coord& A = (*memo.coords)[arc.begIndex];
					const API_Coord& B = (*memo.coords)[arc.endIndex];
					API_Coord centre;
					if (ArcGetOrigo (A, B, arc.arcAngle, centre)) {
						double radius = sqrt ((centre.x - B.x) * (centre.x - B.x) +
											  (centre.y - B.y) * (centre.y - B.y));
						area += radius * radius * (arc.arcAngle - sin (arc.arcAngle)) * 0.5;
					}
				}
			}
		}

		contourAreas.Push (area);
		subPolyStart = subPolyEnd + 1;
	}

	for (Int32 sp = 0; sp < static_cast<Int32>(contourAreas.GetSize ()); sp++) {
		API_Coord testPt = (*memo.coords)[contourStarts[sp]];
		bool insidePrev = false;
		for (Int32 prev = 0; prev < sp; prev++) {
			if (PointInsideContour (testPt, memo, contourStarts[prev], contourEnds[prev])) {
				insidePrev = !insidePrev;
			}
		}

		if (insidePrev)
			totalArea -= fabs (contourAreas[sp]);
		else
			totalArea += fabs (contourAreas[sp]);
	}

	return fabs (totalArea);
}

static GS::UniString	GetFillName (API_AttributeIndex fillInd)
{
	API_Attribute attr;
	BNZeroMemory (&attr, sizeof (API_Attribute));
	attr.header.index = fillInd;
	attr.header.typeID = API_FilltypeID;
	if (ACAPI_Attribute_Get (&attr) == NoError) {
		if (attr.filltype.head.uniStringNamePtr != nullptr)
			return *attr.filltype.head.uniStringNamePtr;
		return GS::UniString (attr.filltype.head.name);
	}
	return GS::UniString::Printf ("#%d", PC_AttrToInt (fillInd));
}

static GS::UniString	GetLineTypeName (API_AttributeIndex ltypeInd)
{
	API_Attribute attr;
	BNZeroMemory (&attr, sizeof (API_Attribute));
	attr.header.index = ltypeInd;
	attr.header.typeID = API_LinetypeID;
	if (ACAPI_Attribute_Get (&attr) == NoError) {
		if (attr.linetype.head.uniStringNamePtr != nullptr)
			return *attr.linetype.head.uniStringNamePtr;
		return GS::UniString (attr.linetype.head.name);
	}
	return GS::UniString::Printf ("#%d", PC_AttrToInt (ltypeInd));
}

// Build a group key label from the wall's structure type (building material /
// composite / profile) plus its thickness, e.g. "Сэндвич-панель 150 мм".
static GS::UniString	GetWallStructureName (const API_WallType& wall)
{
	API_Attribute attr;
	BNZeroMemory (&attr, sizeof (API_Attribute));
	attr.header.index = PC_AttrIndex (0);

	switch (wall.modelElemStructureType) {
		case API_BasicStructure:
			attr.header.typeID = API_BuildingMaterialID;
			attr.header.index = wall.buildingMaterial;
			break;
		case API_CompositeStructure:
			attr.header.typeID = API_CompWallID;
			attr.header.index = wall.composite;
			break;
		case API_ProfileStructure:
			attr.header.typeID = API_ProfileID;
			attr.header.index = wall.profileAttr;
			break;
		default:
			break;
	}

	GS::UniString name;
	if (PC_AttrToInt (attr.header.index) != 0 &&
		ACAPI_Attribute_Get (&attr) == NoError) {
		switch (wall.modelElemStructureType) {
			case API_BasicStructure:
				if (attr.buildingMaterial.head.uniStringNamePtr != nullptr)
					name = *attr.buildingMaterial.head.uniStringNamePtr;
				else
					name = GS::UniString (attr.buildingMaterial.head.name);
				break;
			case API_CompositeStructure:
				if (attr.compWall.head.uniStringNamePtr != nullptr)
					name = *attr.compWall.head.uniStringNamePtr;
				else
					name = GS::UniString (attr.compWall.head.name);
				break;
			case API_ProfileStructure:
				if (attr.profile.head.uniStringNamePtr != nullptr)
					name = *attr.profile.head.uniStringNamePtr;
				else
					name = GS::UniString (attr.profile.head.name);
				break;
			default:
				break;
		}
	}
	if (name.IsEmpty ())
		name = GS::UniString::Printf ("#%d", PC_AttrToInt (attr.header.index));

	Int32 thickMm = (Int32) (wall.thickness * 1000.0 + 0.5);
	if (thickMm <= 0)
		thickMm = (Int32) (wall.thickness1 * 1000.0 + 0.5);
	if (thickMm > 0)
		name = GS::UniString::Printf ("%s %d мм", name.ToCStr ().Get (), thickMm);

	return name;
}

GSErrCode Do_CalcHatchAreas (void)
{
	GS::UniString title = GetResString (STR_RES_REPORT, RS_HATCH_TITLE);

	// 0. Only the 2D drawing databases can contain hatches and lines
	API_WindowInfo windowInfo = {};
	if (PC_GetCurrentWindow (&windowInfo) != NoError || !IsMeasurementDatabaseType (windowInfo.typeID)) {
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_MEASURE_WRONG_WINDOW)));
		return NoError;
	}

	MeasurementDatabaseGuard dbGuard;

	// 1. Get selection (locked / read-only elements are measured as well)
	API_SelectionInfo selInfo;
	BNZeroMemory (&selInfo, sizeof (API_SelectionInfo));
	GS::Array<API_Neig> selNeigs;
	GSErrCode err = ACAPI_Selection_Get (&selInfo, &selNeigs, false, false, API_InsidePartially);

	if (err != NoError || selNeigs.IsEmpty ()) {
		DisposeSelectionInfo (selInfo);
		ShowInfoAlert (FormatSafe (title + "\n" +
			GetResString (STR_RES_REPORT, selNeigs.IsEmpty () ? RS_MEASURE_EMPTY_SEL : RS_HATCH_NO_SEL)));
		return NoError;
	}

	// 2. Filter hatches and calculate areas
	GS::Array<HatchGroupKey> groupKeys;
	GS::Array<HatchGroupData> groupData;
	UInt32 totalHatches = 0;
	double totalArea = 0.0;
	UInt32 modelOrDrawingCount = 0;
	UInt32 unresolvedCount = 0;

	GS::HashSet<API_Guid> seenHatches;
	for (const API_Neig& neig : selNeigs) {
		if (seenHatches.Contains (neig.guid))
			continue;
		seenHatches.Add (neig.guid);

		const API_ElemTypeID typeID = GetElementTypeID (neig.guid);

		if (typeID == API_ZombieElemID) {
			unresolvedCount++;
			continue;
		}
		if (typeID != API_HatchID) {
			if (IsModelOrDrawingPart (typeID))
				modelOrDrawingCount++;
			continue;
		}

		API_Element elem;
		BNZeroMemory (&elem, sizeof (API_Element));
		elem.header.guid = neig.guid;
		if (ACAPI_Element_Get (&elem) != NoError) {
			unresolvedCount++;
			continue;
		}
		if (elem.header.type != API_HatchID)
			continue;

		API_ElementMemo memo;
		if (GetMeasurementMemo (neig.guid, &memo) != NoError || memo.coords == nullptr) {
			ACAPI_DisposeElemMemoHdls (&memo);
			unresolvedCount++;
			continue;
		}

		double hatchArea = CalcPolygonArea (elem.hatch, memo, nullptr);
		ACAPI_DisposeElemMemoHdls (&memo);

		if (hatchArea < 1e-10)
			continue;

		// Group by fill pattern + pen
		HatchGroupKey key;
		key.fillInd = elem.hatch.fillInd;
		key.fillPenIndex = elem.hatch.fillPen.penIndex;

		bool found = false;
		for (UIndex g = 0; g < groupKeys.GetSize (); g++) {
			if (groupKeys[g] == key) {
				groupData[g].count++;
				groupData[g].area += hatchArea;
				found = true;
				break;
			}
		}
		if (!found) {
			groupKeys.Push (key);
			HatchGroupData data;
			data.count = 1;
			data.area = hatchArea;
			groupData.Push (data);
		}

		totalHatches++;
		totalArea += hatchArea;
	}

	// The measurement is done; go back to the original database before the
	// report window is opened.
	dbGuard.Restore ();

	// 3. Build report
	if (totalHatches == 0) {

		GS::UniString message = GetResString (STR_RES_REPORT, RS_HATCH_NO_SEL);
		if (modelOrDrawingCount > 0)
			message = GetResString (STR_RES_REPORT, RS_HATCH_ONLY_MODEL);

		DisposeSelectionInfo (selInfo);
		ShowInfoAlert (FormatSafe (title + "\n" + message));
		return NoError;
	}

	GS::UniString report;
	GS::UniString clip;		// tab-separated for Excel

	for (UIndex g = 0; g < groupKeys.GetSize (); g++) {
		GS::UniString fillName = GetFillName (groupKeys[g].fillInd);
		GS::UniString areaStr = GS::UniString::Printf ("%.2f", groupData[g].area);

		report.Append ("- ");
		report.Append (fillName);
		report.Append (", ");
		report.Append (GetResString (STR_RES_REPORT, RS_HATCH_PEN));
		report.Append (GS::UniString::Printf ("%d", (int) groupKeys[g].fillPenIndex));
		report.Append (": ");
		AppendNumber (report, groupData[g].count);
		report.Append (" шт., ");
		report.Append (areaStr);
		report.Append (" м²\n");

		clip.Append (fillName);
		clip.Append ("\t");
		clip.Append (GS::UniString::Printf ("%d", (int) groupKeys[g].fillPenIndex));
		clip.Append ("\t");
		AppendNumber (clip, groupData[g].count);
		clip.Append ("\t");
		clip.Append (areaStr);
		clip.Append ("\n");
	}

	report.Append ("\n");
	report.Append (GetResString (STR_RES_REPORT, RS_HATCH_TOTAL));
	report.Append (": ");
	AppendNumber (report, totalHatches);
	report.Append (" шт., ");
	report.Append (GS::UniString::Printf ("%.2f", totalArea));
	report.Append (" м²");

	clip.Append ("\t\t");
	AppendNumber (clip, totalHatches);
	clip.Append ("\t");
	clip.Append (GS::UniString::Printf ("%.2f", totalArea));

	GS::UniString fullReport = FormatSafe (title + "\n" + report);
	ShowInfoAlert (fullReport);
	CopyTextToClipboard (clip);

	DisposeSelectionInfo (selInfo);
	return NoError;
}

// =============================================================================
// Zone creation from hatches
// =============================================================================

static GSErrCode	CreateZoneFromHatchPoly (API_Coord** srcCoords, Int32** srcPends,
											API_PolyArc** srcParcs, const API_Polygon& hatchPoly,
											short floorInd, const GS::UniString& roomName,
											const GS::UniString& roomNoStr)
{
	// Step 1: Get defaults FIRST
	API_Element		element = {};
	API_ElementMemo	memo = {};

	element.header.type = API_ZoneID;
	GSErrCode err = ACAPI_Element_GetDefaults (&element, &memo);
	if (err != NoError)
		return err;

	// Step 2: Determine if outer contour is closed
	Int32 outerEnd = (*srcPends)[1];
	bool closed = (outerEnd > 0 &&
				   fabs ((*srcCoords)[outerEnd].x - (*srcCoords)[1].x) < 1e-10 &&
				   fabs ((*srcCoords)[outerEnd].y - (*srcCoords)[1].y) < 1e-10);

	// Step 3: Compute total coords with closing vertex if needed
	Int32 extraClosedVertex = closed ? 0 : 1;
	Int32 totalCoords = hatchPoly.nCoords + extraClosedVertex;

	// Step 4: Set zone properties (AFTER GetDefaults, BEFORE memo alloc)
	element.header.type     = API_ZoneID;
	element.header.floorInd = floorInd;
	element.zone.manual     = true;
	element.zone.catInd     = element.zone.catInd;  // keep from defaults
	element.zone.poly.nCoords   = totalCoords;
	element.zone.poly.nSubPolys = hatchPoly.nSubPolys;
	element.zone.poly.nArcs     = hatchPoly.nArcs;

	GS::snuprintf (element.zone.roomName,  sizeof (element.zone.roomName),  roomName.ToUStr ());
	GS::snuprintf (element.zone.roomNoStr, sizeof (element.zone.roomNoStr), roomNoStr.ToUStr ());

	// Stamp position: centroid of outer contour
	double cx = 0.0, cy = 0.0;
	for (Int32 i = 1; i <= outerEnd; i++) {
		cx += (*srcCoords)[i].x;
		cy += (*srcCoords)[i].y;
	}
	cx /= (double) outerEnd;
	cy /= (double) outerEnd;
	element.zone.pos.x = cx;
	element.zone.pos.y = cy;
	element.zone.roomHeight = 2.8;

	// Step 5: Allocate memo handles (AFTER GetDefaults, AFTER setting poly counts)
	memo.coords = reinterpret_cast<API_Coord**> (BMAllocateHandle ((totalCoords + 1) * sizeof (API_Coord), ALLOCATE_CLEAR, 0));
	memo.pends  = reinterpret_cast<Int32**> (BMAllocateHandle ((hatchPoly.nSubPolys + 1) * sizeof (Int32), ALLOCATE_CLEAR, 0));
	if (hatchPoly.nArcs > 0)
		memo.parcs = reinterpret_cast<API_PolyArc**> (BMAllocateHandle (hatchPoly.nArcs * sizeof (API_PolyArc), ALLOCATE_CLEAR, 0));

	if (!memo.coords || !memo.pends) {
		ACAPI_DisposeElemMemoHdls (&memo);
		return APIERR_MEMFULL;
	}

	// Step 6: Fill coords - copy all hatch coords
	Int32 dstIdx = 1;
	for (Int32 i = 1; i <= hatchPoly.nCoords; i++) {
		(*memo.coords)[dstIdx].x = (*srcCoords)[i].x;
		(*memo.coords)[dstIdx].y = (*srcCoords)[i].y;
		dstIdx++;
	}

	// Add closing vertex if needed
	if (!closed) {
		(*memo.coords)[dstIdx].x = (*srcCoords)[1].x;
		(*memo.coords)[dstIdx].y = (*srcCoords)[1].y;
		dstIdx++;
	}

	// Fill pends
	for (Int32 sp = 1; sp <= hatchPoly.nSubPolys; sp++)
		(*memo.pends)[sp] = (*srcPends)[sp];
	// Adjust last sub-polygon's pend if we added a closing vertex to outer
	if (!closed)
		(*memo.pends)[1] = totalCoords;

	// Fill arcs
	if (hatchPoly.nArcs > 0 && memo.parcs != nullptr) {
		for (Int32 i = 0; i < hatchPoly.nArcs; i++) {
			(*memo.parcs)[i].begIndex = (*srcParcs)[i].begIndex;
			(*memo.parcs)[i].endIndex = (*srcParcs)[i].endIndex;
			(*memo.parcs)[i].arcAngle = (*srcParcs)[i].arcAngle;
		}
	}

	// Step 7: Create
	err = ACAPI_Element_Create (&element, &memo);
	if (err != NoError) {
		ShowInfoAlert (GS::UniString::Printf ("Create err=%d", (int) err));
	}

	ACAPI_DisposeElemMemoHdls (&memo);
	return err;
}

	GSErrCode Do_CreateZonesFromHatches (void)
	{
		GS::UniString title = GetResString (STR_RES_REPORT, RS_ZONE_TITLE);

		// 1. Get selection
		API_SelectionInfo selInfo;
		BNZeroMemory (&selInfo, sizeof (API_SelectionInfo));
		GS::Array<API_Neig> selNeigs;
		GSErrCode err = ACAPI_Selection_Get (&selInfo, &selNeigs, true, false, API_InsidePartially);
		if (err != NoError || selNeigs.IsEmpty ()) {
			if (selInfo.marquee.coords != nullptr)
				BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
			ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_ZONE_NO_SEL)));
			return NoError;
		}

		// 2. Create zones inside undo scope
		UInt32 createdCount = 0;
		UInt32 failCount = 0;

		GS::HashSet<API_Guid> seenForZones;
		err = ACAPI_CallUndoableCommand ("Создание зон из штриховок",
			[&] () -> GSErrCode {
				UInt32 zoneNumber = 0;

				for (const API_Neig& neig : selNeigs) {
					if (seenForZones.Contains (neig.guid))
						continue;
					seenForZones.Add (neig.guid);

					API_Element elem;
					BNZeroMemory (&elem, sizeof (API_Element));
					elem.header.guid = neig.guid;
					if (ACAPI_Element_Get (&elem) != NoError)
						continue;
					if (elem.header.type != API_HatchID)
						continue;

					API_ElementMemo memo;
					BNZeroMemory (&memo, sizeof (API_ElementMemo));
					err = ACAPI_Element_GetMemo (neig.guid, &memo, APIMemoMask_All);
					if (err != NoError)
						continue;

					if (memo.coords == nullptr || memo.pends == nullptr ||
						elem.hatch.poly.nCoords < 3) {
						ACAPI_DisposeElemMemoHdls (&memo);
						continue;
					}

					zoneNumber++;
					GS::UniString roomName = GS::UniString::Printf ("Помещение %u", (unsigned int) zoneNumber);
					GS::UniString roomNoStr = GS::UniString::Printf ("%u", (unsigned int) zoneNumber);

					err = CreateZoneFromHatchPoly (memo.coords, memo.pends, memo.parcs, elem.hatch.poly,
												   elem.header.floorInd, roomName, roomNoStr);
					if (err == NoError)
						createdCount++;
					else
						failCount++;

					ACAPI_DisposeElemMemoHdls (&memo);
				}

				return NoError;
			});

		// 3. Report
		if (createdCount == 0 && failCount == 0) {
			if (selInfo.marquee.coords != nullptr)
				BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
			ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_ZONE_NO_SEL)));
			return NoError;
		}

		GS::UniString report;
		report.Append (GetResString (STR_RES_REPORT, RS_ZONE_CREATED));
		AppendNumber (report, createdCount);
		if (failCount > 0) {
			report.Append ("\n");
			report.Append (GetResString (STR_RES_REPORT, RS_ZONE_FAIL));
			AppendNumber (report, failCount);
		}

	ShowInfoAlert (FormatSafe (title + "\n" + report));
	if (selInfo.marquee.coords != nullptr)
		BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
	return NoError;
}


// -----------------------------------------------------------------------------
// Create one slab from hatch polygon (contour copied 1:1, holes and arcs kept)
// -----------------------------------------------------------------------------

static GSErrCode CreateSlabFromHatchPoly (API_Coord** srcCoords, Int32** srcPends, API_PolyArc** srcParcs,
										   const API_Polygon& hatchPoly, short floorInd)
{
	// 1. Get defaults (thickness, materials, pens, level)
	API_Element element = {};
	API_ElementMemo memo = {};
	element.header.type = API_SlabID;
	GSErrCode err = ACAPI_Element_GetDefaults (&element, &memo);
	if (err != NoError)
		return err;

	// 2. Handle closed contour
	Int32 outerEnd = (*srcPends)[1];
	bool closed = false;
	if (outerEnd > 0) {
		double dx = (*srcCoords)[outerEnd].x - (*srcCoords)[1].x;
		double dy = (*srcCoords)[outerEnd].y - (*srcCoords)[1].y;
		closed = (fabs (dx) < 1e-9 && fabs (dy) < 1e-9);
	}
	Int32 extraClosedVertex = closed ? 0 : 1;
	Int32 totalCoords = hatchPoly.nCoords + extraClosedVertex;

	// 3. Set poly descriptor and floor
	element.header.floorInd = floorInd;
	element.slab.poly.nCoords   = totalCoords;
	element.slab.poly.nSubPolys = hatchPoly.nSubPolys;
	element.slab.poly.nArcs     = hatchPoly.nArcs;

	// 4. Allocate memo (1-based coords/pends, 0-based parcs; edgeTrims/sideMaterials -> defaults)
	memo.coords = reinterpret_cast<API_Coord**> (BMAllocateHandle ((totalCoords + 1) * sizeof (API_Coord), ALLOCATE_CLEAR, 0));
	memo.pends  = reinterpret_cast<Int32**> (BMAllocateHandle ((hatchPoly.nSubPolys + 1) * sizeof (Int32), ALLOCATE_CLEAR, 0));
	if (hatchPoly.nArcs > 0)
		memo.parcs = reinterpret_cast<API_PolyArc**> (BMAllocateHandle (hatchPoly.nArcs * sizeof (API_PolyArc), ALLOCATE_CLEAR, 0));
	else
		memo.parcs = nullptr;

	if (memo.coords == nullptr || memo.pends == nullptr || (hatchPoly.nArcs > 0 && memo.parcs == nullptr)) {
		ACAPI_DisposeElemMemoHdls (&memo);
		return APIERR_MEMFULL;
	}

	// 5. Copy coords 1-based
	Int32 dstIdx = 1;
	for (Int32 i = 1; i <= hatchPoly.nCoords; i++) {
		(*memo.coords)[dstIdx].x = (*srcCoords)[i].x;
		(*memo.coords)[dstIdx].y = (*srcCoords)[i].y;
		dstIdx++;
	}
	if (!closed) {
		(*memo.coords)[dstIdx].x = (*srcCoords)[1].x;
		(*memo.coords)[dstIdx].y = (*srcCoords)[1].y;
		dstIdx++;
	}

	// Copy pends 1-based
	for (Int32 sp = 1; sp <= hatchPoly.nSubPolys; sp++)
		(*memo.pends)[sp] = (*srcPends)[sp];
	if (!closed)
		(*memo.pends)[1] = totalCoords;

	// Copy arcs 0-based
	if (hatchPoly.nArcs > 0 && memo.parcs != nullptr) {
		for (Int32 i = 0; i < hatchPoly.nArcs; i++) {
			(*memo.parcs)[i].begIndex = (*srcParcs)[i].begIndex;
			(*memo.parcs)[i].endIndex = (*srcParcs)[i].endIndex;
			(*memo.parcs)[i].arcAngle = (*srcParcs)[i].arcAngle;
		}
	}

	err = ACAPI_Element_Create (&element, &memo);
	ACAPI_DisposeElemMemoHdls (&memo);
	return err;
}

GSErrCode Do_CreateSlabsFromHatches (void)
{
	GS::UniString title = GetResString (STR_RES_REPORT, RS_SLAB_TITLE);

	API_SelectionInfo selInfo;
	BNZeroMemory (&selInfo, sizeof (API_SelectionInfo));
	GS::Array<API_Neig> selNeigs;
	GSErrCode err = ACAPI_Selection_Get (&selInfo, &selNeigs, true, false, API_InsidePartially);
	if (err != NoError || selNeigs.IsEmpty ()) {
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_SLAB_NO_SEL)));
		return NoError;
	}

	UInt32 createdCount = 0;
	UInt32 failCount = 0;

	GS::HashSet<API_Guid> seenForSlabs;
	err = ACAPI_CallUndoableCommand ("Создание перекрытий из штриховок", [&] () -> GSErrCode {
		for (const API_Neig& neig : selNeigs) {
			if (seenForSlabs.Contains (neig.guid))
				continue;
			seenForSlabs.Add (neig.guid);

			API_Element elem = {};
			elem.header.guid = neig.guid;
			if (ACAPI_Element_Get (&elem) != NoError)
				continue;
			if (elem.header.type != API_HatchID)
				continue;

			API_ElementMemo memo = {};
			BNZeroMemory (&memo, sizeof (API_ElementMemo));
			err = ACAPI_Element_GetMemo (neig.guid, &memo, APIMemoMask_All);
			if (err != NoError)
				continue;
			if (memo.coords == nullptr || memo.pends == nullptr || elem.hatch.poly.nCoords < 3) {
				ACAPI_DisposeElemMemoHdls (&memo);
				continue;
			}

			err = CreateSlabFromHatchPoly (memo.coords, memo.pends, memo.parcs, elem.hatch.poly, elem.header.floorInd);
			if (err == NoError)
				createdCount++;
			else
				failCount++;

			ACAPI_DisposeElemMemoHdls (&memo);
		}
		return NoError;
	});

	if (createdCount == 0 && failCount == 0) {
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_SLAB_NO_SEL)));
		return NoError;
	}
	GS::UniString report;
	report.Append (GetResString (STR_RES_REPORT, RS_SLAB_CREATED));
	AppendNumber (report, createdCount);
	if (failCount > 0) {
		report.Append ("\n");
		report.Append (GetResString (STR_RES_REPORT, RS_SLAB_FAIL));
		AppendNumber (report, failCount);
	}
	ShowInfoAlert (FormatSafe (title + "\n" + report));
	if (selInfo.marquee.coords != nullptr)
		BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
	return NoError;
}


// -----------------------------------------------------------------------------
// Dimension chain through wall openings (static chain, wall start -> jambs -> end)
// -----------------------------------------------------------------------------

struct DimOpenInfo {
	API_Guid guid;
	API_ElemTypeID elemType; // API_WindowID or API_DoorID
	double loc;              // center along wall
	double w;                // clear width
};

struct CurrentStoryContext {
	bool	hasContext = false;
	short	actStory = 0;
	bool	hasStoryRange = false;
	double	storyBottom = 0.0;
	double	storyTop = 0.0;
};

static CurrentStoryContext GetCurrentStoryContext (void)
{
	CurrentStoryContext ctx;
	API_StoryInfo storyInfo = {};
	if (PC_GetStorySettings (&storyInfo) != NoError)
		return ctx;

	ctx.hasContext = true;
	ctx.actStory = storyInfo.actStory;

	if (storyInfo.data != nullptr) {
		const USize storyCount = static_cast<USize> (BMGetHandleSize (reinterpret_cast<GSConstHandle> (storyInfo.data)) / sizeof (API_StoryType));
		for (USize i = 0; i < storyCount; i++) {
			if ((*storyInfo.data)[i].index == storyInfo.actStory) {
				if (i + 1 < storyCount && (*storyInfo.data)[i + 1].level > (*storyInfo.data)[i].level + 1e-6) {
					ctx.hasStoryRange = true;
					ctx.storyBottom = (*storyInfo.data)[i].level;
					ctx.storyTop = (*storyInfo.data)[i + 1].level;
				}
				break;
			}
		}
		BMKillHandle (reinterpret_cast<GSHandle*> (&storyInfo.data));
	}

	return ctx;
}

static bool IsOpeningOnCurrentStory (const API_Element& op, const CurrentStoryContext& ctx)
{
	if (!ctx.hasContext)
		return true;
	if (!ctx.hasStoryRange)
		return op.header.floorInd == ctx.actStory;

	API_Box3D box = {};
	if (PC_CalcBounds (&op.header, &box) != NoError)
		return op.header.floorInd == ctx.actStory;

	const double spanZ = box.zMax - box.zMin;
	if (spanZ <= 1e-4)
		return op.header.floorInd == ctx.actStory;

	const double low = (box.zMin > ctx.storyBottom) ? box.zMin : ctx.storyBottom;
	const double high = (box.zMax < ctx.storyTop) ? box.zMax : ctx.storyTop;
	const double overlap = high - low;

	if (op.header.floorInd == ctx.actStory) {
		const double halfSpan = spanZ * 0.5;
		const double minOverlap = (halfSpan < 0.10) ? halfSpan : 0.10;
		return overlap > minOverlap;
	}

	// Cross-story openings or openings anchored to wall bottom while shifted to another story
	return (overlap >= spanZ * 0.5 - 1e-6) || (overlap > 0.40);
}

static bool BuildWallDimWitnessPoints (const API_Element& wallElem, const GS::Array<std::pair<double, double>>& intervals,
									   API_Coord& outBeg, double& outDx, double& outDy, GS::Array<double>& outPts)
{
	outBeg = wallElem.wall.begC;
	const API_Coord E = wallElem.wall.endC;
	const double dx = E.x - outBeg.x;
	const double dy = E.y - outBeg.y;
	const double L = sqrt (dx * dx + dy * dy);
	if (L < 1e-9)
		return false;
	outDx = dx / L;
	outDy = dy / L;

	GS::Array<double> dists;
	dists.Push (0.0);
	for (const auto& iv : intervals) {
		double l = iv.first;
		double r = iv.second;
		if (l < 0.0) l = 0.0;
		if (r > L) r = L;
		if (r - l < 1e-6)
			continue;
		dists.Push (l);
		dists.Push (r);
	}
	dists.Push (L);

	for (UInt32 i = 0; i < dists.GetSize (); i++) {
		for (UInt32 j = i + 1; j < dists.GetSize (); j++) {
			if (dists[j] < dists[i]) {
				double t = dists[i]; dists[i] = dists[j]; dists[j] = t;
			}
		}
	}
	outPts.Clear ();
	for (UInt32 i = 0; i < dists.GetSize (); i++) {
		if (i == 0 || fabs (dists[i] - outPts[outPts.GetSize () - 1]) > 1e-4)
			outPts.Push (dists[i]);
	}
	return outPts.GetSize () >= 2;
}

static GSErrCode InitWallDimChainElement (const API_Element& wallElem, short targetFloorInd,
										   const API_Coord& refC, double dx, double dy,
										   Int32 nDimElem, bool isStatic,
										   API_Element& element, API_ElementMemo& memo)
{
	element = {};
	memo = {};
	element.header.type = API_DimensionID;
	element.header.floorInd = targetFloorInd;
	element.header.layer = wallElem.header.layer;
	GSErrCode err = ACAPI_Element_GetDefaults (&element, &memo);
	if (err != NoError)
		return err;

	element.header.floorInd = targetFloorInd;
	element.dimension.dimAppear = APIApp_Normal;
	element.dimension.textPos = APIPos_Above;
	element.dimension.textWay = APIDir_Parallel;
	element.dimension.defStaticDim = isStatic;
	element.dimension.usedIn3D = false;
	element.dimension.horizontalText = false;
	element.dimension.refC = refC;
	element.dimension.direction.x = dx;
	element.dimension.direction.y = dy;
	element.dimension.nDimElem = nDimElem;

	memo.dimElems = reinterpret_cast<API_DimElem**> (BMAllocateHandle (nDimElem * sizeof (API_DimElem), ALLOCATE_CLEAR, 0));
	if (memo.dimElems == nullptr) {
		ACAPI_DisposeElemMemoHdls (&memo);
		return APIERR_MEMFULL;
	}
	return NoError;
}

static GSErrCode CreateDimChainForWall (const API_Element& wallElem, const GS::Array<std::pair<double, double>>& openings, short targetFloorInd)
{
	API_Coord B = {};
	double dx = 0.0, dy = 0.0;
	GS::Array<double> pts;
	if (!BuildWallDimWitnessPoints (wallElem, openings, B, dx, dy, pts))
		return APIERR_GENERAL;

	// Dimension line: offset 1.0 m along normal
	const double offset = 1.0;
	const double nx = -dy, ny = dx;
	API_Coord refC;
	refC.x = B.x + nx * offset;
	refC.y = B.y + ny * offset;

	API_Element element = {};
	API_ElementMemo memo = {};
	GSErrCode err = InitWallDimChainElement (wallElem, targetFloorInd, refC, dx, dy,
											  (Int32) pts.GetSize (), true, element, memo);
	if (err != NoError)
		return err;

	for (Int32 i = 0; i < element.dimension.nDimElem; i++) {
		double d = pts[(UInt32) i];
		API_Coord w;
		w.x = B.x + dx * d;
		w.y = B.y + dy * d;
		API_DimElem& de = (*memo.dimElems)[i];
		de.base.loc = w;
		de.note = element.dimension.defNote;
		de.witnessVal = element.dimension.defWitnessVal;
		de.witnessForm = element.dimension.defWitnessForm;
		de.fixedPos = true;
		de.pos.x = refC.x + dx * d;
		de.pos.y = refC.y + dy * d;
	}

	err = ACAPI_Element_Create (&element, &memo);
	ACAPI_DisposeElemMemoHdls (&memo);
	return err;
}

// -----------------------------------------------------------------------------
// Associative dimension chain: jambs stick to opening hole corners (WindHole/DoorHole),
// wall ends stay static. Falls back to static chain on any failure.
// -----------------------------------------------------------------------------

static bool FindHoleHotspot (const API_Guid& openGuid, API_ElemTypeID elemType, double jambDist,
							  const API_Coord& wallBeg, double ux, double uy, Int32& outInIndex, API_Coord& outCoord,
							  const API_Coord* preferNear = nullptr)
{
	GS::Array<API_ElementHotspot> hotspots;
	if (ACAPI_Element_GetHotspots (openGuid, &hotspots) != NoError)
		return false;

	API_NeigID holeID = (elemType == API_DoorID) ? APINeig_DoorHole : APINeig_WindHole;
	bool found = false;
	double bestDistSq = 1e30;
	for (const auto& hs : hotspots) {
		const API_Neig& neig = hs.first;
		if (neig.neigID != holeID)
			continue;
		double proj = (hs.second.x - wallBeg.x) * ux + (hs.second.y - wallBeg.y) * uy;
		if (fabs (proj - jambDist) > 0.01) // 1 cm tolerance
			continue;
		if (preferNear == nullptr) {
			outInIndex = neig.inIndex;
			outCoord.x = hs.second.x;
			outCoord.y = hs.second.y;
			return true;
		}
		const double dx = hs.second.x - preferNear->x;
		const double dy = hs.second.y - preferNear->y;
		const double dSq = dx * dx + dy * dy;
		if (!found || dSq < bestDistSq) {
			found = true;
			bestDistSq = dSq;
			outInIndex = neig.inIndex;
			outCoord.x = hs.second.x;
			outCoord.y = hs.second.y;
		}
	}
	return found;
}

static GSErrCode CreateAssocDimChainForWall (const API_Element& wallElem, const GS::Array<DimOpenInfo>& openings, short targetFloorInd)
{
	GS::Array<std::pair<double, double>> intervals;
	for (const auto& op : openings)
		intervals.Push (std::make_pair (op.loc - op.w / 2.0, op.loc + op.w / 2.0));

	API_Coord B = {};
	double dx = 0.0, dy = 0.0;
	GS::Array<double> pts;
	if (!BuildWallDimWitnessPoints (wallElem, intervals, B, dx, dy, pts))
		return APIERR_GENERAL;

	const double offset = 1.0;
	const double nx = -dy, ny = dx;
	API_Coord refC;
	refC.x = B.x + nx * offset;
	refC.y = B.y + ny * offset;

	API_Element element = {};
	API_ElementMemo memo = {};
	GSErrCode err = InitWallDimChainElement (wallElem, targetFloorInd, refC, dx, dy,
											  (Int32) pts.GetSize (), false, element, memo);
	if (err != NoError)
		return err;

	for (Int32 i = 0; i < element.dimension.nDimElem; i++) {
		double d = pts[(UInt32) i];
		API_DimElem& de = (*memo.dimElems)[i];
		de.note = element.dimension.defNote;
		de.witnessVal = element.dimension.defWitnessVal;
		de.witnessForm = element.dimension.defWitnessForm;

		bool isEnd = (i == 0 || i == element.dimension.nDimElem - 1);
		bool linked = false;
		if (!isEnd) {
			// Find opening jamb at this distance
			for (const auto& op : openings) {
				double l = op.loc - op.w / 2.0, r = op.loc + op.w / 2.0;
				if (fabs (d - l) > 1e-4 && fabs (d - r) > 1e-4)
					continue;
				Int32 holeIdx = 0;
				API_Coord hc;
				if (!FindHoleHotspot (op.guid, op.elemType, d, B, dx, dy, holeIdx, hc)) {
					ACAPI_DisposeElemMemoHdls (&memo);
					return APIERR_GENERAL; // hotspot not found -> whole wall falls back to static
				}
				de.base.base.type = API_ElemType (op.elemType);
				de.base.base.guid = op.guid;
				de.base.base.line = false;
				de.base.base.special = 1; // WindHole/DoorHole
				de.base.base.inIndex = holeIdx;
				de.base.loc = hc;
				de.fixedPos = false;
				de.pos.x = refC.x + dx * d;
				de.pos.y = refC.y + dy * d;
				linked = true;
				break;
			}
		}
		if (!linked) {
			// Wall end or unmatched jamb -> static point
			API_Coord w;
			w.x = B.x + dx * d;
			w.y = B.y + dy * d;
			de.base.loc = w;
			de.fixedPos = true;
			de.pos.x = refC.x + dx * d;
			de.pos.y = refC.y + dy * d;
		}
	}

	err = ACAPI_Element_Create (&element, &memo);
	ACAPI_DisposeElemMemoHdls (&memo);
	return err;
}

GSErrCode Do_DimChainWallOpenings (void)
{
	GS::UniString title = GetResString (STR_RES_REPORT, RS_DIMCHAIN_TITLE);

	API_SelectionInfo selInfo;
	BNZeroMemory (&selInfo, sizeof (API_SelectionInfo));
	GS::Array<API_Neig> selNeigs;
	GSErrCode err = ACAPI_Selection_Get (&selInfo, &selNeigs, true, false, API_InsidePartially);
	if (err != NoError || selNeigs.IsEmpty ()) {
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_DIMCHAIN_NO_SEL)));
		return NoError;
	}

	// Collect unique walls
	GS::HashSet<API_Guid> seen;
	GS::Array<API_Guid> walls;
	for (const API_Neig& neig : selNeigs) {
		if (seen.Contains (neig.guid))
			continue;
		seen.Add (neig.guid);
		API_Element elem = {};
		elem.header.guid = neig.guid;
		if (ACAPI_Element_Get (&elem) != NoError)
			continue;
		if (elem.header.type == API_WallID)
			walls.Push (neig.guid);
	}

	if (walls.IsEmpty ()) {
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_DIMCHAIN_NO_SEL)));
		return NoError;
	}

	const CurrentStoryContext storyCtx = GetCurrentStoryContext ();

	UInt32 createdCount = 0;
	UInt32 skippedCount = 0;
	UInt32 staticFallbackCount = 0;

	err = ACAPI_CallUndoableCommand ("Цепочка размеров проёмов", [&] () -> GSErrCode {
		for (const API_Guid& wallGuid : walls) {
			API_Element wall = {};
			wall.header.guid = wallGuid;
			if (ACAPI_Element_Get (&wall) != NoError) {
				skippedCount++;
				continue;
			}
			// Only straight normal walls
			if (wall.wall.type != APIWtyp_Normal || fabs (wall.wall.angle) > 1e-9) {
				skippedCount++;
				continue;
			}
			double dx = wall.wall.endC.x - wall.wall.begC.x;
			double dy = wall.wall.endC.y - wall.wall.begC.y;
			double L = sqrt (dx * dx + dy * dy);
			if (L < 1e-6) {
				skippedCount++;
				continue;
			}
			const short targetFloorInd = storyCtx.hasContext ? storyCtx.actStory : wall.header.floorInd;

		// Gather openings on the current story: windows + doors (+ generic openings by owner)
		GS::Array<DimOpenInfo> openInfos;
		GS::Array<std::pair<double, double>> openings; // for static fallback
		GS::Array<API_Guid> connGuids;
		PC_GetConnectedElements (wallGuid, API_WindowID, &connGuids);
		{
			GS::Array<API_Guid> doors;
			PC_GetConnectedElements (wallGuid, API_DoorID, &doors);
			for (const auto& g : doors) connGuids.Push (g);
		}
		for (const API_Guid& og : connGuids) {
			API_Element op = {};
			op.header.guid = og;
			if (ACAPI_Element_Get (&op) != NoError)
				continue;
			if (!IsOpeningOnCurrentStory (op, storyCtx))
				continue;
			double loc = -1.0, w = 0.0;
			API_ElemTypeID ot = API_ZombieElemID;
			if (op.header.type == API_WindowID) { loc = op.window.objLoc; w = op.window.openingBase.width; ot = API_WindowID; }
			else if (op.header.type == API_DoorID) { loc = op.door.objLoc; w = op.door.openingBase.width; ot = API_DoorID; }
			else continue;
			if (w < 1e-6) continue;
			DimOpenInfo info;
			info.guid = og; info.elemType = ot; info.loc = loc; info.w = w;
			openInfos.Push (info);
			openings.Push (std::make_pair (loc - w / 2.0, loc + w / 2.0));
		}
		// Generic API_OpeningID elements: position from frame basePoint projected on axis (static only)
		{
			GS::Array<API_Guid> genOps;
			PC_GetConnectedElements (wallGuid, API_OpeningID, &genOps);
			for (const API_Guid& og : genOps) {
				API_Element op = {};
				op.header.guid = og;
				if (ACAPI_Element_Get (&op) != NoError)
					continue;
				if (op.header.type != API_OpeningID)
					continue;
				if (!IsOpeningOnCurrentStory (op, storyCtx))
					continue;
				double w = op.opening.extrusionGeometryData.parameters.width;
				if (w < 1e-6) continue;
				API_Coord3D bp = op.opening.extrusionGeometryData.frame.basePoint;
				double ux = dx / L, uy = dy / L;
				double proj = (bp.x - wall.wall.begC.x) * ux + (bp.y - wall.wall.begC.y) * uy;
				openings.Push (std::make_pair (proj - w / 2.0, proj + w / 2.0));
			}
		}

		if (openings.IsEmpty ()) {
			skippedCount++;
			continue;
		}

		// Try associative first (jambs stick to openings), fallback to static
		if (!openInfos.IsEmpty () && CreateAssocDimChainForWall (wall, openInfos, targetFloorInd) == NoError) {
			createdCount++;
		} else if (CreateDimChainForWall (wall, openings, targetFloorInd) == NoError) {
			createdCount++;
			if (!openInfos.IsEmpty ())
				staticFallbackCount++;
		} else {
			skippedCount++;
		}
		}
		return NoError;
	});

	GS::UniString report;
	report.Append (GetResString (STR_RES_REPORT, RS_DIMCHAIN_CREATED));
	AppendNumber (report, createdCount);
	if (staticFallbackCount > 0) {
		report.Append (GS::UniString::Printf ("\n(static-цепочек: %u — associative не привязался)", staticFallbackCount));
	}
	if (skippedCount > 0) {
		report.Append ("\n");
		report.Append (GetResString (STR_RES_REPORT, RS_DIMCHAIN_SKIPPED));
		AppendNumber (report, skippedCount);
	}
	ShowInfoAlert (FormatSafe (title + "\n" + report));
	if (selInfo.marquee.coords != nullptr)
		BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
	return NoError;
}


// -----------------------------------------------------------------------------
// Dimension chain of thicknesses + gaps of selected parallel walls and/or columns.
// Wall faces are computed from ref line via offsetFromOutside (inIndex 11 / 21).
// Column faces use extreme floor-plan hotspots (associative APINeig_Colu) with
// an analytical fallback for circular/single-hotspot columns.
// -----------------------------------------------------------------------------

// Returns the coordinate of the given neig (best effort, used to identify the
// neig index of a wall face).
static bool GetNeigCoord (const API_Guid& guid, API_NeigID neigID, Int32 inIndex, API_Coord* outCoord)
{
	API_Neig neig = {};
	BNZeroMemory (&neig, sizeof (neig));
	neig.neigID = neigID;
	neig.guid = guid;
	neig.inIndex = inIndex;

	API_Coord3D coord3D = {};
	if (PC_NeigToCoord (&neig, &coord3D) != NoError)
		return false;

	outCoord->x = coord3D.x;
	outCoord->y = coord3D.y;
	return true;
}

// Distance from a point to the line going through 'pt' with the unit direction (ux, uy)
static double DistToLine (const API_Coord& coord, const API_Coord& pt, double ux, double uy)
{
	return fabs ((coord.x - pt.x) * (-uy) + (coord.y - pt.y) * ux);
}

// Identifies which wall face neig index (11 / 21) belongs to outside vs inside face.
static bool ResolveWallFaceNeigIndices (const API_Element& wall, const API_Coord& pOut, const API_Coord& pIn,
										double ux, double uy, Int32& outIdxOut, Int32& outIdxIn)
{
	outIdxOut = 11;
	outIdxIn = 21;
	double bestOut = 1e9, bestIn = 1e9;
	const Int32 indices[2] = { 11, 21 };
	const API_NeigID neigIDs[2] = { APINeig_WallOn, APINeig_WallPlOn };
	bool foundOut = false, foundIn = false;
	for (Int32 ii = 0; ii < 2; ii++) {
		for (Int32 ni = 0; ni < 2; ni++) {
			API_Coord nc = {};
			if (!GetNeigCoord (wall.header.guid, neigIDs[ni], indices[ii], &nc))
				continue;
			double distOut = DistToLine (nc, pOut, ux, uy);
			double distIn  = DistToLine (nc, pIn, ux, uy);
			const double tol = 1e-3; // 1 mm
			if (distOut < tol && distOut < bestOut) { bestOut = distOut; outIdxOut = indices[ii]; foundOut = true; }
			if (distIn  < tol && distIn  < bestIn)  { bestIn  = distIn;  outIdxIn  = indices[ii]; foundIn  = true; }
		}
	}
	if (!foundOut || !foundIn || outIdxOut == outIdxIn) {
		outIdxOut = 11;
		outIdxIn = 21;
		return false;
	}
	return true;
}

struct ChainFaceInfo {
	double			t;
	API_Coord		coord;
	API_ElemTypeID	elemType;
	API_Guid		elemGuid;
	bool			isLine;
	Int32			inIndex;
	bool			associative;
};

static bool CollectColumnChainFaces (const API_Element& col, double mx, double my, GS::Array<ChainFaceInfo>& outFaces)
{
	GS::Array<API_ElementHotspot> hotspots;
	if (ACAPI_Element_GetHotspots (col.header.guid, &hotspots) == NoError && !hotspots.IsEmpty ()) {
		bool hasMin = false, hasMax = false;
		double minT = 0.0, maxT = 0.0;
		API_Neig minNeig = {}, maxNeig = {};
		API_Coord minCoord = {}, maxCoord = {};

		for (const auto& hs : hotspots) {
			const API_Neig& neig = hs.first;
			if (neig.neigID == APINeig_None || neig.neigID == APINeig_ColuOn || neig.neigID == APINeig_ColumnSegmentOn)
				continue;

			const double t = hs.second.x * mx + hs.second.y * my;
			if (!hasMin || t < minT - 1e-6 || (fabs (t - minT) <= 1e-6 && minNeig.inIndex <= 0 && neig.inIndex > 0)) {
				hasMin = true;
				minT = t;
				minNeig = neig;
				minCoord = { hs.second.x, hs.second.y };
			}
			if (!hasMax || t > maxT + 1e-6 || (fabs (t - maxT) <= 1e-6 && maxNeig.inIndex <= 0 && neig.inIndex > 0)) {
				hasMax = true;
				maxT = t;
				maxNeig = neig;
				maxCoord = { hs.second.x, hs.second.y };
			}
		}

		if (hasMin && hasMax && (maxT - minT) > 1e-4) {
			auto makeFace = [&] (double t, const API_Coord& c, const API_Neig& neig) {
				ChainFaceInfo fi = {};
				fi.t = t;
				fi.coord = c;
				fi.elemType = (neig.neigID == APINeig_ColumnSegment) ? API_ColumnSegmentID : API_ColumnID;
				fi.elemGuid = (neig.guid != APINULLGuid) ? neig.guid : col.header.guid;
				fi.isLine = false;
				fi.inIndex = neig.inIndex;
				fi.associative = true;
				return fi;
			};
			outFaces.Push (makeFace (minT, minCoord, minNeig));
			outFaces.Push (makeFace (maxT, maxCoord, maxNeig));
			return true;
		}
	}

	// Analytical fallback (e.g. circular column exposing only center hotspot)
	API_ElementMemo colMemo = {};
	if (ACAPI_Element_GetMemo (col.header.guid, &colMemo) != NoError)
		return false;

	double projHalf = 0.0;
	API_Coord center = col.column.origoPos;
	if (col.column.nSegments > 0 && colMemo.columnSegments != nullptr) {
		const API_ColumnSegmentType& seg = colMemo.columnSegments[0];
		const double ven = (seg.venThick > 0.0) ? seg.venThick : 0.0;
		const double halfW = 0.5 * seg.assemblySegmentData.nominalWidth + ven;
		const double halfH = 0.5 * (seg.assemblySegmentData.circleBased
									? seg.assemblySegmentData.nominalWidth
									: seg.assemblySegmentData.nominalHeight) + ven;

		const int anchor = (col.column.coreAnchor >= 0 && col.column.coreAnchor <= 8) ? col.column.coreAnchor : 4;
		const int colIdx = anchor % 3;
		const int rowIdx = anchor / 3;
		const double lx = (1 - colIdx) * halfW;
		const double ly = (rowIdx - 1) * halfH;
		const double ca = cos (col.column.axisRotationAngle);
		const double sa = sin (col.column.axisRotationAngle);
		center.x += lx * ca - ly * sa;
		center.y += lx * sa + ly * ca;

		if (seg.assemblySegmentData.circleBased) {
			projHalf = halfW;
		} else {
			projHalf = halfW * fabs (ca * mx + sa * my) + halfH * fabs (-sa * mx + ca * my);
		}
	}
	ACAPI_DisposeElemMemoHdls (&colMemo);

	if (projHalf <= 1e-4)
		return false;

	const double cT = center.x * mx + center.y * my;
	auto makeStaticFace = [&] (double sign) {
		ChainFaceInfo fi = {};
		fi.t = cT + sign * projHalf;
		fi.coord = { center.x + sign * projHalf * mx, center.y + sign * projHalf * my };
		fi.elemType = API_ColumnID;
		fi.elemGuid = col.header.guid;
		fi.isLine = false;
		fi.inIndex = 0;
		fi.associative = false;
		return fi;
	};
	outFaces.Push (makeStaticFace (-1.0));
	outFaces.Push (makeStaticFace (1.0));
	return true;
}

static void ResolveColumnsDimensionAxis (const GS::Array<API_Element>& cols, double& outMx, double& outMy)
{
	double bestDistSq = -1.0;
	double dvx = 1.0, dvy = 0.0;
	for (UInt32 i = 0; i < cols.GetSize (); i++) {
		for (UInt32 j = i + 1; j < cols.GetSize (); j++) {
			const double dx = cols[j].column.origoPos.x - cols[i].column.origoPos.x;
			const double dy = cols[j].column.origoPos.y - cols[i].column.origoPos.y;
			const double dSq = dx * dx + dy * dy;
			if (dSq > bestDistSq) {
				bestDistSq = dSq;
				dvx = dx;
				dvy = dy;
			}
		}
	}

	const double ang = cols[0].column.axisRotationAngle;
	const double ux = cos (ang), uy = sin (ang);
	const double vx = -uy, vy = ux;

	if (bestDistSq > 1e-8) {
		const double dist = sqrt (bestDistSq);
		const double nx = dvx / dist;
		const double ny = dvy / dist;
		if (fabs (nx * ux + ny * uy) >= 0.996) {
			outMx = ux; outMy = uy;
		} else if (fabs (nx * vx + ny * vy) >= 0.996) {
			outMx = vx; outMy = vy;
		} else {
			outMx = nx; outMy = ny;
		}
	} else {
		outMx = ux; outMy = uy;
	}
}

GSErrCode Do_WallThicknessChain (void)
{
	GS::UniString title = GetResString (STR_RES_REPORT, RS_WALLCHAIN_TITLE);

	API_SelectionInfo selInfo;
	BNZeroMemory (&selInfo, sizeof (API_SelectionInfo));
	GS::Array<API_Neig> selNeigs;
	GSErrCode err = ACAPI_Selection_Get (&selInfo, &selNeigs, true, false, API_InsidePartially);
	if (err != NoError || selNeigs.IsEmpty ()) {
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_WALLCHAIN_NO_SEL)));
		return NoError;
	}

	// Collect unique straight walls and columns
	GS::HashSet<API_Guid> seen;
	GS::Array<API_Element> walls;
	GS::Array<API_Element> cols;
	for (const API_Neig& neig : selNeigs) {
		if (seen.Contains (neig.guid))
			continue;
		seen.Add (neig.guid);
		API_Element elem = {};
		elem.header.guid = neig.guid;
		if (ACAPI_Element_Get (&elem) != NoError)
			continue;
		if (elem.header.type == API_WallID) {
			if (elem.wall.type != APIWtyp_Normal || fabs (elem.wall.angle) > 1e-9)
				continue;
			if (fabs (elem.wall.thickness - elem.wall.thickness1) > 1e-6)
				continue; // trapezoid — non-parallel faces
			double dx = elem.wall.endC.x - elem.wall.begC.x;
			double dy = elem.wall.endC.y - elem.wall.begC.y;
			if (sqrt (dx * dx + dy * dy) < 1e-6)
				continue;
			walls.Push (elem);
		} else if (elem.header.type == API_ColumnID) {
			cols.Push (elem);
		}
	}

	if (walls.GetSize () + cols.GetSize () < 2) {
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_WALLCHAIN_NO_SEL)));
		return NoError;
	}

	// Keep walls parallel to the first wall (tolerance ~0.5 deg); if no walls, derive axis from columns
	GS::Array<API_Element> parWalls;
	UInt32 skippedCount = 0;
	double mx = 0.0, my = 0.0;
	if (!walls.IsEmpty ()) {
		double rdx = walls[0].wall.endC.x - walls[0].wall.begC.x;
		double rdy = walls[0].wall.endC.y - walls[0].wall.begC.y;
		double rL = sqrt (rdx * rdx + rdy * rdy);
		rdx /= rL; rdy /= rL;
		for (const auto& w : walls) {
			double dx = w.wall.endC.x - w.wall.begC.x;
			double dy = w.wall.endC.y - w.wall.begC.y;
			double L = sqrt (dx * dx + dy * dy);
			dx /= L; dy /= L;
			double cross = fabs (dx * rdy - dy * rdx); // sin of angle
			if (cross > 0.0087) { // > ~0.5 deg
				skippedCount++;
				continue;
			}
			parWalls.Push (w);
		}
		mx = -rdy;
		my = rdx;
	} else {
		ResolveColumnsDimensionAxis (cols, mx, my);
	}

	if (parWalls.GetSize () + cols.GetSize () < 2) {
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_WALLCHAIN_NO_SEL)));
		return NoError;
	}

	// Faces of each wall and column projected on dimension axis (mx, my)
	GS::Array<ChainFaceInfo> faceInfos;
	UInt32 unverifiedFaces = 0;
	for (const auto& w : parWalls) {
		double dx = w.wall.endC.x - w.wall.begC.x;
		double dy = w.wall.endC.y - w.wall.begC.y;
		double L = sqrt (dx * dx + dy * dy);
		double ux = dx / L, uy = dy / L;
		double nx = -uy, ny = ux;
		double s = w.wall.flipped ? -1.0 : 1.0;
		double dOut = w.wall.offsetFromOutside;
		double dIn = w.wall.thickness - w.wall.offsetFromOutside;
		// Face lines: point + dir; project beg points on axis
		double tOut = (w.wall.begC.x + nx * s * dOut) * mx + (w.wall.begC.y + ny * s * dOut) * my;
		double tIn  = (w.wall.begC.x - nx * s * dIn) * mx + (w.wall.begC.y - ny * s * dIn) * my;
		API_Coord pOut, pIn;
		pOut.x = w.wall.begC.x + nx * s * dOut; pOut.y = w.wall.begC.y + ny * s * dOut;
		pIn.x  = w.wall.begC.x - nx * s * dIn;  pIn.y  = w.wall.begC.y - ny * s * dIn;

		// Identify which neig index belongs to which face. The DevKit example uses
		// inIndex 11 / 21; the geometric correspondence is verified with the server,
		// and the default (11 = outside face, 21 = inside face) is the fallback.
		Int32 idxOut = 11, idxIn = 21;
		if (fabs (tOut - tIn) > 1e-6) {
			if (!ResolveWallFaceNeigIndices (w, pOut, pIn, ux, uy, idxOut, idxIn))
				unverifiedFaces++;
		}

		faceInfos.Push ({ tOut, pOut, API_WallID, w.header.guid, true, idxOut, true });
		faceInfos.Push ({ tIn,  pIn,  API_WallID, w.header.guid, true, idxIn,  true });
	}
	for (const auto& c : cols) {
		if (!CollectColumnChainFaces (c, mx, my, faceInfos))
			skippedCount++;
	}
	// Sort faces by t (keep points in sync)
	for (UInt32 i = 0; i < faceInfos.GetSize (); i++) {
		for (UInt32 j = i + 1; j < faceInfos.GetSize (); j++) {
			if (faceInfos[j].t < faceInfos[i].t) {
				ChainFaceInfo tmp = faceInfos[i]; faceInfos[i] = faceInfos[j]; faceInfos[j] = tmp;
			}
		}
	}
	// Merge near-duplicates (shared faces)
	GS::Array<double> pts;
	GS::Array<ChainFaceInfo> faceInfosMerged;
	for (UInt32 i = 0; i < faceInfos.GetSize (); i++) {
		if (i == 0 || fabs (faceInfos[i].t - faceInfosMerged[faceInfosMerged.GetSize () - 1].t) > 1e-4) {
			pts.Push (faceInfos[i].t);
			faceInfosMerged.Push (faceInfos[i]);
		}
	}
	if (pts.GetSize () < 2) {
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_WALLCHAIN_NO_SEL)));
		return NoError;
	}

	const API_Element& refElem = !parWalls.IsEmpty () ? parWalls[0] : cols[0];
	const CurrentStoryContext storyCtx = GetCurrentStoryContext ();
	const short targetFloorInd = storyCtx.hasContext ? storyCtx.actStory : refElem.header.floorInd;

	// Dimension line placement: exactly through the clicked point, or beyond
	// the average element center when the user pressed Esc (or input is unavailable).
	const double fallbackOffset = 1000.0;
	API_Coord linePoint;	// a point on the dimension line
	API_Coord clickPos = {};
	GSErrCode perr = PC_GetPoint (GetResString (STR_RES_REPORT, RS_WALLCHAIN_PROMPT), &clickPos, targetFloorInd);
	if (perr == NoError) {
		linePoint = clickPos;
	} else {
		API_Coord avg = { 0.0, 0.0 };
		UInt32 avgCount = 0;
		for (const auto& w : parWalls) {
			avg.x += (w.wall.begC.x + w.wall.endC.x) * 0.5;
			avg.y += (w.wall.begC.y + w.wall.endC.y) * 0.5;
			avgCount++;
		}
		for (const auto& c : cols) {
			avg.x += c.column.origoPos.x;
			avg.y += c.column.origoPos.y;
			avgCount++;
		}
		if (avgCount > 0) {
			avg.x /= static_cast<double> (avgCount);
			avg.y /= static_cast<double> (avgCount);
		}
		linePoint.x = avg.x + mx * fallbackOffset;
		linePoint.y = avg.y + my * fallbackOffset;
	}

	API_Coord refC = linePoint;
	// Projection of the dimension line point on the dimension axis
	const double tLine = linePoint.x * mx + linePoint.y * my;

	UInt32 createdCount = 0;
	API_Guid createdGuid = APINULLGuid;
	GSErrCode createErr = NoError;
	err = ACAPI_CallUndoableCommand ("Wall thickness chain", [&] () -> GSErrCode {
		API_Element element = {};
		API_ElementMemo memo = {};
		element.header.type = API_DimensionID;
		element.header.floorInd = targetFloorInd;
		element.header.layer = refElem.header.layer;
		if (ACAPI_Element_GetDefaults (&element, &memo) != NoError) {
			createErr = APIERR_GENERAL;
			return createErr;
		}
		element.header.floorInd = targetFloorInd;

		element.dimension.dimAppear = APIApp_Normal;
		element.dimension.textPos = APIPos_Above;
		element.dimension.textWay = APIDir_Parallel;
		element.dimension.defStaticDim = false; // associative
		element.dimension.usedIn3D = false;
		element.dimension.horizontalText = false;
		element.dimension.refC = refC;
		element.dimension.direction.x = mx;
		element.dimension.direction.y = my;
		element.dimension.nDimElem = (Int32) faceInfosMerged.GetSize ();

		memo.dimElems = reinterpret_cast<API_DimElem**> (BMAllocateHandle (element.dimension.nDimElem * sizeof (API_DimElem), ALLOCATE_CLEAR, 0));
		if (memo.dimElems == nullptr) {
			ACAPI_DisposeElemMemoHdls (&memo);
			createErr = APIERR_MEMFULL;
			return createErr;
		}

		for (Int32 i = 0; i < element.dimension.nDimElem; i++) {
			const ChainFaceInfo& fi = faceInfosMerged[(UInt32) i];
			API_DimElem& de = (*memo.dimElems)[i];
			de.base.loc = fi.coord;
			de.note = element.dimension.defNote;
			de.witnessVal = element.dimension.defWitnessVal;
			de.witnessForm = element.dimension.defWitnessForm;

			if (fi.associative) {
				de.base.base.type = API_ElemType (fi.elemType);
				de.base.base.guid = fi.elemGuid;
				de.base.base.line = fi.isLine;
				de.base.base.special = 0;
				de.base.base.inIndex = fi.inIndex;
				de.fixedPos = false;
			} else {
				de.fixedPos = true;
			}

			de.pos.x = linePoint.x + mx * (fi.t - tLine);
			de.pos.y = linePoint.y + my * (fi.t - tLine);
		}

		createErr = ACAPI_Element_Create (&element, &memo);
		if (createErr == NoError) {
			createdGuid = element.header.guid;
			createdCount++;
		}
		ACAPI_DisposeElemMemoHdls (&memo);
		return NoError;
	});

	PC_DeselectAll ();
	if (createdCount > 0)
		PC_SelectElement (createdGuid);

	GS::UniString report;
	if (createdCount > 0) {
		report.Append (GetResString (STR_RES_REPORT, RS_WALLCHAIN_CREATED));
		AppendNumber (report, createdCount);
	} else {
		report.Append (GetResString (STR_RES_REPORT, RS_WALLCHAIN_FAIL));
		report.Append (GS::UniString::Printf ("%d (0x%X)", (Int32) createErr, (unsigned int) (Int32) createErr));
	}
	if (unverifiedFaces > 0 && createdCount > 0) {
		report.Append ("\n");
		report.Append (GetResString (STR_RES_REPORT, RS_WALLCHAIN_NOASSOC));
	}
	if (skippedCount > 0) {
		report.Append ("\n");
		report.Append (GetResString (STR_RES_REPORT, RS_WALLCHAIN_SKIPPED));
		AppendNumber (report, skippedCount);
	}
	ShowInfoAlert (FormatSafe (title + "\n" + report));
	if (selInfo.marquee.coords != nullptr)
		BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
	return NoError;
}

// -----------------------------------------------------------------------------
// Door pier dimensions: from each jamb of selected doors to the nearest face of
// an abutting or intersecting wall along the host wall.
// -----------------------------------------------------------------------------

namespace {

struct LocalPt2D {
	double s;
	double n;
};

struct HostWallFrame {
	API_Element	wall;
	API_Coord	beg;
	double		L;
	double		ux, uy;
	double		nx, ny;
	double		nOut;
	double		nInBeg;
	double		nInEnd;
	double		nMin;
	double		nMax;

	bool Init (const API_Element& w)
	{
		if (w.header.type != API_WallID || w.wall.type != APIWtyp_Normal || fabs (w.wall.angle) > 1e-9)
			return false;
		const double dx = w.wall.endC.x - w.wall.begC.x;
		const double dy = w.wall.endC.y - w.wall.begC.y;
		L = sqrt (dx * dx + dy * dy);
		if (L < 1e-6)
			return false;

		wall = w;
		beg = w.wall.begC;
		ux = dx / L;
		uy = dy / L;
		nx = -uy;
		ny = ux;

		const double sFlip = w.wall.flipped ? -1.0 : 1.0;
		nOut = sFlip * w.wall.offsetFromOutside;
		nInBeg = -sFlip * (w.wall.thickness - w.wall.offsetFromOutside);
		nInEnd = -sFlip * (w.wall.thickness1 - w.wall.offsetFromOutside);

		nMin = nOut;
		if (nInBeg < nMin) nMin = nInBeg;
		if (nInEnd < nMin) nMin = nInEnd;

		nMax = nOut;
		if (nInBeg > nMax) nMax = nInBeg;
		if (nInEnd > nMax) nMax = nInEnd;
		return true;
	}

	LocalPt2D ToLocal (const API_Coord& p) const
	{
		return {
			(p.x - beg.x) * ux + (p.y - beg.y) * uy,
			(p.x - beg.x) * nx + (p.y - beg.y) * ny
		};
	}

	API_Coord FromLocal (double s, double n) const
	{
		return {
			beg.x + ux * s + nx * n,
			beg.y + uy * s + ny * n
		};
	}
};

struct AbutWallFace {
	double		s;
	API_Coord	coord;
	API_Guid	wallGuid;
	Int32		inIndex;
	bool		associative;
};

struct WallOpeningInterval {
	API_Guid	guid;
	double		sMin;
	double		sMax;
};

struct IntersectingStraightWall {
	API_Element	wall;
	API_Coord	corners[4]; // 0:OutBeg, 1:OutEnd, 2:InEnd, 3:InBeg
	LocalPt2D	local[4];
	double		wUx, wUy;
};

struct IntersectingPolyEdge {
	API_Guid	wallGuid;
	LocalPt2D	a;
	LocalPt2D	b;
};

struct PierDimEndpoint {
	double			s;
	API_Coord		coord;
	API_ElemTypeID	elemType;
	API_Guid		elemGuid;
	bool			isLine;
	char			special;
	Int32			inIndex;
	bool			associative;
};

static bool SegmentIntersectsRect2D (double s0, double n0, double s1, double n1,
									 double sMin, double sMax, double nMin, double nMax)
{
	const double ds = s1 - s0;
	const double dn = n1 - n0;
	double t0 = 0.0;
	double t1 = 1.0;

	const double p[4] = { -ds, ds, -dn, dn };
	const double q[4] = { s0 - sMin, sMax - s0, n0 - nMin, nMax - n0 };
	for (int i = 0; i < 4; i++) {
		if (fabs (p[i]) < 1e-12) {
			if (q[i] < 0.0)
				return false;
		} else {
			const double r = q[i] / p[i];
			if (p[i] < 0.0) {
				if (r > t1) return false;
				if (r > t0) t0 = r;
			} else {
				if (r < t0) return false;
				if (r < t1) t1 = r;
			}
		}
	}
	return t0 <= t1;
}

static bool PointInPoly2D (double s, double n, const LocalPt2D* pts, UInt32 count)
{
	bool inside = false;
	for (UInt32 i = 0, j = count - 1; i < count; j = i++) {
		const bool yi = (pts[i].n > n);
		const bool yj = (pts[j].n > n);
		if (yi != yj) {
			const double sInt = (pts[j].s - pts[i].s) * (n - pts[i].n) / (pts[j].n - pts[i].n) + pts[i].s;
			if (s < sInt)
				inside = !inside;
		}
	}
	return inside;
}

static bool BuildStraightWallQuad (const API_Element& w, API_Coord outCorners[4], double& outUx, double& outUy)
{
	if (w.header.type != API_WallID || w.wall.type != APIWtyp_Normal || fabs (w.wall.angle) > 1e-9)
		return false;

	const double dx = w.wall.endC.x - w.wall.begC.x;
	const double dy = w.wall.endC.y - w.wall.begC.y;
	const double wL = sqrt (dx * dx + dy * dy);
	if (wL < 1e-6)
		return false;

	outUx = dx / wL;
	outUy = dy / wL;
	const double wNx = -outUy;
	const double wNy = outUx;
	const double sFlip = w.wall.flipped ? -1.0 : 1.0;
	const double dOut = w.wall.offsetFromOutside;
	const double dInBeg = w.wall.thickness - dOut;
	const double dInEnd = w.wall.thickness1 - dOut;

	outCorners[0] = { w.wall.begC.x + wNx * sFlip * dOut,   w.wall.begC.y + wNy * sFlip * dOut };
	outCorners[1] = { w.wall.endC.x + wNx * sFlip * dOut,   w.wall.endC.y + wNy * sFlip * dOut };
	outCorners[2] = { w.wall.endC.x - wNx * sFlip * dInEnd, w.wall.endC.y - wNy * sFlip * dInEnd };
	outCorners[3] = { w.wall.begC.x - wNx * sFlip * dInBeg, w.wall.begC.y - wNy * sFlip * dInBeg };
	return true;
}

static bool ClipEdgeToNSpanAndEval (const LocalPt2D& a, const LocalPt2D& b,
									double nClipMin, double nClipMax,
									double nWallFace, double& outS)
{
	const double dn = b.n - a.n;
	double t0 = 0.0;
	double t1 = 1.0;
	if (fabs (dn) < 1e-12) {
		if (a.n < nClipMin || a.n > nClipMax)
			return false;
	} else {
		double rMin = (nClipMin - a.n) / dn;
		double rMax = (nClipMax - a.n) / dn;
		if (rMin > rMax) {
			const double tmp = rMin; rMin = rMax; rMax = tmp;
		}
		if (rMin > t0) t0 = rMin;
		if (rMax < t1) t1 = rMax;
		if (t0 > t1)
			return false;
	}

	const double n0 = a.n + dn * t0;
	const double s0 = a.s + (b.s - a.s) * t0;
	const double n1 = a.n + dn * t1;
	const double s1 = a.s + (b.s - a.s) * t1;

	const double lowN = (n0 < n1) ? n0 : n1;
	const double highN = (n0 > n1) ? n0 : n1;
	if (fabs (n1 - n0) > 1e-9 && nWallFace >= lowN - 1e-9 && nWallFace <= highN + 1e-9) {
		const double ratio = (nWallFace - n0) / (n1 - n0);
		outS = s0 + (s1 - s0) * ratio;
	} else {
		outS = (fabs (n0 - nWallFace) <= fabs (n1 - nWallFace)) ? s0 : s1;
	}
	return true;
}

static void AnalyzeHostWallAbutments (const HostWallFrame& hf, const GS::Array<API_Element>& allWalls,
									  GS::Array<AbutWallFace>& outFaces, double& outSideSign, double& outNWallFace)
{
	outFaces.Clear ();
	const double kContactTol = 0.015; // 1.5 cm tolerance for wall joints
	const double sBoxMin = -kContactTol;
	const double sBoxMax = hf.L + kContactTol;
	const double nBoxMin = hf.nMin - kContactTol;
	const double nBoxMax = hf.nMax + kContactTol;
	const double nMid = 0.5 * (hf.nMin + hf.nMax);

	UInt32 minusSideWalls = 0;
	UInt32 plusSideWalls = 0;
	GS::Array<IntersectingStraightWall> hitStraight;
	GS::Array<IntersectingPolyEdge> hitPolyEdges;

	for (const auto& w : allWalls) {
		if (w.header.guid == hf.wall.header.guid)
			continue;

		if (w.wall.type == APIWtyp_Normal && fabs (w.wall.angle) <= 1e-9) {
			IntersectingStraightWall isw = {};
			isw.wall = w;
			if (!BuildStraightWallQuad (w, isw.corners, isw.wUx, isw.wUy))
				continue;

			const double cross = fabs (isw.wUx * hf.uy - isw.wUy * hf.ux);
			if (cross < 0.05) // skip parallel walls (< ~2.9 deg)
				continue;

			double wSMin = 1e30, wSMax = -1e30, wNMin = 1e30, wNMax = -1e30;
			for (int k = 0; k < 4; k++) {
				isw.local[k] = hf.ToLocal (isw.corners[k]);
				if (isw.local[k].s < wSMin) wSMin = isw.local[k].s;
				if (isw.local[k].s > wSMax) wSMax = isw.local[k].s;
				if (isw.local[k].n < wNMin) wNMin = isw.local[k].n;
				if (isw.local[k].n > wNMax) wNMax = isw.local[k].n;
			}
			if (wSMax < sBoxMin || wSMin > sBoxMax || wNMax < nBoxMin || wNMin > nBoxMax)
				continue;

			bool intersects = false;
			for (int k = 0; k < 4; k++) {
				const LocalPt2D& a = isw.local[k];
				const LocalPt2D& b = isw.local[(k + 1) % 4];
				if (SegmentIntersectsRect2D (a.s, a.n, b.s, b.n, sBoxMin, sBoxMax, nBoxMin, nBoxMax)) {
					intersects = true;
					break;
				}
			}
			if (!intersects) {
				if (PointInPoly2D (0.0, nMid, isw.local, 4) || PointInPoly2D (hf.L, nMid, isw.local, 4))
					intersects = true;
			}
			if (!intersects)
				continue;

			if (wNMin < hf.nMin - 0.05) minusSideWalls++;
			if (wNMax > hf.nMax + 0.05) plusSideWalls++;
			hitStraight.Push (isw);
		} else if (w.wall.type == APIWtyp_Poly) {
			API_ElementMemo wMemo = {};
			if (ACAPI_Element_GetMemo (w.header.guid, &wMemo, APIMemoMask_Polygon) != NoError)
				continue;
			if (wMemo.coords != nullptr && wMemo.pends != nullptr && w.wall.poly.nSubPolys >= 1) {
				const Int32 nVerts = (*wMemo.pends)[w.wall.poly.nSubPolys];
				GS::Array<LocalPt2D> outerPts;
				GS::Array<IntersectingPolyEdge> candidateEdges;
				double wNMin = 1e30, wNMax = -1e30;
				bool intersects = false;

				Int32 begInd = 1;
				for (Int32 sp = 1; sp <= w.wall.poly.nSubPolys; sp++) {
					const Int32 endInd = (*wMemo.pends)[sp];
					if (endInd > begInd && endInd <= nVerts) {
						if (sp == 1) {
							for (Int32 vi = begInd; vi <= endInd; vi++) {
								const LocalPt2D lp = hf.ToLocal ((*wMemo.coords)[vi]);
								outerPts.Push (lp);
								if (lp.n < wNMin) wNMin = lp.n;
								if (lp.n > wNMax) wNMax = lp.n;
							}
						}
						for (Int32 vi = begInd; vi < endInd; vi++) {
							const LocalPt2D a = hf.ToLocal ((*wMemo.coords)[vi]);
							const LocalPt2D b = hf.ToLocal ((*wMemo.coords)[vi + 1]);
							if (SegmentIntersectsRect2D (a.s, a.n, b.s, b.n, sBoxMin, sBoxMax, nBoxMin, nBoxMax))
								intersects = true;
							const double es = b.s - a.s;
							const double en = b.n - a.n;
							const double eLen = sqrt (es * es + en * en);
							if (eLen > 1e-6 && fabs (en / eLen) >= 0.05)
								candidateEdges.Push ({ w.header.guid, a, b });
						}
					}
					begInd = endInd + 1;
				}
				if (!intersects && !outerPts.IsEmpty ()) {
					if (PointInPoly2D (0.0, nMid, &outerPts[0], outerPts.GetSize ()) ||
						PointInPoly2D (hf.L, nMid, &outerPts[0], outerPts.GetSize ()))
						intersects = true;
				}
				if (intersects) {
					if (wNMin < hf.nMin - 0.05) minusSideWalls++;
					if (wNMax > hf.nMax + 0.05) plusSideWalls++;
					for (const auto& ce : candidateEdges)
						hitPolyEdges.Push (ce);
				}
			}
			ACAPI_DisposeElemMemoHdls (&wMemo);
		}
	}

	if (minusSideWalls != plusSideWalls)
		outSideSign = (minusSideWalls > plusSideWalls) ? -1.0 : 1.0;
	else
		outSideSign = -1.0;

	outNWallFace = (outSideSign > 0.0) ? hf.nMax : hf.nMin;

	for (const auto& isw : hitStraight) {
		const bool isUniform = fabs (isw.wall.wall.thickness - isw.wall.wall.thickness1) <= 1e-6;
		const bool isPerp = (fabs (isw.wUx * hf.ux + isw.wUy * hf.uy) <= 0.0087); // within ~0.5 deg of 90 deg
		Int32 idxOut = 11, idxIn = 21;
		bool assoc = false;
		if (isUniform && isPerp)
			assoc = ResolveWallFaceNeigIndices (isw.wall, isw.corners[0], isw.corners[3], isw.wUx, isw.wUy, idxOut, idxIn);

		const LocalPt2D faceA[2] = { isw.local[0], isw.local[3] };
		const LocalPt2D faceB[2] = { isw.local[1], isw.local[2] };
		const Int32 faceIdx[2]   = { idxOut, idxIn };
		for (int fi = 0; fi < 2; fi++) {
			double sFace = 0.0;
			if (!ClipEdgeToNSpanAndEval (faceA[fi], faceB[fi], nBoxMin, nBoxMax, outNWallFace, sFace))
				continue;
			if (sFace < sBoxMin || sFace > sBoxMax)
				continue;

			AbutWallFace af = {};
			af.s = sFace;
			af.coord = hf.FromLocal (sFace, outNWallFace);
			af.wallGuid = isw.wall.header.guid;
			af.inIndex = faceIdx[fi];
			af.associative = assoc;
			outFaces.Push (af);
		}
	}

	for (const auto& pe : hitPolyEdges) {
		double sFace = 0.0;
		if (!ClipEdgeToNSpanAndEval (pe.a, pe.b, nBoxMin, nBoxMax, outNWallFace, sFace))
			continue;
		if (sFace < sBoxMin || sFace > sBoxMax)
			continue;

		AbutWallFace af = {};
		af.s = sFace;
		af.coord = hf.FromLocal (sFace, outNWallFace);
		af.wallGuid = pe.wallGuid;
		af.inIndex = 0;
		af.associative = false;
		outFaces.Push (af);
	}
}

static void CollectHostWallOpenings (const HostWallFrame& hf, const CurrentStoryContext& storyCtx,
									 GS::Array<WallOpeningInterval>& outIntervals)
{
	outIntervals.Clear ();
	const API_ElemTypeID opTypes[3] = { API_DoorID, API_WindowID, API_OpeningID };
	for (int ti = 0; ti < 3; ti++) {
		GS::Array<API_Guid> guids;
		PC_GetConnectedElements (hf.wall.header.guid, opTypes[ti], &guids);
		for (const API_Guid& og : guids) {
			API_Element op = {};
			op.header.guid = og;
			if (ACAPI_Element_Get (&op) != NoError)
				continue;
			if (!IsOpeningOnCurrentStory (op, storyCtx))
				continue;

			double sMin = 0.0, sMax = 0.0;
			if (op.header.type == API_DoorID || op.header.type == API_WindowID) {
				const double loc = (op.header.type == API_DoorID) ? op.door.objLoc : op.window.objLoc;
				const double w = (op.header.type == API_DoorID) ? op.door.openingBase.width : op.window.openingBase.width;
				if (w < 1e-6)
					continue;
				sMin = loc - w * 0.5;
				sMax = loc + w * 0.5;
			} else if (op.header.type == API_OpeningID) {
				const double w = op.opening.extrusionGeometryData.parameters.width;
				if (w < 1e-6)
					continue;
				const API_Coord3D bp = op.opening.extrusionGeometryData.frame.basePoint;
				const double proj = (bp.x - hf.beg.x) * hf.ux + (bp.y - hf.beg.y) * hf.uy;
				sMin = proj - w * 0.5;
				sMax = proj + w * 0.5;
			} else {
				continue;
			}
			outIntervals.Push ({ og, sMin, sMax });
		}
	}
}

static bool HasInterveningOpening (const GS::Array<WallOpeningInterval>& openings, const API_Guid& selfDoorGuid,
									double sStart, double sEnd)
{
	const double low = (sStart < sEnd) ? sStart : sEnd;
	const double high = (sStart > sEnd) ? sStart : sEnd;
	for (const auto& op : openings) {
		if (op.guid == selfDoorGuid)
			continue;
		if (op.sMax > low + 0.002 && op.sMin < high - 0.002)
			return true;
	}
	return false;
}

static GSErrCode CreateSingleDoorPierDimension (const HostWallFrame& hf, short targetFloorInd,
												double dimDx, double dimDy, double nLine,
												const PierDimEndpoint& endA, const PierDimEndpoint& endB,
												bool& outUsedStaticFallback)
{
	outUsedStaticFallback = false;

	const API_Coord lineA = hf.FromLocal (endA.s, nLine);
	const API_Coord lineB = hf.FromLocal (endB.s, nLine);
	const double tA = lineA.x * dimDx + lineA.y * dimDy;
	const double tB = lineB.x * dimDx + lineB.y * dimDy;

	const PierDimEndpoint* pts[2] = { &endA, &endB };
	API_Coord posPts[2] = { lineA, lineB };
	if (tB < tA) {
		pts[0] = &endB;
		pts[1] = &endA;
		posPts[0] = lineB;
		posPts[1] = lineA;
	}

	auto tryCreate = [&] (bool forceStatic) -> GSErrCode {
		API_Element element = {};
		API_ElementMemo memo = {};
		GSErrCode err = InitWallDimChainElement (hf.wall, targetFloorInd, posPts[0], dimDx, dimDy,
												  2, forceStatic, element, memo);
		if (err != NoError)
			return err;

		for (Int32 i = 0; i < 2; i++) {
			const PierDimEndpoint& ep = *pts[i];
			API_DimElem& de = (*memo.dimElems)[i];
			de.note = element.dimension.defNote;
			de.witnessVal = element.dimension.defWitnessVal;
			de.witnessForm = element.dimension.defWitnessForm;
			de.pos = posPts[i];

			if (!forceStatic && ep.associative) {
				de.base.base.type = API_ElemType (ep.elemType);
				de.base.base.guid = ep.elemGuid;
				de.base.base.line = ep.isLine;
				de.base.base.special = ep.special;
				de.base.base.inIndex = ep.inIndex;
				de.base.loc = ep.coord;
				de.fixedPos = false;
			} else {
				de.base.loc = ep.coord;
				de.fixedPos = true;
			}
		}

		err = ACAPI_Element_Create (&element, &memo);
		ACAPI_DisposeElemMemoHdls (&memo);
		return err;
	};

	const bool canTryAssoc = endA.associative || endB.associative;
	if (canTryAssoc) {
		if (tryCreate (false) == NoError)
			return NoError;
		outUsedStaticFallback = true;
	}
	return tryCreate (true);
}

} // namespace

GSErrCode Do_DimDoorPiers (void)
{
	GS::UniString title = GetResString (STR_RES_REPORT, RS_DOORPIER_TITLE);

	API_SelectionInfo selInfo;
	BNZeroMemory (&selInfo, sizeof (API_SelectionInfo));
	GS::Array<API_Neig> selNeigs;
	GSErrCode err = ACAPI_Selection_Get (&selInfo, &selNeigs, true, false, API_InsidePartially);
	if (err != NoError || selNeigs.IsEmpty ()) {
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_DOORPIER_NO_SEL)));
		return NoError;
	}

	const CurrentStoryContext storyCtx = GetCurrentStoryContext ();

	struct DoorGroup {
		API_Element				hostWall;
		GS::Array<API_Element>	doors;
	};

	GS::HashSet<API_Guid> seen;
	GS::HashTable<API_Guid, UInt32> wallToGroup;
	GS::Array<DoorGroup> groups;
	UInt32 selectedDoorCount = 0;
	UInt32 skippedDoors = 0;

	for (const API_Neig& neig : selNeigs) {
		if (seen.Contains (neig.guid))
			continue;
		seen.Add (neig.guid);

		API_Element elem = {};
		elem.header.guid = neig.guid;
		if (ACAPI_Element_Get (&elem) != NoError)
			continue;
		if (elem.header.type != API_DoorID)
			continue;

		selectedDoorCount++;
		if (!IsOpeningOnCurrentStory (elem, storyCtx)) {
			skippedDoors++;
			continue;
		}
		if (elem.door.openingBase.width < 1e-6 || elem.door.owner == APINULLGuid) {
			skippedDoors++;
			continue;
		}

		API_Element hostWall = {};
		hostWall.header.guid = elem.door.owner;
		if (ACAPI_Element_Get (&hostWall) != NoError ||
			hostWall.header.type != API_WallID ||
			hostWall.wall.type != APIWtyp_Normal ||
			fabs (hostWall.wall.angle) > 1e-9)
		{
			skippedDoors++;
			continue;
		}

		UInt32 grpIdx = 0;
		if (wallToGroup.Get (hostWall.header.guid, &grpIdx)) {
			groups[grpIdx].doors.Push (elem);
		} else {
			DoorGroup dg;
			dg.hostWall = hostWall;
			dg.doors.Push (elem);
			grpIdx = groups.GetSize ();
			groups.Push (dg);
			wallToGroup.Add (hostWall.header.guid, grpIdx);
		}
	}

	if (selectedDoorCount == 0) {
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_DOORPIER_NO_SEL)));
		return NoError;
	}

	GS::Array<API_Guid> allWallGuids;
	ACAPI_Element_GetElemList (API_WallID, &allWallGuids,
							   APIFilt_OnVisLayer | APIFilt_OnActFloor | APIFilt_IsVisibleByRenovation);
	GS::Array<API_Element> allWalls;
	for (const API_Guid& wg : allWallGuids) {
		API_Element w = {};
		w.header.guid = wg;
		if (ACAPI_Element_Get (&w) == NoError && w.header.type == API_WallID)
			allWalls.Push (w);
	}

	const double kMinPierLen = 0.002; // 2 mm
	const double kDimOffset = 0.35;   // 350 mm from wall face

	UInt32 createdCount = 0;
	UInt32 staticFallbackCount = 0;
	UInt32 failedCount = 0;

	err = ACAPI_CallUndoableCommand ("Размеры простенков", [&] () -> GSErrCode {
		for (const auto& grp : groups) {
			HostWallFrame hf = {};
			if (!hf.Init (grp.hostWall)) {
				skippedDoors += grp.doors.GetSize ();
				continue;
			}

			GS::Array<AbutWallFace> abutFaces;
			double sideSign = -1.0;
			double nWallFace = hf.nMin;
			AnalyzeHostWallAbutments (hf, allWalls, abutFaces, sideSign, nWallFace);
			if (abutFaces.IsEmpty ())
				continue;

			GS::Array<WallOpeningInterval> hostOpenings;
			CollectHostWallOpenings (hf, storyCtx, hostOpenings);

			double dimDx = hf.ux;
			double dimDy = hf.uy;
			if (dimDx < -1e-6 || (fabs (dimDx) <= 1e-6 && dimDy < 0.0)) {
				dimDx = -dimDx;
				dimDy = -dimDy;
			}
			const double nLine = nWallFace + sideSign * kDimOffset;
			const short targetFloorInd = storyCtx.hasContext ? storyCtx.actStory : hf.wall.header.floorInd;

			for (const auto& door : grp.doors) {
				const double halfW = door.door.openingBase.width * 0.5;
				double sL = door.door.objLoc - halfW;
				double sR = door.door.objLoc + halfW;

				const API_Coord nearL = hf.FromLocal (sL, nWallFace);
				const API_Coord nearR = hf.FromLocal (sR, nWallFace);

				Int32 holeIdxL = 0, holeIdxR = 0;
				API_Coord holeCoordL = {}, holeCoordR = {};
				const bool hasHsL = FindHoleHotspot (door.header.guid, API_DoorID, sL, hf.beg, hf.ux, hf.uy, holeIdxL, holeCoordL, &nearL);
				const bool hasHsR = FindHoleHotspot (door.header.guid, API_DoorID, sR, hf.beg, hf.ux, hf.uy, holeIdxR, holeCoordR, &nearR);
				if (hasHsL)
					sL = hf.ToLocal (holeCoordL).s;
				if (hasHsR)
					sR = hf.ToLocal (holeCoordR).s;

				auto makeDoorEp = [&] (double sDoor, bool hasHs, Int32 holeIdx, const API_Coord& holeCoord) {
					PierDimEndpoint ep = {};
					ep.s = sDoor;
					ep.coord = hasHs ? holeCoord : hf.FromLocal (sDoor, nWallFace);
					ep.elemType = API_DoorID;
					ep.elemGuid = door.header.guid;
					ep.isLine = false;
					ep.special = 1;
					ep.inIndex = holeIdx;
					ep.associative = hasHs;
					return ep;
				};

				auto makeWallEp = [&] (const AbutWallFace& f) {
					PierDimEndpoint ep = {};
					ep.s = f.s;
					ep.coord = f.coord;
					ep.elemType = API_WallID;
					ep.elemGuid = f.wallGuid;
					ep.isLine = true;
					ep.special = 0;
					ep.inIndex = f.inIndex;
					ep.associative = f.associative;
					return ep;
				};

				// Left side (-s): nearest abutting wall face with f.s <= sL + 1mm
				Int32 bestLeftIdx = -1;
				for (UInt32 fi = 0; fi < abutFaces.GetSize (); fi++) {
					if (abutFaces[fi].s <= sL + 1e-3) {
						if (bestLeftIdx < 0 || abutFaces[fi].s > abutFaces[(UInt32) bestLeftIdx].s)
							bestLeftIdx = (Int32) fi;
					}
				}
				if (bestLeftIdx >= 0) {
					const AbutWallFace& f = abutFaces[(UInt32) bestLeftIdx];
					if (sL - f.s >= kMinPierLen && !HasInterveningOpening (hostOpenings, door.header.guid, f.s, sL)) {
						bool usedFallback = false;
						if (CreateSingleDoorPierDimension (hf, targetFloorInd, dimDx, dimDy, nLine,
														   makeWallEp (f), makeDoorEp (sL, hasHsL, holeIdxL, holeCoordL),
														   usedFallback) == NoError)
						{
							createdCount++;
							if (usedFallback)
								staticFallbackCount++;
						} else {
							failedCount++;
						}
					}
				}

				// Right side (+s): nearest abutting wall face with f.s >= sR - 1mm
				Int32 bestRightIdx = -1;
				for (UInt32 fi = 0; fi < abutFaces.GetSize (); fi++) {
					if (abutFaces[fi].s >= sR - 1e-3) {
						if (bestRightIdx < 0 || abutFaces[fi].s < abutFaces[(UInt32) bestRightIdx].s)
							bestRightIdx = (Int32) fi;
					}
				}
				if (bestRightIdx >= 0) {
					const AbutWallFace& f = abutFaces[(UInt32) bestRightIdx];
					if (f.s - sR >= kMinPierLen && !HasInterveningOpening (hostOpenings, door.header.guid, sR, f.s)) {
						bool usedFallback = false;
						if (CreateSingleDoorPierDimension (hf, targetFloorInd, dimDx, dimDy, nLine,
														   makeDoorEp (sR, hasHsR, holeIdxR, holeCoordR), makeWallEp (f),
														   usedFallback) == NoError)
						{
							createdCount++;
							if (usedFallback)
								staticFallbackCount++;
						} else {
							failedCount++;
						}
					}
				}
			}
		}
		return NoError;
	});

	GS::UniString report;
	if (createdCount > 0) {
		report.Append (GetResString (STR_RES_REPORT, RS_DOORPIER_CREATED));
		AppendNumber (report, createdCount);
	} else {
		report.Append (GetResString (STR_RES_REPORT, RS_DOORPIER_NONE));
	}
	if (staticFallbackCount > 0) {
		report.Append (GS::UniString::Printf ("\n(static-размеров: %u — associative не привязался)", staticFallbackCount));
	}
	if (skippedDoors > 0) {
		report.Append ("\n");
		report.Append (GetResString (STR_RES_REPORT, RS_DOORPIER_SKIPPED));
		AppendNumber (report, skippedDoors);
	}
	if (failedCount > 0) {
		report.Append (GS::UniString::Printf ("\nНе удалось создать размеров: %u", failedCount));
	}
	ShowInfoAlert (FormatSafe (title + "\n" + report));
	if (selInfo.marquee.coords != nullptr)
		BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
	return NoError;
}

GSErrCode Do_CalcLineLengths (void)
{
	GS::UniString title = GetResString (STR_RES_REPORT, RS_LINE_TITLE);

	// 0. Only the 2D drawing databases can contain hatches and lines
	API_WindowInfo windowInfo = {};
	if (PC_GetCurrentWindow (&windowInfo) != NoError || !IsMeasurementDatabaseType (windowInfo.typeID)) {

		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_MEASURE_WRONG_WINDOW)));
		return NoError;
	}

	MeasurementDatabaseGuard dbGuard;

	// 1. Get selection (locked / read-only elements are measured as well)
	API_SelectionInfo selInfo;
	BNZeroMemory (&selInfo, sizeof (API_SelectionInfo));
	GS::Array<API_Neig> selNeigs;
	GSErrCode err = ACAPI_Selection_Get (&selInfo, &selNeigs, false, false, API_InsidePartially);



	if (err != NoError || selNeigs.IsEmpty ()) {
		DisposeSelectionInfo (selInfo);
		ShowInfoAlert (FormatSafe (title + "\n" +
			GetResString (STR_RES_REPORT, selNeigs.IsEmpty () ? RS_MEASURE_EMPTY_SEL : RS_LINE_NO_SEL)));
		return NoError;
	}

	double totalLen = 0.0;
	UInt32 lineCount = 0;
	UInt32 modelOrDrawingCount = 0;
	UInt32 unresolvedCount = 0;

	GS::Array<LineGroupKey> groupKeys;
	GS::Array<LineGroupData> groupData;

	for (const API_Neig& neig : selNeigs) {
		const API_ElemTypeID typeID = GetElementTypeID (neig.guid);

		if (typeID == API_ZombieElemID) {
			unresolvedCount++;
			continue;
		}

		const bool isMeasurable = (typeID == API_LineID || typeID == API_ArcID ||
								   typeID == API_CircleID || typeID == API_PolyLineID);
		if (!isMeasurable) {
			if (IsModelOrDrawingPart (typeID))
				modelOrDrawingCount++;
			continue;
		}

		API_Element elem;
		BNZeroMemory (&elem, sizeof (API_Element));
		elem.header.guid = neig.guid;
		if (ACAPI_Element_Get (&elem) != NoError) {
			unresolvedCount++;
			continue;
		}

		double len = 0.0;

		// Grouping attributes: line type + effective pen (colour) index
		API_AttributeIndex ltypeInd = PC_AttrIndex (0);
		short penIndex = 0;

		if (typeID == API_LineID) {
			ltypeInd = elem.line.ltypeInd;
			penIndex = elem.line.linePen.GetEffectiveColorIndex ();

			double dx = elem.line.endC.x - elem.line.begC.x;
			double dy = elem.line.endC.y - elem.line.begC.y;
			len = sqrt (dx * dx + dy * dy);

		} else if (typeID == API_ArcID || typeID == API_CircleID) {
			ltypeInd = elem.arc.ltypeInd;
			penIndex = elem.arc.linePen.GetEffectiveColorIndex ();

			// A circle is a full ellipse: same structure, whole range of angle
			const bool wholeArc = (typeID == API_CircleID) || elem.arc.whole;
			const double a = elem.arc.r;
			const double b = a * elem.arc.ratio;

			const Int32 N = 100;
			const double t0 = wholeArc ? 0.0 : elem.arc.begAng;
			double step = wholeArc ? 2.0 * M_PI : (elem.arc.endAng - elem.arc.begAng);
			if (!wholeArc && fabs (step) > M_PI)
				step = (step > 0) ? -(2.0 * M_PI - fabs (step)) : (2.0 * M_PI - fabs (step));

			double dt = step / N;
			double sum = 0.0;
			for (Int32 i = 0; i <= N; i++) {
				double t = t0 + i * dt;
				double w = (i == 0 || i == N) ? 1.0 : (i % 2 == 0) ? 2.0 : 4.0;
				double dx = -a * sin (t);
				double dy = b * cos (t);
				sum += w * sqrt (dx * dx + dy * dy);
			}
			len = fabs (sum * dt / 3.0);

		} else if (typeID == API_PolyLineID) {
			ltypeInd = elem.polyLine.ltypeInd;
			penIndex = elem.polyLine.linePen.GetEffectiveColorIndex ();

			API_ElementMemo memo;
			if (GetMeasurementMemo (neig.guid, &memo) == NoError && memo.coords != nullptr) {
				Int32 nCoords = elem.polyLine.poly.nCoords;
				Int32 nArcs = elem.polyLine.poly.nArcs;

				if (nArcs > 0 && memo.parcs != nullptr) {
					// Build set of arc interior points to skip
					GS::HashSet<Int32> arcInterior;
					for (Int32 a = 0; a < nArcs; a++) {
						const API_PolyArc& arc = (*memo.parcs)[a];
						for (Int32 idx = arc.begIndex + 1; idx < arc.endIndex; idx++)
							arcInterior.Add (idx);
					}

					// Sum straight segments + arc segments
					for (Int32 i = 1; i < nCoords; i++) {
						if (arcInterior.Contains (i) || arcInterior.Contains (i + 1))
							continue;
						// Check if this edge is an arc
						bool isArcEdge = false;
						double arcLen = 0.0;
						for (Int32 a = 0; a < nArcs; a++) {
							const API_PolyArc& arc = (*memo.parcs)[a];
							if (arc.begIndex == i && arc.endIndex == i + 1) {
								isArcEdge = true;
								const API_Coord& A = (*memo.coords)[arc.begIndex];
								const API_Coord& B = (*memo.coords)[arc.endIndex];
								double chord = sqrt ((B.x - A.x) * (B.x - A.x) + (B.y - A.y) * (B.y - A.y));
								double halfA = fabs (arc.arcAngle) / 2.0;
								if (halfA > M_PI) halfA = M_PI - halfA;
								double sinH = sin (halfA);
								if (fabs (sinH) > 1e-10) {
									double R = chord / (2.0 * sinH);
									arcLen = fabs (R * arc.arcAngle);
								} else {
									arcLen = chord;
								}
								break;
							}
						}
						if (isArcEdge) {
							len += arcLen;
						} else {
							double dx = (*memo.coords)[i + 1].x - (*memo.coords)[i].x;
							double dy = (*memo.coords)[i + 1].y - (*memo.coords)[i].y;
							len += sqrt (dx * dx + dy * dy);
						}
					}
				} else {
					// Pure straight segments
					for (Int32 i = 1; i < nCoords; i++) {
						double dx = (*memo.coords)[i + 1].x - (*memo.coords)[i].x;
						double dy = (*memo.coords)[i + 1].y - (*memo.coords)[i].y;
						len += sqrt (dx * dx + dy * dy);
					}
				}
				ACAPI_DisposeElemMemoHdls (&memo);
			} else {
				ACAPI_DisposeElemMemoHdls (&memo);
				unresolvedCount++;
			}
		}

		if (len > 1e-10) {
			totalLen += len;
			lineCount++;

			LineGroupKey key;
			key.ltypeInd = ltypeInd;
			key.penIndex = penIndex;

			UIndex groupIdx = 0;
			while (groupIdx < groupKeys.GetSize () && !(groupKeys[groupIdx] == key))
				groupIdx++;

			if (groupIdx == groupKeys.GetSize ()) {
				groupKeys.Push (key);
				LineGroupData data;
				data.count = 1;
				data.length = len;
				groupData.Push (data);
			} else {
				groupData[groupIdx].count++;
				groupData[groupIdx].length += len;
			}
		}
	}

	// The measurement is done; go back to the original database before the
	// report window is opened.
	dbGuard.Restore ();

	if (lineCount == 0) {

		GS::UniString message = GetResString (STR_RES_REPORT, RS_LINE_NO_SEL);
		if (modelOrDrawingCount > 0)
			message = GetResString (STR_RES_REPORT, RS_LINE_ONLY_MODEL);

		DisposeSelectionInfo (selInfo);
		ShowInfoAlert (FormatSafe (title + "\n" + message));
		return NoError;
	}

	GS::UniString report;
	GS::UniString clip;		// tab-separated for Excel

	for (UIndex g = 0; g < groupKeys.GetSize (); g++) {
		GS::UniString ltypeName = GetLineTypeName (groupKeys[g].ltypeInd);
		GS::UniString lenStr = GS::UniString::Printf ("%.3f", groupData[g].length);

		report.Append ("- ");
		report.Append (ltypeName);
		report.Append (", ");
		report.Append (GetResString (STR_RES_REPORT, RS_HATCH_PEN));
		report.Append (GS::UniString::Printf ("%d", (int) groupKeys[g].penIndex));
		report.Append (": ");
		AppendNumber (report, groupData[g].count);
		report.Append (" шт., ");
		report.Append (lenStr);
		report.Append (" м\n");

		clip.Append (ltypeName);
		clip.Append ("\t");
		clip.Append (GS::UniString::Printf ("%d", (int) groupKeys[g].penIndex));
		clip.Append ("\t");
		AppendNumber (clip, groupData[g].count);
		clip.Append ("\t");
		clip.Append (lenStr);
		clip.Append ("\n");
	}

	report.Append ("\n");
	report.Append (GetResString (STR_RES_REPORT, RS_HATCH_TOTAL));
	report.Append (": ");
	AppendNumber (report, lineCount);
	report.Append (" шт., ");
	report.Append (GS::UniString::Printf ("%.3f", totalLen));
	report.Append (" м");

	clip.Append ("\t\t");
	AppendNumber (clip, lineCount);
	clip.Append ("\t");
	clip.Append (GS::UniString::Printf ("%.3f", totalLen));

	GS::UniString fullReport = FormatSafe (title + "\n" + report);
	ShowInfoAlert (fullReport);
	CopyTextToClipboard (clip);


	DisposeSelectionInfo (selInfo);
	return NoError;
}

// =============================================================================
// Wall volume calculator
// =============================================================================

GSErrCode Do_CalcWallVolumes (void)
{
	GS::UniString title = GetResString (STR_RES_REPORT, RS_WALL_VOLUME_TITLE);

	// 0. Only the floor plan and the 3D model window contain measurable walls
	API_WindowInfo windowInfo = {};
	if (PC_GetCurrentWindow (&windowInfo) != NoError || !IsWallVolumeWindowActive (windowInfo.typeID)) {
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_WALL_VOLUME_WRONG_WINDOW)));
		return NoError;
	}

	MeasurementDatabaseGuard dbGuard;

	// 1. Get selection (locked / read-only elements are measured as well)
	API_SelectionInfo selInfo;
	BNZeroMemory (&selInfo, sizeof (API_SelectionInfo));
	GS::Array<API_Neig> selNeigs;
	GSErrCode err = ACAPI_Selection_Get (&selInfo, &selNeigs, false, false, API_InsidePartially);
	if (err != NoError || selNeigs.IsEmpty ()) {
		DisposeSelectionInfo (selInfo);
		ShowInfoAlert (FormatSafe (title + "\n" +
			GetResString (STR_RES_REPORT, selNeigs.IsEmpty () ? RS_MEASURE_EMPTY_SEL : RS_WALL_VOLUME_NO_SEL)));
		return NoError;
	}

	GS::Array<GS::UniString> groupKeys;
	GS::Array<UInt32> groupCounts;
	GS::Array<double> groupVolumes;
	GS::Array<double> groupAreasWith;		// area with openings (surface1 from API)
	GS::Array<double> groupAreasWithout;	// area without openings (length × height)
	UInt32 totalWalls = 0;
	double totalVolume = 0.0;
	double totalAreaWith = 0.0;
	double totalAreaWithout = 0.0;
	UInt32 unresolvedCount = 0;
	GS::HashSet<API_Guid> seenWalls;

	for (const API_Neig& neig : selNeigs) {
		if (seenWalls.Contains (neig.guid))
			continue;
		seenWalls.Add (neig.guid);

		const API_ElemTypeID typeID = GetElementTypeID (neig.guid);
		if (typeID == API_ZombieElemID) {
			unresolvedCount++;
			continue;
		}
		if (typeID != API_WallID)
			continue;

		API_Element elem;
		BNZeroMemory (&elem, sizeof (API_Element));
		elem.header.guid = neig.guid;
		if (ACAPI_Element_Get (&elem) != NoError) {
			unresolvedCount++;
			continue;
		}

		API_WallType& w = elem.wall;
		double dx = w.endC.x - w.begC.x;
		double dy = w.endC.y - w.begC.y;
		double len = sqrt (dx * dx + dy * dy);
		double areaWithout = len * w.height;	// gross area of one long face, no openings

		// Volume via the ArchiCAD quantity API (accounts for openings / junctions)
		double volume = 0.0;
		double areaWith = 0.0;
		API_QuantityPar par = {};
		API_Quantities quantities = {};
		API_ElementQuantity quantity = {};
		quantities.elements = &quantity;
		API_QuantitiesMask mask;
		ACAPI_ELEMENT_QUANTITY_MASK_CLEAR (mask);
		ACAPI_ELEMENT_QUANTITY_MASK_SET (mask, wall, volume);
		ACAPI_ELEMENT_QUANTITY_MASK_SET (mask, wall, surface1);
		par.minOpeningSize = 0.0;
		bool quantitiesOk = (ACAPI_Element_GetQuantities (neig.guid, &par, &quantities, &mask) == NoError);
		if (quantitiesOk) {
			volume = quantity.wall.volume;
			areaWith = quantity.wall.surface1;	// one long face, openings already subtracted
		}

		// Fallback: length × thickness × height
		if (volume <= 0.0)
			volume = len * ((w.thickness > 0.0) ? w.thickness : w.thickness1) * w.height;
		if (areaWith <= 0.0)
			areaWith = areaWithout;	// no API data: treat as no openings

		if (volume <= 0.0)
			continue;

		GS::UniString key = GetWallStructureName (elem.wall);

		UIndex groupIdx = 0;
		while (groupIdx < groupKeys.GetSize () && groupKeys[groupIdx] != key)
			groupIdx++;

		if (groupIdx == groupKeys.GetSize ()) {
			groupKeys.Push (key);
			groupCounts.Push (1);
			groupVolumes.Push (volume);
			groupAreasWith.Push (areaWith);
			groupAreasWithout.Push (areaWithout);
		} else {
			groupCounts[groupIdx]++;
			groupVolumes[groupIdx] += volume;
			groupAreasWith[groupIdx] += areaWith;
			groupAreasWithout[groupIdx] += areaWithout;
		}

		totalWalls++;
		totalVolume += volume;
		totalAreaWith += areaWith;
		totalAreaWithout += areaWithout;
	}

	// The measurement is done; go back to the original database before the
	// report window is opened.
	dbGuard.Restore ();

	if (totalWalls == 0) {
		DisposeSelectionInfo (selInfo);
		ShowInfoAlert (FormatSafe (title + "\n" + GetResString (STR_RES_REPORT, RS_WALL_VOLUME_NO_SEL)));
		return NoError;
	}

	GS::UniString report;
	GS::UniString clip;		// tab-separated for Excel

	for (UIndex g = 0; g < groupKeys.GetSize (); g++) {
		GS::UniString volStr = GS::UniString::Printf ("%.3f", groupVolumes[g]);
		GS::UniString areaWithStr = GS::UniString::Printf ("%.3f", groupAreasWith[g]);
		GS::UniString areaWithoutStr = GS::UniString::Printf ("%.3f", groupAreasWithout[g]);

		report.Append ("- ");
		report.Append (groupKeys[g]);
		report.Append (": ");
		AppendNumber (report, groupCounts[g]);
		report.Append (" шт., ");
		report.Append (volStr);
		report.Append (" м³, площадь ");
		report.Append (areaWithStr);
		report.Append (" м² (с проемами), ");
		report.Append (areaWithoutStr);
		report.Append (" м² (без проема)\n");

		clip.Append (groupKeys[g]);
		clip.Append ("\t");
		AppendNumber (clip, groupCounts[g]);
		clip.Append ("\t");
		clip.Append (volStr);
		clip.Append ("\t");
		clip.Append (areaWithStr);
		clip.Append ("\t");
		clip.Append (areaWithoutStr);
		clip.Append ("\n");
	}

	report.Append ("\n");
	report.Append (GetResString (STR_RES_REPORT, RS_HATCH_TOTAL));
	report.Append (": ");
	AppendNumber (report, totalWalls);
	report.Append (" шт., ");
	report.Append (GS::UniString::Printf ("%.3f", totalVolume));
	report.Append (" м³, площадь ");
	report.Append (GS::UniString::Printf ("%.3f", totalAreaWith));
	report.Append (" м² (с проемами), ");
	report.Append (GS::UniString::Printf ("%.3f", totalAreaWithout));
	report.Append (" м² (без проема)");

	clip.Append ("\t\t");
	AppendNumber (clip, totalWalls);
	clip.Append ("\t");
	clip.Append (GS::UniString::Printf ("%.3f", totalVolume));
	clip.Append ("\t");
	clip.Append (GS::UniString::Printf ("%.3f", totalAreaWith));
	clip.Append ("\t");
	clip.Append (GS::UniString::Printf ("%.3f", totalAreaWithout));

	GS::UniString fullReport = FormatSafe (title + "\n" + report);
	ShowInfoAlert (fullReport);
	CopyTextToClipboard (clip);

	DisposeSelectionInfo (selInfo);
	return NoError;
}

GSErrCode Do_ScanUnusedLayers (void)
{
	// 1. Collect all layers
	UInt32 layerCount = 0;
	GSErrCode err = PC_Attribute_GetNum (API_LayerID, &layerCount);
	if (err != NoError || layerCount == 0) {
		ShowInfoAlert (FormatSafe (GetResString (STR_RES_REPORT, RS_LAYERDEL_NOTHING)));
		return NoError;
	}

	struct LayerInfo {
		API_AttributeIndex index;
		GS::UniString name;
		bool hidden;
		bool locked;
	};

	GS::Array<LayerInfo> allLayers;

	for (Int32 i = 1; i <= (Int32) layerCount; i++) {
		API_Attribute attrib = {};
		attrib.header.typeID = API_LayerID;
		attrib.header.index = PC_AttrIndex (i);
		GS::UniString uniName;
		attrib.header.uniStringNamePtr = &uniName;

		err = ACAPI_Attribute_Get (&attrib);
		if (err == APIERR_DELETED)
			continue;
		if (err != NoError)
			continue;

		LayerInfo info;
		info.index = PC_AttrIndex (i);
		info.name = uniName;
		info.hidden = (attrib.header.flags & APILay_Hidden) != 0;
		info.locked = (attrib.header.flags & APILay_Locked) != 0;
		allLayers.Push (info);
	}

	// 2. Collect used layer indices from all elements
	GS::Array<bool> layerUsed;
	for (UInt32 i = 0; i <= layerCount; i++)
		layerUsed.Push (false);

	const API_ElemTypeID types[] = {
		API_WallID, API_ColumnID, API_BeamID, API_WindowID, API_DoorID,
		API_ObjectID, API_LampID, API_SlabID, API_RoofID, API_MeshID,
		API_DimensionID, API_RadialDimensionID, API_LevelDimensionID,
		API_AngleDimensionID, API_TextID, API_LabelID, API_ZoneID,
		API_HatchID, API_LineID, API_PolyLineID, API_ArcID, API_CircleID,
		API_SplineID, API_HotspotID, API_CutPlaneID, API_CameraID,
		API_CamSetID, API_SectElemID, API_DrawingID, API_PictureID,
		API_HotlinkID, API_CurtainWallID, API_ShellID, API_SkylightID,
		API_MorphID, API_ChangeMarkerID, API_StairID, API_RailingID,
		API_BeamSegmentID, API_ColumnSegmentID, API_OpeningID
	};

	GS::Int32 usedCount = 0;
	for (const auto& typeID : types) {
		GS::Array<API_Guid> elemList;
		err = ACAPI_Element_GetElemList (API_ElemType (typeID), &elemList);
		if (err != NoError)
			continue;

		for (const auto& guid : elemList) {
			API_Element element = {};
			element.header.guid = guid;
			err = ACAPI_Element_Get (&element);
			if (err == NoError) {
				GS::UInt32 li = (GS::UInt32) PC_AttrToInt (element.header.layer);
				if (li > 0 && li < layerUsed.GetSize ()) {
					layerUsed[li] = true;
					usedCount++;
				}
			}
		}
	}

	// 3. Find unused layers (skip index 1 = "ArchiCAD Layer")
	GS::Array<LayerInfo> unusedLayers;

	for (UInt32 i = 0; i < allLayers.GetSize (); i++) {
		if (allLayers[i].index == PC_AttrIndex (1))
			continue;
		GS::UInt32 li = (GS::UInt32) PC_AttrToInt (allLayers[i].index);
		if (li >= layerUsed.GetSize () || !layerUsed[li])
			unusedLayers.Push (allLayers[i]);
	}

	// 4. Build report
	GS::UniString title = GetResString (STR_RES_REPORT, RS_LAYER_TITLE);
	GS::UniString report;

	report.Append (GetResString (STR_RES_REPORT, RS_LAYER_TOTAL));
	AppendNumber (report, allLayers.GetSize ());
	report.Append ("\n");
	report.Append (GetResString (STR_RES_REPORT, RS_LAYER_UNUSED));
	AppendNumber (report, unusedLayers.GetSize ());

	if (unusedLayers.IsEmpty ()) {
		report.Append ("\n");
		report.Append (GetResString (STR_RES_REPORT, RS_LAYER_NONE));
		ShowInfoAlert (FormatSafe (title + "\n" + report));
		return NoError;
	}

	GS::Array<GS::UniString> previewLines;
	GS::UniString clip;
	const GS::UniString yesStr = GetResString (STR_RES_REPORT, RS_TBL_YES);
	const GS::UniString noStr  = GetResString (STR_RES_REPORT, RS_TBL_NO);
	AppendTsvRow (clip, {
		GetResString (STR_RES_REPORT, RS_TBL_NUM),
		GetResString (STR_RES_REPORT, RS_TBL_LAYER_NAME),
		GetResString (STR_RES_REPORT, RS_TBL_HIDDEN),
		GetResString (STR_RES_REPORT, RS_TBL_LOCKED)
	});
	for (UIndex i = 0; i < unusedLayers.GetSize (); i++) {
		const LayerInfo& layer = unusedLayers[i];
		if (previewLines.GetSize () < kMaxScanReportItems) {
			GS::UniString line = layer.name;
			if (layer.hidden)
				line.Append (GetResString (STR_RES_REPORT, RS_LAYER_HIDDEN));
			if (layer.locked)
				line.Append (GetResString (STR_RES_REPORT, RS_LAYER_LOCKED));
			previewLines.Push (line);
		}
		AppendTsvRow (clip, {
			GS::UniString::Printf ("%lu", (unsigned long) (i + 1)),
			layer.name,
			layer.hidden ? yesStr : noStr,
			layer.locked ? yesStr : noStr
		});
	}
	CopyTextToClipboard (clip);

	AppendCompactPreviewList (report, GetResString (STR_RES_REPORT, RS_LAYER_LIST), previewLines, unusedLayers.GetSize ());
	report.Append ("\n\n");
	report.Append (GetResString (STR_RES_REPORT, RS_SCAN_CLIPBOARD_NOTE));
	ShowInfoAlert (FormatSafe (title + "\n" + report));

	// 5. Dialog: rename or just report?
	GS::UniString dlgMsg = GetResString (STR_RES_REPORT, RS_LAYER_PROMPT_MSG);
	GS::UniString dlgCount = GS::UniString::Printf ("\n\n(%d ", (int) unusedLayers.GetSize ());
	dlgCount.Append (GetResString (STR_RES_REPORT, RS_LAYER_UNUSED));
	dlgCount.TrimRight ();
	dlgCount.Append (")");
	dlgMsg.Append (dlgCount);

	short button = DGAlert (DG_WARNING,
							title,
							dlgMsg,
							GS::UniString (),
							GetResString (STR_RES_REPORT, RS_LAYER_PROMPT_YES),
							GetResString (STR_RES_REPORT, RS_LAYER_PROMPT_NO));
	if (button != 1)
		return NoError;

	// 6. Rename with _null_ prefix
	GS::Int32 renamedCount = 0;
	GS::Int32 skippedCount = 0;
	GS::Int32 failCount = 0;

	for (UInt32 i = 0; i < unusedLayers.GetSize (); i++) {
		if (unusedLayers[i].name.BeginsWith ("_null_")) {
			skippedCount++;
			continue;
		}

		API_Attribute attrib = {};
		attrib.header.typeID = API_LayerID;
		attrib.header.index = unusedLayers[i].index;

		GS::UniString newName = "_null_" + unusedLayers[i].name;
		attrib.header.uniStringNamePtr = &newName;

		err = ACAPI_Attribute_Modify (&attrib, nullptr);
		if (err == NoError)
			renamedCount++;
		else
			failCount++;
	}

	GS::UniString result;
	result.Append (GetResString (STR_RES_REPORT, RS_LAYERDEL_RENAMED));
	AppendNumber (result, renamedCount);
	if (skippedCount > 0) {
		result.Append (GS::UniString::Printf ("\nУже с префиксом _null_: %d", (int) skippedCount));
	}
	if (failCount > 0) {
		result.Append ("\n");
		result.Append (GetResString (STR_RES_REPORT, RS_LAYERDEL_RENFAIL));
		AppendNumber (result, failCount);
	}

	ShowInfoAlert (FormatSafe (GetResString (STR_RES_REPORT, RS_LAYERDEL_TITLE) + "\n" + result));
	return NoError;
}

GSErrCode Do_ScanUnusedMasterLayouts (void)
{
	// 1. Get all master layouts
	GS::Array<API_DatabaseUnId> masterLayouts;
	GSErrCode err = PC_GetMasterLayoutDatabases (&masterLayouts);
	if (err != NoError || masterLayouts.IsEmpty ()) {
		ShowInfoAlert (FormatSafe (GetResString (STR_RES_REPORT, RS_MASTER_NONE)));
		return NoError;
	}

	struct MasterLayoutInfo {
		API_DatabaseUnId dbId;
		GS::UniString name;
		double sizeX;
		double sizeY;
		bool hasSize;
	};

	GS::Array<MasterLayoutInfo> allMasters;
	for (const auto& mId : masterLayouts) {
		API_DatabaseInfo dbInfo = {};
		dbInfo.databaseUnId = mId;
		err = PC_GetDatabaseInfo (&dbInfo);
		if (err == NoError) {
			MasterLayoutInfo info;
			info.dbId = mId;
			info.name = GS::UniString (dbInfo.name);
			info.sizeX = 0.0;
			info.sizeY = 0.0;
			info.hasSize = false;
			API_LayoutInfo layoutInfo = {};
			API_DatabaseUnId dbUnId = mId;
			if (PC_GetLayoutSets (&layoutInfo, &dbUnId) == NoError) {
				info.sizeX = layoutInfo.sizeX;
				info.sizeY = layoutInfo.sizeY;
				info.hasSize = true;
				if (layoutInfo.customData != nullptr) {
					delete layoutInfo.customData;
					layoutInfo.customData = nullptr;
				}
			}
			allMasters.Push (info);
		}
	}

	// 2. Get all regular layouts and find which master each uses
	GS::Array<API_DatabaseUnId> layouts;
	err = PC_GetLayoutDatabases (&layouts);
	if (err != NoError)
		layouts.Clear ();

	GS::Array<bool> masterUsed;
	for (UInt32 i = 0; i < allMasters.GetSize (); i++)
		masterUsed.Push (false);

	for (const auto& layoutId : layouts) {
		API_DatabaseInfo dbInfo = {};
		dbInfo.databaseUnId = layoutId;
		err = PC_GetDatabaseInfo (&dbInfo);
		if (err != NoError)
			continue;

		API_Guid usedMasterId = dbInfo.masterLayoutUnId.elemSetId;
		if (usedMasterId == APINULLGuid)
			continue;

		for (UInt32 i = 0; i < allMasters.GetSize (); i++) {
			if (allMasters[i].dbId.elemSetId == usedMasterId) {
				masterUsed[i] = true;
				break;
			}
		}
	}

	// 3. Find unused master layouts
	GS::Array<MasterLayoutInfo> unusedMasters;
	for (UInt32 i = 0; i < allMasters.GetSize (); i++) {
		if (!masterUsed[i])
			unusedMasters.Push (allMasters[i]);
	}

	// 4. Build report
	GS::UniString title = GetResString (STR_RES_REPORT, RS_MASTER_TITLE);
	GS::UniString report;

	report.Append (GetResString (STR_RES_REPORT, RS_MASTER_TOTAL));
	AppendNumber (report, allMasters.GetSize ());
	report.Append ("\n");
	report.Append (GetResString (STR_RES_REPORT, RS_MASTER_UNUSED));
	AppendNumber (report, unusedMasters.GetSize ());

	if (unusedMasters.IsEmpty ()) {
		report.Append ("\n");
		report.Append (GetResString (STR_RES_REPORT, RS_MASTER_NONE));
		ShowInfoAlert (FormatSafe (title + "\n" + report));
		return NoError;
	}

	GS::Array<GS::UniString> previewLines;
	GS::UniString clip;
	AppendTsvRow (clip, {
		GetResString (STR_RES_REPORT, RS_TBL_NUM),
		GetResString (STR_RES_REPORT, RS_TBL_MASTER_NAME),
		GetResString (STR_RES_REPORT, RS_TBL_WIDTH_MM),
		GetResString (STR_RES_REPORT, RS_TBL_HEIGHT_MM)
	});
	for (UIndex i = 0; i < unusedMasters.GetSize (); i++) {
		const MasterLayoutInfo& ml = unusedMasters[i];
		if (previewLines.GetSize () < kMaxScanReportItems)
			previewLines.Push (ml.name);
		AppendTsvRow (clip, {
			GS::UniString::Printf ("%lu", (unsigned long) (i + 1)),
			ml.name,
			ml.hasSize ? FormatMm (ml.sizeX) : GS::UniString (),
			ml.hasSize ? FormatMm (ml.sizeY) : GS::UniString ()
		});
	}
	CopyTextToClipboard (clip);

	AppendCompactPreviewList (report, GetResString (STR_RES_REPORT, RS_MASTER_LIST), previewLines, unusedMasters.GetSize ());
	report.Append ("\n\n");
	report.Append (GetResString (STR_RES_REPORT, RS_SCAN_CLIPBOARD_NOTE));
	ShowInfoAlert (FormatSafe (title + "\n" + report));

	// 5. Dialog: rename or just report?
	GS::UniString dlgMsg = GetResString (STR_RES_REPORT, RS_MASTER_PROMPT_MSG);
	GS::UniString dlgCount = GS::UniString::Printf ("\n\n(%d ", (int) unusedMasters.GetSize ());
	dlgCount.Append (GetResString (STR_RES_REPORT, RS_MASTER_UNUSED));
	dlgCount.TrimRight ();
	dlgCount.Append (")");
	dlgMsg.Append (dlgCount);

	short button = DGAlert (DG_WARNING,
							title,
							dlgMsg,
							GS::UniString (),
							GetResString (STR_RES_REPORT, RS_MASTER_PROMPT_YES),
							GetResString (STR_RES_REPORT, RS_MASTER_PROMPT_NO));
	if (button != 1)
		return NoError;

	// 6. Rename with _null_ prefix — all three stores: DB name, LayoutInfo.layoutName, Navigator uName
	GS::Int32 renamedCount = 0;
	GS::Int32 skippedCount = 0;
	GS::Int32 failCount = 0;
	GS::UniString details; // visible details about failures

	// Wrap in undoable command so ArchiCAD properly commits database & navigator changes
	ACAPI_CallUndoableCommand ("Переименование неиспользуемых основных макетов", [&] () -> GSErrCode {
		for (UInt32 i = 0; i < unusedMasters.GetSize (); i++) {
			if (unusedMasters[i].name.BeginsWith ("_null_")) {
				skippedCount++;
				continue;
			}
			GS::UniString oldName = unusedMasters[i].name;
			GS::UniString newName = GS::UniString ("_null_") + oldName;

			// Fetch DB and LayoutInfo BEFORE modify (keep original UnId)
			API_DatabaseInfo dbInfo = {};
			dbInfo.databaseUnId = unusedMasters[i].dbId;
			GSErrCode errDbGet = PC_GetDatabaseInfo (&dbInfo);
			if (errDbGet != NoError) { failCount++; details.Append (GS::UniString::Printf ("\n%T: GetDB %d", oldName.ToPrintf (), (int) errDbGet)); continue; }

			API_LayoutInfo layoutInfo = {};
			GSErrCode errLayGet = PC_GetLayoutSets (&layoutInfo, &dbInfo.databaseUnId);
			bool hasLayout = (errLayGet == NoError);

			// 6a. Update LayoutInfo.layoutName first (uchar_t)
			GSErrCode errLayChg = -1;
			if (hasLayout) {
				GS::ucscpy (layoutInfo.layoutName, newName.ToUStr ());
				errLayChg = PC_ChangeLayoutSets (&layoutInfo, &dbInfo.databaseUnId);
				// keep customData cleanup after Change
				if (layoutInfo.customData != nullptr) { delete layoutInfo.customData; layoutInfo.customData = nullptr; }
			}

			// 6b. Update Database name (char)
			GS::snuprintf (dbInfo.name, sizeof (dbInfo.name), "%s", newName.ToCStr ().Get ());
			GSErrCode errDbChg = PC_ModifyDatabase (&dbInfo);

			// 6c. Update Navigator uName (uchar_t) — this is what Book shows and what restores on click
			GSErrCode errNavGet = -1, errNavChg = -1;
			bool navFound = false;
			{
				API_NavigatorSet navSet = {};
				navSet.mapId = API_LayoutMap;
				if (PC_Navigator_GetSet (&navSet, nullptr) == NoError) {
					GS::Array<API_Guid> stack;
					stack.Push (navSet.rootGuid);
					while (!stack.IsEmpty () && !navFound) {
						API_Guid curGuid = stack.Pop ();
						API_NavigatorItem curItem = {};
						curItem.guid = curGuid;
						curItem.mapId = API_LayoutMap;
						GS::Array<API_NavigatorItem> children;
						if (PC_Navigator_GetChildren (&curItem, &children) != NoError) continue;
						for (const auto& child : children) {
							bool guidMatch = (child.db.databaseUnId.elemSetId == unusedMasters[i].dbId.elemSetId);
							bool nameMatch = (GS::UniString (child.uName) == oldName);
							if (child.itemType == API_MasterLayoutNavItem && (guidMatch || nameMatch)) {
								API_NavigatorItem navItem = {};
								navItem.guid = child.guid;
								navItem.mapId = API_LayoutMap;
								errNavGet = PC_Navigator_GetItem (&navItem.guid, &navItem);
								if (errNavGet == NoError) {
									GS::ucscpy (navItem.uName, newName.ToUStr ());
									navItem.customName = true;
									errNavChg = PC_Navigator_ChangeItem (&navItem);
									navFound = (errNavChg == NoError);
								}
								break;
							}
							if (child.itemType == API_MasterFolderNavItem || child.itemType == API_FolderNavItem || child.itemType == API_BookNavItem || child.itemType == API_SubSetNavItem)
								stack.Push (child.guid);
						}
					}
				}
			}

			bool ok = true;
			// DB modify for master layouts fails with -2130313215 inside undo — not critical, navigator+layout is enough
			// if (errDbChg != NoError) ok = false;
			if (hasLayout && errLayChg != NoError && errLayChg != APIERR_BADPARS) ok = false;
			if (!navFound) ok = false;

			if (ok) {
				renamedCount++;
			} else {
				failCount++;
				details.Append (GS::UniString::Printf ("\n%T: DB=%d LayGet=%d LayChg=%d NavGet=%d NavChg=%d found=%d",
					oldName.ToPrintf (), (int) errDbChg, (int) errLayGet, (int) errLayChg, (int) errNavGet, (int) errNavChg, (int) navFound));
			}
		}
		return NoError;
	});

	GS::UniString result;
	result.Append (GetResString (STR_RES_REPORT, RS_MASTER_RENAMED));
	AppendNumber (result, renamedCount);
	if (skippedCount > 0) {
		result.Append (GS::UniString::Printf ("\nУже с префиксом _null_: %d", (int) skippedCount));
	}
	if (failCount > 0) {
		result.Append ("\n");
		result.Append (GetResString (STR_RES_REPORT, RS_MASTER_RENFAIL));
		AppendNumber (result, failCount);
		if (!details.IsEmpty ())
			result.Append (details);
	}

	ShowInfoAlert (FormatSafe (GetResString (STR_RES_REPORT, RS_MASTER_RENAME_TITLE) + "\n" + result));
	return NoError;
}

GSErrCode Do_ProjectStats (void)
{
	GS::UniString title = GetResString (STR_RES_REPORT, RS_STAT_TITLE);
	GS::UniString report;
	UInt32 totalElements = 0;

	struct ElemInfo {
		API_ElemTypeID typeID;
		const char* name;
	};

	const ElemInfo types[] = {
		{ API_WallID,              "Стены" },
		{ API_ColumnID,            "Колонны" },
		{ API_BeamID,              "Балки" },
		{ API_WindowID,            "Окна" },
		{ API_DoorID,              "Двери" },
		{ API_ObjectID,            "Объекты" },
		{ API_LampID,              "Освещение" },
		{ API_SlabID,              "Перекрытия" },
		{ API_RoofID,              "Крыши" },
		{ API_MeshID,              "Массивы" },
		{ API_DimensionID,         "Размеры" },
		{ API_RadialDimensionID,   "Радиальные размеры" },
		{ API_LevelDimensionID,    "Размеры уровней" },
		{ API_AngleDimensionID,    "Угловые размеры" },
		{ API_TextID,              "Текст" },
		{ API_LabelID,             "Марки" },
		{ API_ZoneID,              "Зоны" },
		{ API_HatchID,             "Штриховки" },
		{ API_LineID,              "Линии" },
		{ API_PolyLineID,          "Полилинии" },
		{ API_ArcID,               "Дуги" },
		{ API_CircleID,            "Окружности" },
		{ API_SplineID,            "Сплайны" },
		{ API_HotspotID,           "Хотспоты" },
		{ API_CutPlaneID,          "Секции" },
		{ API_CameraID,            "Камеры" },
		{ API_DrawingID,           "Чертежи" },
		{ API_PictureID,           "Изображения" },
		{ API_HotlinkID,           "Хотлинки" },
		{ API_CurtainWallID,       "Фасадные стены" },
		{ API_ShellID,             "Оболочки" },
		{ API_SkylightID,          "Зенитные фонари" },
		{ API_MorphID,             "Морфы" },
		{ API_StairID,             "Лестницы" },
		{ API_RailingID,           "Ограждения" },
		{ API_BeamSegmentID,       "Сегменты балок" },
		{ API_ColumnSegmentID,     "Сегменты колонн" },
		{ API_OpeningID,           "Проёмы" }
	};

	GS::UniString typeReport;
	bool hasElements = false;

	for (const auto& info : types) {
		GS::Array<API_Guid> elemList;
		GSErrCode err = ACAPI_Element_GetElemList (API_ElemType (info.typeID), &elemList);
		if (err == NoError && !elemList.IsEmpty ()) {
			UInt32 count = (UInt32) elemList.GetSize ();
			totalElements += count;
			typeReport.Append ("\n  ");
			typeReport.Append (GS::UniString (info.name));

			// Align: pad to 22 chars
			Int32 padding = 22 - GS::UniString (info.name).GetLength ();
			for (Int32 p = 0; p < padding; p++)
				typeReport.Append (" ");

			typeReport.Append (GS::UniString::Printf (": %u", count));
			hasElements = true;
		}
	}

	report.Append (GetResString (STR_RES_REPORT, RS_STAT_TOTAL));
	AppendNumber (report, totalElements);

	if (hasElements) {
		report.Append ("\n\n");
		report.Append (GetResString (STR_RES_REPORT, RS_STAT_BY_TYPE));
		report.Append (typeReport);
	}

	// Layer count
	UInt32 layerCount = 0;
	if (PC_Attribute_GetNum (API_LayerID, &layerCount) == NoError) {
		report.Append ("\n\n");
		report.Append (GetResString (STR_RES_REPORT, RS_STAT_LAYERS));
		AppendNumber (report, layerCount);
	}

	ShowInfoAlert (FormatSafe (title + "\n" + report));
	return NoError;
}

GSErrCode Do_About (void)
{
	GS::UniString title = GetResString (STR_RES_ADDON_INFO, 1);
	GS::UniString body = GS::UniString::Printf ("Project Cleaner v%s\n\n", PC_VERSION_STR)
		+ GetResString (STR_RES_REPORT, RS_ABOUT_BODY);
	DGAlert (DG_INFORMATION,
			 title,
			 FormatSafe (body),
			 GS::UniString (),
			 "OK");
	Do_ProjectStats ();
	return NoError;
}

GSErrCode Do_TogglePalette (void)
{
	ProjectCleanerPalette& palette = ProjectCleanerPalette::GetInstance ();
	if (palette.IsVisible ())
		palette.Hide ();
	else
		palette.Show ();
	return NoError;
}

// =============================================================================
// Menu handler
// =============================================================================

GSErrCode __ACENV_CALL	MenuHandler (const API_MenuParams* menuParams)
{
	const short menuResID = menuParams->menuItemRef.menuResID;
	const Int32 itemIndex = menuParams->menuItemRef.itemIndex;

	if (menuResID == MENU_RES_CLEANUP) {
		switch (itemIndex) {
			case 1:		return Do_ScanDeleteUnusedViews ();
			case 2:		return Do_ScanDeleteEmbeddedLibrary ();
			case 3:		return Do_ScanUnusedLayers ();
			case 4:		return Do_ScanUnusedMasterLayouts ();
			default:	break;
		}
	} else if (menuResID == MENU_RES_ANALYSIS) {
		switch (itemIndex) {
			case 1:		return Do_CalcHatchAreas ();
			case 2:		return Do_CalcLineLengths ();
			case 3:		return Do_CalcWallVolumes ();
			default:	break;
		}
	} else if (menuResID == MENU_RES_CREATE) {
		switch (itemIndex) {
			case 1:		return Do_CreateZonesFromHatches ();
			case 2:		return Do_CreateSlabsFromHatches ();
			default:	break;
		}
	} else if (menuResID == MENU_RES_DIMS) {
		switch (itemIndex) {
			case 1:		return Do_DimChainWallOpenings ();
			case 2:		return Do_WallThicknessChain ();
			case 3:		return Do_DimDoorPiers ();
			default:	break;
		}
	} else if (menuResID == MENU_RES_SERVICE) {
		switch (itemIndex) {
			case 1:		return Do_TogglePalette ();
			case 2:		return Do_About ();
			case 3:		return Do_CheckUpdates ();
			default:	break;
		}
	}

	return NoError;
}

// =============================================================================
// Required entry points
// =============================================================================

API_AddonType __ACENV_CALL	CheckEnvironment (API_EnvirParams* envir)
{
	RSGetIndString (&envir->addOnInfo.name, STR_RES_ADDON_INFO, 1, ACAPI_GetOwnResModule ());
	RSGetIndString (&envir->addOnInfo.description, STR_RES_ADDON_INFO, 2, ACAPI_GetOwnResModule ());
	return APIAddon_Preload;
}

GSErrCode __ACENV_CALL	RegisterInterface (void)
{
	GSErrCode err = PC_RegisterMenu (MENU_RES_CLEANUP, PROMPT_RES_CLEANUP, MenuCode_UserDef, MenuFlag_SeparatorBefore);
	if (err != NoError)
		return err;

	err = PC_RegisterMenu (MENU_RES_ANALYSIS, PROMPT_RES_ANALYSIS, MenuCode_UserDef, MenuFlag_Default);
	if (err != NoError)
		return err;

	err = PC_RegisterMenu (MENU_RES_CREATE, PROMPT_RES_CREATE, MenuCode_UserDef, MenuFlag_Default);
	if (err != NoError)
		return err;

	err = PC_RegisterMenu (MENU_RES_DIMS, PROMPT_RES_DIMS, MenuCode_UserDef, MenuFlag_Default);
	if (err != NoError)
		return err;

	return PC_RegisterMenu (MENU_RES_SERVICE, PROMPT_RES_SERVICE, MenuCode_UserDef, MenuFlag_Default);
}

GSErrCode __ACENV_CALL	ProjectEventHandler (API_NotifyEventID notifID, Int32 /*param*/)
{
	if (notifID == APINotify_ChangeWindow)
		ProjectCleanerPalette::GetInstance ().UpdateButtonStates ();

	return NoError;
}

GSErrCode __ACENV_CALL	Initialize (void)
{
	CleanupOldUpdateBackup ();

	GSErrCode err = PC_InstallMenuHandler (MENU_RES_CLEANUP, MenuHandler);
	if (err == NoError)
		err = PC_InstallMenuHandler (MENU_RES_ANALYSIS, MenuHandler);
	if (err == NoError)
		err = PC_InstallMenuHandler (MENU_RES_CREATE, MenuHandler);
	if (err == NoError)
		err = PC_InstallMenuHandler (MENU_RES_DIMS, MenuHandler);
	if (err == NoError)
		err = PC_InstallMenuHandler (MENU_RES_SERVICE, MenuHandler);

	ACAPI_RegisterModelessWindow (ProjectCleanerPalette::PaletteRefId (),
								  ProjectCleanerPalette::PaletteAPIControlCallBack,
								  API_PalEnabled_FloorPlan + API_PalEnabled_Section + API_PalEnabled_Elevation +
								  API_PalEnabled_InteriorElevation + API_PalEnabled_3D +
								  API_PalEnabled_Detail + API_PalEnabled_Worksheet + API_PalEnabled_Layout +
								  API_PalEnabled_DocumentFrom3D, GSGuid2APIGuid (ProjectCleanerPalette::PaletteGuid ()));

	PC_CatchProjectEvent (APINotify_ChangeWindow, ProjectEventHandler);

	return err;
}

GSErrCode __ACENV_CALL	FreeData (void)
{
	PC_CatchProjectEvent (APINotify_ChangeWindow, nullptr);
	ACAPI_UnregisterModelessWindow (ProjectCleanerPalette::PaletteRefId ());
	return NoError;
}
