#include "ProjectCleanerDimCommon.hpp"
#include "FinishBreakdown.hpp"
#include "FinishCatalog.hpp"
#include "DGModule.hpp"
#include "DGListBox.hpp"
#include "DGStaticItem.hpp"
#include "DGPopUp.hpp"
#include "DGEditControl.hpp"
#include "DGRichEdit.hpp"
#include <set>
#include <array>
#include "LayoutCsvFile.hpp"
#include <commdlg.h>

namespace {
using namespace PC::Finish;
using S = GS::UniString;
using std::to_wstring;
const wchar_t* Title = L"Внутренняя отделка";
const char* BookKey = "ProjectCleaner.RoomFinish.v1";
S U (const W& s) { return S (s.c_str ()); }
W Wide (const S& s)
{
	W result;
	for (UIndex i = 0; i < s.GetLength (); ++i) result += static_cast<wchar_t> (s[i]);
	return result;
}
void Info (const W& s, bool error = true)
{
	DGAlert (error ? DG_ERROR : DG_INFORMATION, S (Title), PC_FormatSafe (U (s)), S (), "OK");
}
bool Ask (const W& s, const wchar_t* ok)
{
	return DGAlert (DG_WARNING, S (Title), PC_FormatSafe (U (s)), S (), S (ok), S (L"Отмена")) == 1;
}
W Decimal (double x)
{
	wchar_t buf[64] = {};
	swprintf_s (buf, L"%.2f", x);
	W s = buf;
	std::replace (s.begin (), s.end (), L'.', L',');
	return s;
}
void Option (DG::PopUp& menu, const W& s)
{
	menu.AppendItem ();
	menu.SetItemText (menu.GetItemCount (), U (s));
}
void Fill (DG::PopUp& menu, const Catalog& book, short index)
{
	menu.DeleteItem (DG::PopUp::AllItems);
	for (const auto& t : book) Option (menu, t.code + L"    " + t.name);
	menu.SelectItem (index);
}
bool FilePath (bool save, const wchar_t* initial, W& path)
{
	wchar_t file[MAX_PATH] = {};
	if (save) wcscpy_s (file, initial);
	OPENFILENAMEW dialog = {};
	dialog.lStructSize = sizeof (dialog);
	dialog.hwndOwner = GetActiveWindow ();
	dialog.lpstrFilter = L"CSV UTF-8 (*.csv)\0*.csv\0";
	dialog.lpstrDefExt = L"csv";
	dialog.lpstrFile = file;
	dialog.nMaxFile = MAX_PATH;
	dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY |
		(save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
	if (!(save ? GetSaveFileNameW (&dialog) : GetOpenFileNameW (&dialog))) return false;
	path = file;
	return true;
}
void Export (const wchar_t* name, const W& data)
{
	W file;
	if (FilePath (true, name, file) && !PC::Layouts::WriteCsv (file, data)) Info (L"Не удалось сохранить CSV.");
}
bool LoadBook (Catalog& book)
{
	API_ModulData data = {};
	const auto err = ACAPI_ModulData_Get (&data, BookKey);
	if (err == APIERR_NOMODULEDATA) {
		const W paint = L"Штукатурка сухими смесями 15 мм\nГрунтовка\nШпаклёвка\nГрунтовка\nОкраска ВДАК";
		const W ceiling = L"Подвесной потолок\nОкраска ВДАК";
		book = {
			{L"ОТ-01", L"Коридоры, тамбуры", ceiling, paint, L"", 0},
			{L"ОТ-02", L"Санузлы", ceiling, paint, L"Керамическая плитка", 2300},
			{L"ОТ-03", L"Колясочные", L"Минеральная вата 100 мм\n" + ceiling, paint,
			 L"Штукатурка сухими смесями 15 мм\nКрупноформатная керамогранитная плита", 2300},
			{L"ОТ-04", L"Технические помещения", L"Окраска ВДАК", L"Окраска ВДАК", L"", 0},
			{L"ОТ-05", L"Без отделки", L"Без отделки", L"Без отделки", L"", 0}
		};
		return true;
	}
	bool ok = false;
	if (err == NoError && data.dataVersion == 1 && data.dataHdl && *data.dataHdl) {
		const auto size = BMGetHandleSize (data.dataHdl);
		if (size > 0 && size <= PC::Layouts::MaxBytes && size % sizeof (wchar_t) == 0) {
			W text (size/sizeof (wchar_t), 0);
			memcpy (&text[0], *data.dataHdl, size);
			ok = Parse (text, book);
		}
	}
	if (data.dataHdl) BMKillHandle (&data.dataHdl);
	if (!ok) Info (L"Не удалось прочитать справочник отделки проекта. Данные не изменены.");
	return ok;
}
bool StoreBook (const Catalog& book)
{
	const W text = Serialize (book);
	API_ModulData data = {};
	data.dataVersion = 1;
	data.platformSign = GS::Act_Platform_Sign;
	const auto bytes = text.size ()*sizeof (wchar_t);
	if (bytes > PC::Layouts::MaxBytes) return false;
	data.dataHdl = BMhAllClear (static_cast<GSSize> (bytes));
	if (!data.dataHdl) return false;
	memcpy (*data.dataHdl, text.data (), bytes);
	const auto err = ACAPI_ModulData_Store (&data, BookKey);
	BMKillHandle (&data.dataHdl);
	return err == NoError;
}

class Editor : public DG::ModalDialog, public DG::ButtonItemObserver {
	DG::Button save, cancel;
	DG::TextEdit code, name;
	DG::RichEdit ceiling, wall, lower;
	DG::PosIntEdit split;
	Catalog& book;
	int index;
public:
	Editor (Catalog& c, int i, const Type& t) :
		DG::ModalDialog (ACAPI_GetOwnResModule (), 32652, ACAPI_GetOwnResModule ()),
		save (GetReference (),1), cancel (GetReference (),2), code (GetReference (),3), name (GetReference (),4),
		ceiling (GetReference (),5), wall (GetReference (),6), lower (GetReference (),7), split (GetReference (),8),
		book (c), index (i)
	{
		save.Attach (*this); cancel.Attach (*this);
		code.SetText (U (t.code)); name.SetText (U (t.name)); ceiling.SetText (U (t.ceiling));
		wall.SetText (U (t.wall)); lower.SetText (U (t.lower)); split.SetValue (t.split);
		code.SetStatus (i < 0);
	}
	~Editor () override { save.Detach (*this); cancel.Detach (*this); }
	void ButtonClicked (const DG::ButtonClickEvent& ev) override
	{
		if (ev.GetSource () == &cancel) { PostCloseRequest (DG::ModalDialog::Cancel); return; }
		Type t { Trim (Wide (code.GetText ())), Trim (Wide (name.GetText ())), Trim (Wide (ceiling.GetText ())),
			Trim (Wide (wall.GetText ())), Trim (Wide (lower.GetText ())), int (split.GetValue ()) };
		if (!Valid (t)) { Info (L"Заполните код, назначение, потолок и стены. Для низа стен укажите и описание, и высоту. До 3000 знаков на описание."); return; }
		Catalog next = book;
		if (index < 0) {
			for (const auto& entry : book) if (entry.code == t.code) { Info (L"Такой код уже существует."); return; }
			if (next.size () >= 1000) { Info (L"В справочнике уже 1000 типов."); return; }
			next.push_back (t);
		} else next[index] = t;
		if (!StoreBook (next)) { Info (L"Не удалось сохранить справочник в проекте."); return; }
		book.swap (next);
		PostCloseRequest (DG::ModalDialog::Accept);
	}
};

class BookDialog : public DG::ModalDialog, public DG::ButtonItemObserver {
	DG::Button done, edit, add, duplicate, read, write;
	DG::PopUp types;
	Catalog& book;
public:
	explicit BookDialog (Catalog& c) :
		DG::ModalDialog (ACAPI_GetOwnResModule (), 32651, ACAPI_GetOwnResModule ()),
		done (GetReference (),1), edit (GetReference (),2), add (GetReference (),3), duplicate (GetReference (),4),
		read (GetReference (),5), write (GetReference (),6), types (GetReference (),7), book (c)
	{
		for (auto b : {&done,&edit,&add,&duplicate,&read,&write}) b->Attach (*this);
		Fill (types, book, 1);
	}
	~BookDialog () override { for (auto b : {&done,&edit,&add,&duplicate,&read,&write}) b->Detach (*this); }
	void ButtonClicked (const DG::ButtonClickEvent& ev) override
	{
		auto b = ev.GetSource ();
		if (b == &done) PostCloseRequest (DG::ModalDialog::Accept);
		else if (b == &write) Export (L"Типы отделки.csv", Serialize (book));
		else if (b == &read) {
			W file, text;
			Catalog imported;
			if (!FilePath (false, L"", file)) return;
			if (!PC::Layouts::ReadCsv (file,text) || !Parse (text,imported)) {
				Info (L"Неверный CSV. Используйте экспорт справочника как образец. Проверьте коды и высоты."); return;
			}
			Catalog next = book;
			size_t changed = 0;
			for (const auto& t : imported) {
				auto it = std::find_if (next.begin (), next.end (), [&] (const Type& a) { return a.code == t.code; });
				if (it == next.end ()) next.push_back (t);
				else { *it = t; ++changed; }
			}
			if (next.size () > 1000) { Info (L"В справочнике допускается до 1000 типов."); return; }
			if (!Ask (L"Новых типов — " + to_wstring (imported.size ()-changed) + L". Замен по коду — " +
				to_wstring (changed) + L". Свойства зон останутся прежними до повторного назначения.", L"Импортировать")) return;
			if (!StoreBook (next)) { Info (L"Не удалось сохранить справочник."); return; }
			book.swap (next); Fill (types, book, 1);
		} else {
			const int i = types.GetSelectedItem ()-1;
			if (i < 0 || size_t (i) >= book.size ()) return;
			Type t = b == &add ? Type {} : book[i];
			if (b == &duplicate) t.code.clear ();
			if (Editor (book, b == &edit ? i : -1, t).Invoke () == DG::ModalDialog::Accept)
				Fill (types, book, static_cast<short> (b == &edit ? i+1 : book.size ()));
		}
	}
};

enum Field { Group, Code, Ceiling, CeilingArea, Walls, WallArea, Base, Split, BaseArea, Height, Depth, Note, Include, RowTitle, Publish, Count };
const wchar_t* const Names[] = {
	L"Группа помещений", L"Тип отделки", L"Отделка потолка", L"Площадь потолка", L"Отделка стен",
	L"Площадь стен", L"Отделка низа стен", L"Высота низа стен, мм", L"Площадь низа стен",
	L"Высота отделки, мм", L"Глубина откосов, мм", L"Примечание", L"Учитывать в ведомости",
	L"Помещения ведомости", L"Статус ведомости"
};
static_assert (sizeof Names/sizeof Names[0] == Count, "Room finish fields");
using Values = std::array<API_Variant,Count>;
API_VariantType Kind (int n)
{
	if (n == CeilingArea || n == WallArea || n == BaseArea) return API_PropertyRealValueType;
	if (n == Height || n == Split || n == Depth) return API_PropertyIntegerValueType;
	if (n == Include) return API_PropertyBooleanValueType;
	return API_PropertyStringValueType;
}
API_PropertyMeasureType Measure (int n)
{
	return Kind (n) == API_PropertyRealValueType ? API_PropertyAreaMeasureType : API_PropertyDefaultMeasureType;
}
bool Equal (const API_Variant& a, const API_Variant& b)
{
	if (a.type != b.type) return false;
	switch (a.type) {
		case API_PropertyRealValueType: return std::abs (a.doubleValue-b.doubleValue) < 1.e-8;
		case API_PropertyIntegerValueType: return a.intValue == b.intValue;
		case API_PropertyBooleanValueType: return a.boolValue == b.boolValue;
		case API_PropertyStringValueType: return a.uniStringValue == b.uniStringValue;
		default: return false;
	}
}
struct Zone {
	API_Guid id;
	UInt64 stamp;
	W number, name, issue, title;
	Values old, next;
	Areas area;
	bool valid = false, read = false, writable = false, changed = false, warning = false;
	W Text (Field f) const { return Trim (Wide (next[f].uniStringValue)); }
	void Set (Field f, const W& s) { next[f].uniStringValue = U (s); }
	void Warn (const W& text) { warning = true; if (!issue.empty ()) issue += L" · "; issue += text; }
	bool Included () const { return next[Include].boolValue; }
	bool Plain () const { auto value = next[Walls].uniStringValue; value.Trim (); value.SetToLowerCase (); return value == S (L"без отделки"); }
};

struct Schema {
	API_PropertyGroup group;
	std::array<API_PropertyDefinition,Count> defs;
	bool complete = true;
	int missing = 0;
	W error;
	bool Find ()
	{
		GS::Array<API_PropertyGroup> groups;
		if (ACAPI_Property_GetPropertyGroups (groups) != NoError) return false;
		for (const auto& g : groups) if (g.name == S (Title)) group = g;
		GS::Array<API_PropertyDefinition> fields;
		if (group.guid != APINULLGuid && ACAPI_Property_GetPropertyDefinitions (group.guid, fields) != NoError) return false;
		for (int i = 0; i < Count; ++i) {
			auto& d = defs[i];
			for (const auto& field : fields) if (field.name == S (Names[i])) d = field;
			if (d.guid == APINULLGuid) { complete = false; ++missing; continue; }
			if (d.definitionType != API_PropertyCustomDefinitionType || d.collectionType != API_PropertySingleCollectionType ||
				d.valueType != Kind (i) || d.measureType != Measure (i) || d.defaultValue.hasExpression) {
				error = W (L"Несовместимый тип или формула в свойстве «") + Names[i] + L"». Свойство не изменено.";
				return false;
			}
		}
		return true;
	}

	bool Read (Zone& z) const
	{
		for (int i = 0; i < Count; ++i) {
			auto& v = z.old[i];
			v.type = Kind (i);
			if (v.type == API_PropertyIntegerValueType) v.intValue = 0;
			if (v.type == API_PropertyRealValueType) v.doubleValue = 0;
			if (v.type == API_PropertyBooleanValueType) v.boolValue = true;
			if (defs[i].guid == APINULLGuid) continue;
			API_Property p;
			if (ACAPI_Element_GetPropertyValue (z.id, defs[i].guid, p) != NoError || p.status == API_Property_NotAvailable)
				return false;
			if (p.status == API_Property_HasValue && p.value.variantStatus == API_VariantStatusNormal) {
				v = p.value.singleVariant.variant;
				if (v.type != Kind (i)) return false;
			}
		}
		z.next = z.old;
		return true;
	}

	GSErrCode Create (const std::vector<Zone>& zones)
	{
		if (complete) return NoError;
		std::set<API_Guid> items;
		for (const auto& z : zones) if (z.writable && z.changed) {
			GS::Array<GS::Pair<API_Guid, API_Guid>> classes;
			if (ACAPI_Element_GetClassificationItems (z.id, classes) != NoError || classes.IsEmpty ()) {
				error = L"Проверьте классификацию зоны " + z.number; return APIERR_CANCEL;
			}
			for (const auto& pair : classes) if (pair.second != APINULLGuid) items.insert (pair.second);
		}
		if (items.empty ()) return APIERR_CANCEL;
		if (group.guid == APINULLGuid) {
			group.name = S (Title);
			group.description = "Project Cleaner";
			auto err = ACAPI_Property_CreatePropertyGroup (group);
			if (err != NoError) return err;
		}
		for (int i = 0; i < Count; ++i) {
			auto& d = defs[i];
			if (d.guid != APINULLGuid) continue;
			d.groupGuid = group.guid;
			d.name = S (Names[i]);
			d.collectionType = API_PropertySingleCollectionType;
			d.valueType = Kind (i);
			d.measureType = Measure (i);
			auto& v = d.defaultValue.basicValue.singleVariant.variant;
			v.type = d.valueType;
			if (v.type == API_PropertyIntegerValueType) v.intValue = 0;
			if (v.type == API_PropertyRealValueType) v.doubleValue = 0;
			if (v.type == API_PropertyBooleanValueType) v.boolValue = true;
			for (const auto& id : items) d.availability.Push (id);
			const auto err = ACAPI_Property_CreatePropertyDefinition (d);
			if (err != NoError) { error = W (L"Не создано свойство «") + Names[i] + L"»."; return err; }
		}
		return NoError;
	}

	GSErrCode Write (const Zone& z, bool assign)
	{
		GS::Array<API_Property> updates;
		for (int i = 0; i < Count; ++i) {
			if (!assign && i != CeilingArea && i != WallArea && i != BaseArea && i != RowTitle && i != Publish) continue;
			API_Property p;
			error = L"Зона " + z.number + L" · " + Names[i];
			if (ACAPI_Element_GetPropertyValue (z.id,defs[i].guid,p) != NoError || p.status == API_Property_NotAvailable)
				return APIERR_CANCEL;
			if (p.status == API_Property_HasValue && p.value.variantStatus == API_VariantStatusNormal &&
				Equal (p.value.singleVariant.variant,z.next[i])) continue;
			if (!ACAPI_Element_IsPropertyDefinitionValueEditable (z.id,defs[i].guid)) return APIERR_CANCEL;
			p.isDefault = false;
			p.status = API_Property_HasValue;
			p.value.variantStatus = API_VariantStatusNormal;
			p.value.singleVariant.variant = z.next[i];
			updates.Push (p);
		}
		error = L"Зона " + z.number;
		return updates.IsEmpty () ? NoError : ACAPI_Element_SetProperties (z.id,updates);
	}
};

struct Settings {
	bool selected = true, assign = false, check = false, include = true;
	bool fullPerimeter = true;
	Type type;
	W group, note;
	int height = 0, depth = 0, tolerance = 5;
};
class Setup : public DG::ModalDialog, public DG::ButtonItemObserver {
	DG::Button ok, cancel;
	DG::PopUp scope, types;
	DG::TextEdit group;
	DG::PosIntEdit height, depth;
	DG::TextEdit note;
	DG::CheckBox include;
	DG::PosIntEdit tolerance;
	DG::LeftText hint;
	DG::CheckBox fullPerimeter;
	const Catalog& book;
	Settings& cfg;
public:
	Setup (const Catalog& c, Settings& s, size_t count) :
		DG::ModalDialog (ACAPI_GetOwnResModule (), 32650, ACAPI_GetOwnResModule ()),
		ok (GetReference (),1), cancel (GetReference (),2), scope (GetReference (),3), types (GetReference (),4),
		group (GetReference (),5), height (GetReference (),6), depth (GetReference (),7), note (GetReference (),8),
		include (GetReference (),9), tolerance (GetReference (),10), hint (GetReference (),22),
		fullPerimeter (GetReference (),23), book (c), cfg (s)
	{
		ok.Attach (*this); cancel.Attach (*this);
		if (count) Option (scope, L"Выделенные зоны (" + to_wstring (count) + L")");
		Option (scope,L"Все зоны текущего этажа"); scope.SelectItem (1);
		if (cfg.assign) Fill (types, book, 1);
		else { Option (types,L"Из свойств каждой зоны"); types.SelectItem (1); }
		types.SetStatus (s.assign); group.SetStatus (s.assign); note.SetStatus (s.assign);
		height.SetStatus (s.assign); depth.SetStatus (s.assign); include.SetStatus (s.assign);
		height.SetValue (0); depth.SetValue (0); include.SetState (true); tolerance.SetValue (5);
		fullPerimeter.SetState (cfg.fullPerimeter);
		hint.SetText (S (s.assign ? L"Назначение типа" : s.check ? L"Проверка без записи" : L"Пересчёт по свойствам зон"));
	}
	~Setup () override { ok.Detach (*this); cancel.Detach (*this); }
	void ButtonClicked (const DG::ButtonClickEvent& ev) override
	{
		if (ev.GetSource () == &cancel) { PostCloseRequest (DG::ModalDialog::Cancel); return; }
		cfg.selected = scope.GetItemCount () == 2 && scope.GetSelectedItem () == 1;
		cfg.tolerance = tolerance.GetValue ();
		cfg.fullPerimeter = fullPerimeter.IsChecked ();
		if (cfg.assign) {
			const auto index = types.GetSelectedItem ();
			if (index < 1 || size_t (index) > book.size ()) return;
			cfg.type = book[index-1];
			cfg.group = Trim (Wide (group.GetText ()));
			cfg.note = Trim (Wide (note.GetText ()));
			cfg.height = height.GetValue (); cfg.depth = depth.GetValue ();
			cfg.include = include.IsChecked ();
		}
		PostCloseRequest (DG::ModalDialog::Accept);
	}
};

struct Model {
	std::vector<Face> faces;
	std::map<API_Guid,Outline> outlines;
	size_t unread = 0;
	short story = 0;
	double level = 0;
	size_t unsupported = 0;
	bool Load ()
	{
		API_StoryInfo info = {};
		if (PC_GetStorySettings (&info) != NoError || !info.data) return false;
		story = info.actStory;
		std::map<short,double> levels;
		const size_t n = BMGetHandleSize (reinterpret_cast<GSConstHandle> (info.data))/sizeof (API_StoryType);
		for (size_t i = 0; i < n; ++i) levels[(*info.data)[i].index] = (*info.data)[i].level;
		BMKillHandle (reinterpret_cast<GSHandle*> (&info.data));
		if (!levels.count (story)) return false;
		level = levels[story];
		GS::Array<API_Guid> ids;
		if (ACAPI_Element_GetElemList (API_WallID,&ids,APIFilt_OnActFloor) != NoError) return false;
		for (const auto& id : ids) {
			API_Element e = {};
			e.header.guid = id;
			if (ACAPI_Element_Get (&e) != NoError || !levels.count (e.header.floorInd)) return false;
			if (!ACAPI_Element_Filter (id, APIFilt_IsVisibleByRenovation)) continue;
			auto& w = e.wall;
			API_Coord p[4] = {};
			double ux = 0, uy = 0;
			if (w.profileType != APISect_Normal || w.modelElemStructureType == API_ProfileStructure ||
				w.thickness <= Eps || !PC_BuildStraightWallQuad (e,p,ux,uy)) { ++unsupported; continue; }
			const double bottom = levels[e.header.floorInd] - level + w.bottomOffset;
			const double top = bottom+w.height;
			if (!std::isfinite (top+bottom) || top <= bottom) continue;
			const Point a {p[0].x,p[0].y}, b {p[1].x,p[1].y};
			// A normal wall has a single width; thickness1 can be unset.
			const double d = w.flipped ? -w.thickness : w.thickness;
			const Point c {b.x+uy*d,b.y-ux*d}, f {a.x+uy*d,a.y-ux*d};
			const Point middle { (a.x+c.x)*.5, (a.y+c.y)*.5 };
			Face face {a,b,middle,bottom,top,{}};
			for (auto kind : {API_DoorID,API_WindowID,API_OpeningID}) {
				GS::Array<API_Guid> holes;
				if (PC_GetConnectedElements (id,kind,&holes) != NoError) { face.incomplete = true; continue; }
				for (const auto& guid : holes) {
					API_Element op = {};
					op.header.guid = guid;
					if (ACAPI_Element_Get (&op) != NoError) { face.incomplete = true; continue; }
					if (!ACAPI_Element_Filter (guid,APIFilt_IsVisibleByRenovation)) continue;
					double x, z, width, height;
					if (kind == API_OpeningID) {
						const auto& g = op.opening.extrusionGeometryData;
						const auto& pt = g.frame.basePoint;
						if (g.parameters.basePolygonType != API_OpeningBasePolygonRectangular ||
							g.parameters.limitType != API_OpeningLimitInfinite || std::abs (g.frame.axisY.z) < .99999 ||
							std::abs (g.frame.axisX.x*ux+g.frame.axisX.y*uy) < .99999) {
							face.incomplete = true; continue;
						}
						x = (pt.x-a.x)*ux+(pt.y-a.y)*uy;
						width = g.parameters.width; height = g.parameters.height;
						z = pt.z-level-height*.5;
					} else {
						const auto& door = kind == API_DoorID ? op.door : op.window;
						x = door.objLoc; width = door.openingBase.width; height = door.openingBase.height;
						z = bottom+door.lower;
					}
					if (width <= Eps || height <= Eps || !std::isfinite (x+width+height+z)) { face.incomplete = true; continue; }
					const CutKind category = kind == API_DoorID ? CutKind::Door :
						(kind == API_WindowID ? CutKind::Window : CutKind::Opening);
					face.cuts.push_back ({x-width*.5,x+width*.5,z,z+height,category});
				}
			}
			faces.push_back (face);
			face.a = f; face.b = c;
			faces.push_back (std::move (face));
			faces.push_back ({a,f,middle,bottom,top,{}});
			faces.push_back ({b,c,middle,bottom,top,{}});
		}
		return true;
	}
};

bool Boundary (const API_Element& e, Outline& outline)
{
	struct Memo { API_ElementMemo m = {}; ~Memo () { ACAPI_DisposeElemMemoHdls (&m); } } memo;
	auto& m = memo.m;
	const auto& poly = e.zone.poly;
	if (poly.nSubPolys < 1 || poly.nCoords < 3 || poly.nArcs < 0 ||
		ACAPI_Element_GetMemo (e.header.guid,&m,APIMemoMask_Polygon) != NoError ||
		!m.coords || !*m.coords || !m.pends || !*m.pends ||
		BMGetHandleSize (reinterpret_cast<GSConstHandle> (m.coords)) != (size_t (poly.nCoords)+1)*sizeof (API_Coord) ||
		BMGetHandleSize (reinterpret_cast<GSConstHandle> (m.pends)) != (size_t (poly.nSubPolys)+1)*sizeof (Int32))
		return false;
	std::vector<size_t> arcs;
	if (poly.nArcs) {
		if (!m.parcs || !*m.parcs ||
			BMGetHandleSize (reinterpret_cast<GSConstHandle> (m.parcs)) != size_t (poly.nArcs)*sizeof (API_PolyArc))
			return false;
		for (int i = 0; i < poly.nArcs; ++i) arcs.push_back ((*m.parcs)[i].begIndex);
	}
	int beg = 1;
	for (int k = 1; k <= poly.nSubPolys; ++k) {
		const int end = (*m.pends)[k];
		if (end > poly.nCoords || end < beg+2) return false;
		Ring ring;
		for (int i = beg; i <= end; ++i) {
			const auto& p = (*m.coords)[i];
			if (!std::isfinite (p.x+p.y)) return false;
			ring.push_back ({p.x,p.y});
		}
		outline.rings.push_back (std::move (ring));
		beg = end+1;
	}
	return beg == poly.nCoords+1 && outline.Prepare (arcs);
}

// A room that is unselected or not assigned a finish still bounds its neighbours.
void LoadOutlines (const std::set<API_Guid>& ids, Model& model)
{
	for (const auto& id : ids) {
		API_Element e = {};
		e.header.guid = id;
		Outline outline;
		if (ACAPI_Element_Get (&e) != NoError || e.header.type != API_ZoneID ||
			e.header.floorInd != model.story || !Boundary (e,outline)) { ++model.unread; continue; }
		model.outlines.emplace (id,std::move (outline));
	}
}

void Compute (Zone& z, const Settings& cfg, const Schema& schema, const Model& model)
{
	API_Element e = {};
	e.header.guid = z.id;
	if (ACAPI_Element_Get (&e) != NoError || e.header.type != API_ZoneID || e.header.floorInd != model.story) {
		z.issue = L"Не удалось прочитать зону"; return;
	}
	z.stamp = e.header.modiStamp;
	z.name = Trim (Wide (S (e.zone.roomName)));
	z.number = Trim (Wide (S (e.zone.roomNoStr)));
	if (!schema.Read (z)) { z.issue = L"Свойства недоступны для классификации зоны"; return; }
	z.read = true;
	if (cfg.assign) {
		z.Set (Code,cfg.type.code); z.Set (Ceiling,cfg.type.ceiling); z.Set (Walls,cfg.type.wall);
		z.Set (Base,cfg.type.lower); z.next[Split].intValue = cfg.type.split;
		z.next[Depth].intValue = cfg.depth; z.next[Height].intValue = cfg.height;
		z.next[Include].boolValue = cfg.include;
		if (!cfg.group.empty ()) z.Set (Group,cfg.group);
		if (!cfg.note.empty ()) z.Set (Note,cfg.note);
	}
	if (z.Text (Group).empty () && cfg.assign) z.Set (Group,z.name);
	z.writable = !cfg.check && e.header.hotlinkGuid == APINULLGuid && e.header.lockId == 0 &&
		ACAPI_Element_Filter (z.id,APIFilt_IsEditable);
	if (!cfg.check && !z.writable) z.Warn (L"Только чтение");
	if (!z.Included ()) {
		z.Set (Publish,L"Нет"); z.Set (RowTitle,L"");
		z.Warn (L"Исключено из ведомости"); return;
	}
	if (z.number.empty ()) z.Warn (L"Нет номера");
	if (z.Text (Code).empty () || z.Text (Walls).empty () || z.Text (Ceiling).empty ()) {
		z.Warn (L"Не назначена отделка"); z.writable = false; return;
	}
	if (z.name.empty () && z.Text (Group).empty ()) { z.Warn (L"Нет имени зоны"); z.writable = false; return; }
	const double height = z.next[Height].intValue == 0 ? e.zone.roomHeight : z.next[Height].intValue*.001;
	const double split = z.next[Split].intValue*.001, depth = z.next[Depth].intValue*.001;
	if (!(height > 0) || split < 0 || split > height+Eps || depth < 0 || depth > 2 || (split == 0) != z.Text (Base).empty ()) {
		z.Warn (L"Проверьте высоту и низ стен"); z.writable = false; return;
	}
	const auto current = model.outlines.find (z.id);
	const double tolerance = cfg.tolerance*.001;
	Perimeter mode;
	mode.enabled = cfg.fullPerimeter;
	if (mode.enabled && current != model.outlines.end ()) {
		for (const auto& other : model.outlines) {
			if (other.first == z.id || !current->second.CloseTo (other.second,tolerance)) continue;
			const auto& edges = other.second.borders;
			mode.neighbours.insert (mode.neighbours.end (),edges.begin (),edges.end ());
		}
	}
	if (current == model.outlines.end () || current->second.curved ||
		!Calculate (current->second.rings,model.faces,e.zone.roomBaseLev,height,split,depth,tolerance,z.area,mode)) {
		z.Warn (e.zone.poly.nArcs ? L"Криволинейная граница зоны" : L"Не удалось вычислить контур зоны");
		z.writable = false; return;
	}
	const bool needWall = !z.Plain () || split > 0;
	if (needWall && (z.area.incomplete || (!cfg.fullPerimeter && !z.area.matched))) {
		z.Warn (z.area.incomplete ? L"Проверьте нестандартные проёмы" : L"Стены не найдены по контуру");
		z.writable = false; return;
	}
	if (needWall && z.area.missing > .001) z.Warn (L"Без стен " + Decimal (z.area.missing) + L" м");
	if (needWall && z.area.shortWall > .001) z.Warn (L"Неполная высота на " + Decimal (z.area.shortWall) + L" м");
	if (needWall && z.area.overlap) z.Warn (L"Совпали грани стен");
	if (needWall && cfg.fullPerimeter && model.unread && z.area.inferred > Eps)
		z.Warn (L"Прочитаны не все соседние зоны");
	z.next[CeilingArea].doubleValue = z.area.ceiling;
	z.next[WallArea].doubleValue = z.Plain () ? 0 : z.area.upper;
	z.next[BaseArea].doubleValue = z.area.lower;
	z.Set (Publish,L"Да");
	z.valid = true;
}

struct Table {
	std::vector<Zone> zones;
	std::vector<Fields> rows;
	std::vector<short> firstZone;
	size_t writes = 0, warnings = 0, invalid = 0, replace = 0;
	void GroupRows ()
	{
		std::map<Fields,std::vector<Zone*>> groups;
		std::map<W,int> numbers;
		for (auto& z : zones) {
			if (!z.number.empty ()) ++numbers[z.number];
			if (!z.valid) continue;
			const W group = z.Text (Group).empty () ? z.name : z.Text (Group);
			groups[{group,z.Text (Code),z.Text (Ceiling),z.Text (Walls),z.Text (Base),
				to_wstring (z.next[Split].intValue),z.Text (Note)}].push_back (&z);
		}
		for (const auto& entry : groups) {
			const auto& k = entry.first;
			Fields ids;
			double ceiling = 0, upper = 0, lower = 0;
			for (const auto z : entry.second) {
				ids.push_back (z->number);
				ceiling += z->next[CeilingArea].doubleValue;
				upper += z->next[WallArea].doubleValue;
				lower += z->next[BaseArea].doubleValue;
			}
			const W title = Caption (k[0], ids);
			for (auto z : entry.second) z->Set (RowTitle,title);
			firstZone.push_back (static_cast<short> (entry.second.front () - zones.data () + 1));
			rows.push_back ({title,k[2],Decimal (ceiling),k[3],entry.second.front ()->Plain () ? L"—" : Decimal (upper),
				k[4],k[5],Decimal (lower),k[6]});
		}
		for (auto& z : zones) {
			if (!z.number.empty () && numbers[z.number] > 1) z.Warn (L"Повтор номера");
			if (!z.valid && z.Text (Publish) == L"Да") z.Warn (L"В каталоге остались прежние данные");
			if (!z.read || (!z.valid && z.Included ())) ++invalid;
			if (z.warning || !z.issue.empty ()) ++warnings;
			if (!z.read || (!z.valid && z.Included ())) continue;
			for (int i = 0; i < Count; ++i) if (!Equal (z.old[i],z.next[i])) z.changed = true;
			if (z.writable && z.changed) {
				++writes;
				if (!z.old[Code].uniStringValue.IsEmpty ()) ++replace;
			}
			if (z.issue.empty ()) z.issue = z.changed ? L"Есть изменения" : L"Без изменений";
			if (z.area.inferred > Eps) z.issue += L" · По контуру " + Decimal (z.area.inferred) + L" м";
			if (z.area.shared > Eps) z.issue += L" · Исключено " + Decimal (z.area.shared) + L" м";
		}
	}
};

const Fields detailHeader {L"№",L"Помещение",L"Тип",L"Потолок, м²",L"Стены, м²",L"Низ, м²",L"h, мм",L"Проверка"};
const Fields summaryHeader {L"№ помещений",L"Потолок",L"S потолка, м²",L"Стены",L"S стен, м²",L"Низ стен",L"h, мм",L"S низа, м²",L"Примечание"};
Fields Details (const Zone& z)
{
	return {z.number,z.name,z.Text (Code),z.valid ? Decimal (z.area.ceiling) : L"—",
		z.valid && !z.Plain () ? Decimal (z.area.upper) : L"—",z.valid ? Decimal (z.area.lower) : L"—",
		to_wstring (z.next[Split].intValue),z.issue};
}
void Append (S& text, const Fields& cells)
{
	GS::Array<S> values;
	for (const W& c : cells) values.Push (U (c));
	PC_AppendTsvRow (text,values);
}

const Fields calcHeader {L"№",L"Помещение",L"P расч., м",L"h, м",L"P × h, м²",L"− По высоте",L"− Двери",
	L"− Окна",L"− Проёмы",L"+ Откосы",L"Итог, м²"};
const Fields partNames {L"Стены (как в ведомости)",L"Низ стен",L"Стены и низ вместе"};

struct CalcRow {
	Fields cells;
	W formula, perimeter;
	CalcRow (const Zone& z, Part part) : cells (calcHeader.size (),L"—")
	{
		cells[0] = z.number;
		cells[1] = z.name;
		if (!z.valid) { formula = z.issue; return; }
		const auto& a = z.area;
		const auto c = Explain (a,part,z.Plain ());
		const auto& b = c.band;
		perimeter = L"Периметр зоны " + Operand (a.perimeter) + L" м";
		if (a.shared > Eps) perimeter += L" − открытая граница с соседями " + Operand (a.shared) + L" м";
		if (a.missing > Eps) perimeter += L" − без стен " + Operand (a.missing) + L" м";
		perimeter += L" = " + Operand (a.UsedLength ()) + L" м";
		if (a.inferred > Eps) perimeter += L"   •   В том числе по контуру " + Operand (a.inferred) + L" м";
		cells[2] = Operand (a.UsedLength ());
		cells[10] = Decimal (c.net);
		if (!c.upperIncluded && !c.lowerIncluded) {
			formula = part == Part::Base ? L"Нижняя отделка не задана." :
				(z.Plain () ? L"Стены без отделки." : L"Нижняя отделка занимает всю высоту.");
			return;
		}
		cells[3] = Operand (b.height);
		cells[4] = Operand (a.UsedLength ()*b.height);
		cells[5] = Operand (b.heightLoss);
		cells[6] = Operand (b.doors);
		cells[7] = Operand (b.windows);
		cells[8] = Operand (b.openings);
		cells[9] = Operand (b.reveals);
		formula = Formula (a,c,cells[10]);
	}
};

class BreakdownDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::ListBoxObserver,
						public DG::PopUpObserver {
	DG::Button close, copy, csv;
	DG::PopUp parts;
	DG::SingleSelListBox list;
	DG::LeftText caption, perimeter, formula, note;
	const Table& table;
	Part part = Part::Walls;

	void Detail ()
	{
		const short index = list.GetSelectedItem ();
		if (index < 1 || size_t (index) > table.zones.size ()) return;
		const auto& z = table.zones[index-1];
		const CalcRow row (z,part);
		caption.SetText (U (z.number + L"  " + z.name + L"    •    " + partNames[size_t (part)]));
		perimeter.SetText (U (row.perimeter));
		formula.SetText (U (row.formula));
		note.SetText (U (z.valid ? L"Высота отделки " + Operand (z.area.upperBand.height + z.area.lowerBand.height) +
			L" м    •    Низ " + Operand (z.area.lowerBand.height) + L" м    •    Глубина откосов " +
			to_wstring (z.next[Depth].intValue) + L" мм    •    Итог округлён до 0,01 м²" : L"Зона не включена в расчёт."));
	}
	void Render ()
	{
		list.DisableDraw ();
		for (short i = 1; i <= list.GetItemCount (); ++i) {
			const CalcRow row (table.zones[i-1],part);
			for (short j = 1; j <= 11; ++j) list.SetTabItemText (i,j,U (row.cells[j-1]));
		}
		list.EnableDraw ();
		Detail ();
	}
	void ListBoxSelectionChanged (const DG::ListBoxSelectionEvent&) override { Detail (); }
	void PopUpChanged (const DG::PopUpChangeEvent&) override
	{
		const short index = parts.GetSelectedItem ();
		if (index < 1 || index > 3) return;
		part = static_cast<Part> (index-1);
		Render ();
	}
	void ButtonClicked (const DG::ButtonClickEvent& ev) override
	{
		if (ev.GetSource () == &close) { PostCloseRequest (DG::ModalDialog::Cancel); return; }
		const bool file = ev.GetSource () == &csv;
		W data (1,0xFEFF);
		S text;
		auto put = [&] (const Fields& cells) {
			if (file) data += CsvLine (cells);
			else Append (text,cells);
		};
		Fields header = calcHeader;
		header.insert (header.end (),{L"Часть стены",L"Периметр зоны, м",L"Открытая граница, м",
			L"Исключено без стены, м",L"В том числе по контуру, м",L"Формула",L"Проверка"});
		put (header);
		for (const auto& z : table.zones) {
			CalcRow row (z,part);
			auto length = [&] (double v) { return z.valid ? Operand (v) : W (); };
			row.cells.insert (row.cells.end (),{partNames[size_t (part)],length (z.area.perimeter),
				length (z.area.shared),length (z.area.missing),length (z.area.inferred),row.formula,z.issue});
			put (row.cells);
		}
		if (file) Export (L"Расчёт площади стен.csv",data);
		else if (!PC_CopyTextToClipboard (text)) Info (L"Не удалось скопировать расчёт.");
		else note.SetText (S (L"Таблица и формулы скопированы в буфер обмена."));
	}
public:
	BreakdownDialog (const Table& t, short index) :
		DG::ModalDialog (ACAPI_GetOwnResModule (),32654,ACAPI_GetOwnResModule ()),
		close (GetReference (),1), copy (GetReference (),2), csv (GetReference (),3), parts (GetReference (),4),
		list (GetReference (),5), caption (GetReference (),8), perimeter (GetReference (),9),
		formula (GetReference (),10), note (GetReference (),11), table (t)
	{
		for (auto b : {&close,&copy,&csv}) b->Attach (*this);
		for (const auto& name : partNames) Option (parts,name);
		parts.SelectItem (1);
		const short edges[] = {0,64,226,307,374,465,565,646,721,810,897,list.GetItemWidth ()};
		list.SetTabFieldCount (11); list.SetHeaderSynchronState (false); list.SetHeaderItemCount (11);
		for (short col = 1; col <= 11; ++col) {
			list.SetHeaderItemText (col,U (calcHeader[col-1]));
			list.SetHeaderItemSize (col,edges[col]-edges[col-1]);
			list.SetHeaderItemSizeableFlag (col,false);
			list.SetTabFieldProperties (col,edges[col-1],edges[col],col > 2 ? DG::ListBox::Right : DG::ListBox::Left,
				DG::ListBox::EndTruncate,false,true);
		}
		for (size_t i = 0; i < table.zones.size (); ++i) if (!list.AppendItem ()) break;
		if (list.GetItemCount ()) list.SelectItem (index > 0 && index <= list.GetItemCount () ? index : 1);
		Render ();
		if (size_t (list.GetItemCount ()) != t.zones.size ()) note.SetText (S (L"Показана часть зон. Экспорт содержит все зоны."));
		list.Attach (*this); parts.Attach (*this);
	}
	~BreakdownDialog () override
	{
		list.Detach (*this); parts.Detach (*this);
		for (auto b : {&close,&copy,&csv}) b->Detach (*this);
	}
};

class PreviewDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::ListBoxObserver {
	DG::Button save, close, copy, summary, csv;
	DG::SingleSelListBox list;
	DG::LeftText totals, explanation, issue, description;
	DG::Button toggle, breakdown;
	bool grouped = false, rendering = false, complete = false;
	const Table& table;
	const Settings& cfg;
	int missing;
	void Render ()
	{
		rendering = true;
		list.DisableDraw ();
		list.DeleteItem (DG::ListBox::AllItems);
		const short cols = grouped ? 9 : 8;
		list.SetTabFieldCount (cols); list.SetHeaderSynchronState (false); list.SetHeaderItemCount (cols);
		const short zoneEdges[] = {0,71,247,316,413,502,577,639,list.GetItemWidth ()};
		const short sumEdges[] = {0,188,306,380,492,563,682,743,812,list.GetItemWidth ()};
		const auto edges = grouped ? sumEdges : zoneEdges;
		const Fields header = grouped ? Fields {L"Помещения",L"Потолок",L"S, м²",L"Стены",L"S, м²",L"Низ стен",L"h, мм",L"S, м²",L"Примечание"} : detailHeader;
		for (short col = 1; col <= cols; ++col) {
			list.SetHeaderItemText (col,U (header[col-1]));
			list.SetHeaderItemSize (col,edges[col]-edges[col-1]);
			list.SetHeaderItemSizeableFlag (col,false);
			list.SetTabFieldProperties (col,edges[col-1],edges[col],DG::ListBox::Left,DG::ListBox::EndTruncate,false,true);
		}
		const size_t count = grouped ? table.rows.size () : table.zones.size ();
		for (size_t i = 0; i < count; ++i) {
			if (!list.AppendItem ()) break;
			const Fields cells = grouped ? table.rows[i] : Details (table.zones[i]);
			for (short col = 1; col <= cols; ++col)
				list.SetTabItemText (list.GetItemCount (),col,PC_SanitizeTsvCell (U (cells[col-1])));
		}
		if (!grouped) complete = size_t (list.GetItemCount ()) == count;
		save.SetStatus (!cfg.check && table.writes > 0 && complete && size_t (list.GetItemCount ()) == count);
		toggle.SetText (S (grouped ? L"Вернуться к зонам" : L"Показать ведомость"));
		if (list.GetItemCount ()) list.SelectItem (1);
		list.EnableDraw ();
		rendering = false;
		Detail ();
	}
	void Detail ()
	{
		if (rendering) return;
		const short index = list.GetSelectedItem ();
		if (grouped) {
			if (index < 1 || size_t (index) > table.rows.size ()) return;
			const auto& r = table.rows[index-1];
			issue.SetText (U (r[0] + L"    " + r[8]));
			description.SetText (PC_SanitizeTsvCell (U (r[1] + L"    /    " + r[3] + L"    /    " + r[5])));
			return;
		}
		if (index < 1 || size_t (index) > table.zones.size ()) return;
		const auto& z = table.zones[index-1];
		issue.SetText (U (z.number + L"  " + z.name + L"   •   " + z.issue));
		S s = U (z.Text (RowTitle) + L"    " + z.Text (Ceiling) + L"    /    " + z.Text (Walls) + L"    /    " + z.Text (Base));
		s.ReplaceAll ("\r"," "); s.ReplaceAll ("\n"," ");
		description.SetText (s);
	}
	void ListBoxSelectionChanged (const DG::ListBoxSelectionEvent&) override { Detail (); }
	void ButtonClicked (const DG::ButtonClickEvent& ev) override
	{
		auto b = ev.GetSource ();
		if (b == &breakdown) {
			short row = list.GetSelectedItem ();
			if (grouped && row > 0 && size_t (row) <= table.firstZone.size ()) row = table.firstZone[row-1];
			BreakdownDialog (table,row).Invoke ();
			return;
		}
		if (b == &toggle) { grouped = !grouped; Render (); return; }
		if (b == &close) { PostCloseRequest (DG::ModalDialog::Cancel); return; }
		if (b == &save) {
			if (!table.writes || cfg.check) return;
			W question = L"Записать изменения в зоны — " + to_wstring (table.writes) +
				L". Из них ранее заполнено — " + to_wstring (table.replace) + L".";
			if (missing) question += L"\nБудут созданы свойства в группе «Внутренняя отделка» — " + to_wstring (missing) + L".";
			if (cfg.assign) question += L"\nНазначение заменит описания, высоты и глубину откосов. Пустые группа и примечание сохранят прежние значения.";
			question += cfg.fullPerimeter ? L"\nПо периметру, кроме общих границ зон без стены." : L"\nТолько по найденным стенам.";
			if (table.warnings) question += L"\nПроверьте предупреждения. Зоны с ошибкой останутся без изменений.";
			if (cfg.selected) question += L"\nСписок номеров составлен по выборке. Для общей ведомости пересчитайте этаж.";
			if (Ask (question,L"Записать")) PostCloseRequest (DG::ModalDialog::Accept);
			return;
		}
		if (b == &csv) {
			W text = W (1,0xFEFF) + CsvLine (summaryHeader);
			for (const auto& r : table.rows) text += CsvLine (r);
			Export (L"Ведомость внутренней отделки.csv",text); return;
		}
		S text;
		if (b == &copy) {
			Append (text,detailHeader);
			for (const auto& z : table.zones) Append (text,Details (z));
		} else {
			Append (text,summaryHeader);
			for (const auto& r : table.rows) Append (text,r);
		}
		if (!PC_CopyTextToClipboard (text)) Info (L"Не удалось скопировать таблицу.");
		else issue.SetText (S (L"Таблица скопирована в буфер обмена."));
	}
public:
	PreviewDialog (const Table& t, const Settings& s, int fields, size_t skipped) :
		DG::ModalDialog (ACAPI_GetOwnResModule (),32653,ACAPI_GetOwnResModule ()),
		save (GetReference (),1), close (GetReference (),2), copy (GetReference (),3), summary (GetReference (),4),
		csv (GetReference (),5), list (GetReference (),6), totals (GetReference (),7), explanation (GetReference (),8),
		issue (GetReference (),9), description (GetReference (),10), toggle (GetReference (),12),
		breakdown (GetReference (),13), table (t), cfg (s), missing (fields)
	{
		for (auto b : {&save,&close,&copy,&summary,&csv,&toggle,&breakdown}) b->Attach (*this);
		totals.SetText (U (L"Зон " + to_wstring (t.zones.size ()) + L"     Строк ведомости " + to_wstring (t.rows.size ()) +
			L"     Замечаний по зонам " + to_wstring (t.warnings) + L"     К записи " + to_wstring (t.writes)));
		explanation.SetText (U (W (s.fullPerimeter ? L"По периметру без открытых границ между зонами" : L"Только по найденным стенам") +
			L"   •   Пропущено сложных стен " + to_wstring (skipped) + L"   •   Зон с ошибками " + to_wstring (t.invalid)));
		summary.SetStatus (!t.rows.empty ()); csv.SetStatus (!t.rows.empty ()); toggle.SetStatus (!t.rows.empty ());
		Render ();
		list.Attach (*this);
	}
	~PreviewDialog () override
	{
		list.Detach (*this);
		for (auto b : {&save,&close,&copy,&summary,&csv,&toggle,&breakdown}) b->Detach (*this);
	}
};

bool Collect (short story, std::set<API_Guid>& all, std::set<API_Guid>& selected)
{
	GS::Array<API_Guid> ids;
	if (ACAPI_Element_GetElemList (API_ZoneID,&ids,APIFilt_OnActFloor) != NoError) return false;
	for (const auto& id : ids) {
		API_Elem_Head h = {}; h.guid = id;
		if (ACAPI_Element_GetHeader (&h) != NoError) return false;
		if (h.floorInd == story && ACAPI_Element_Filter (id,APIFilt_IsVisibleByRenovation)) all.insert (id);
	}
	API_SelectionInfo info = {};
	GS::Array<API_Neig> selection;
	const auto err = ACAPI_Selection_Get (&info,&selection,false,false,API_InsidePartially);
	if (info.marquee.coords) BMKillHandle (reinterpret_cast<GSHandle*> (&info.marquee.coords));
	if (err != NoError && err != APIERR_NOSEL) return false;
	for (const auto& n : selection) if (all.count (n.guid)) selected.insert (n.guid);
	return true;
}
} // namespace

GSErrCode Do_RoomFinish (short command)
{
	API_WindowInfo window = {};
	if (PC_GetCurrentWindow (&window) != NoError || window.typeID != APIWind_FloorPlanID) {
		Info (L"Откройте план нужного этажа.",false); return NoError;
	}
	Settings cfg;
	cfg.assign = command == 1;
	cfg.check = command == 4;
	Catalog book;
	if ((cfg.assign || command == 3) && !LoadBook (book)) return NoError;
	if (command == 3) { BookDialog (book).Invoke (); return NoError; }
	Schema schema;
	if (!schema.Find ()) { Info (schema.error.empty () ? L"Не удалось получить свойства проекта." : schema.error); return NoError; }
	if (!cfg.assign && !schema.complete) {
		Info (L"Сначала назначьте отделку зонам. Это создаст недостающие свойства.",false); return NoError;
	}
	const auto ctx = PC_GetCurrentStoryContext ();
	std::set<API_Guid> all, selected;
	if (!ctx.hasContext || !Collect (ctx.actStory,all,selected)) { Info (L"Не удалось получить список зон."); return NoError; }
	if (all.empty ()) { Info (L"На текущем этаже нет зон.",false); return NoError; }
	if (Setup (book,cfg,selected.size ()).Invoke () != DG::ModalDialog::Accept) return NoError;
	const auto& ids = cfg.selected ? selected : all;
	if (ids.empty () || ids.size () > 30000) { Info (L"Выберите от 1 до 30 000 зон."); return NoError; }
	Model model;
	if (!model.Load () || model.story != ctx.actStory) { Info (L"Не удалось проверить стены этажа."); return NoError; }
	LoadOutlines (cfg.fullPerimeter ? all : ids,model);
	Table table;
	for (const auto& id : ids) {
		Zone z = {}; z.id = id;
		Compute (z,cfg,schema,model);
		table.zones.push_back (std::move (z));
	}
	std::sort (table.zones.begin (),table.zones.end (),[] (const Zone& a, const Zone& b) { return Natural (a.number,b.number); });
	table.GroupRows ();
	if (PreviewDialog (table,cfg,schema.missing,model.unsupported).Invoke () != DG::ModalDialog::Accept ||
		cfg.check || !table.writes) return NoError;

	const auto err = ACAPI_CallUndoableCommand (S (Title),[&] () -> GSErrCode {
		const auto now = PC_GetCurrentStoryContext ();
		if (!now.hasContext || now.actStory != ctx.actStory) return APIERR_CANCEL;
		for (const auto& z : table.zones) if (z.writable && z.changed) {
			API_Elem_Head head = {}; head.guid = z.id;
			Zone current = {}; current.id = z.id;
			schema.error = L"Повторите расчёт. Проверьте зону " + z.number;
			if (ACAPI_Element_GetHeader (&head) != NoError || head.modiStamp != z.stamp ||
				!ACAPI_Element_Filter (z.id,APIFilt_IsEditable) || !schema.Read (current)) return APIERR_CANCEL;
			for (int i = 0; i < Count; ++i) if (!Equal (current.old[i],z.old[i])) return APIERR_CANCEL;
		}
		schema.error.clear ();
		auto rc = schema.Create (table.zones);
		if (rc != NoError) return rc;
		for (const auto& z : table.zones) if (z.writable && z.changed) {
			rc = schema.Write (z,cfg.assign);
			if (rc != NoError) return rc;
		}
		return NoError;
	});
	if (err != NoError) Info (L"Запись отменена. Код Archicad " + to_wstring (err) + L".\n" + schema.error);
	else Info (L"Обновлено зон — " + to_wstring (table.writes) + L".\nОтмена через Ctrl+Z.",false);
	return NoError;
}
