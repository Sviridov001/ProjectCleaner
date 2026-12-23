#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace PC {
namespace Layouts {

constexpr size_t MaxRows = 30000; // DG list indices are signed shorts.
constexpr size_t MaxName = 255;   // UTF-16 code units, excluding the terminator.

struct Sheet {
	std::wstring id, name;
};

template<class Id>
bool IsAppended (const std::vector<Id>& before, const std::vector<Id>& after, const Id& added)
{
	return after.size () == before.size () + 1 && after.back () == added &&
		   std::equal (before.begin (), before.end (), after.begin ());
}

struct MasterFormat {
	double width, height, left, top, right, bottom;
	bool showBelow;

	bool Matches (const MasterFormat& other) const
	{
		const auto same = [] (double a, double b) { return std::fabs (a - b) < 1e-6; };
		return same (width, other.width) && same (height, other.height) &&
			same (left, other.left) && same (top, other.top) &&
			same (right, other.right) && same (bottom, other.bottom) && showBelow == other.showBelow;
	}
};

// The database ID is distinct from a navigator GUID. Only accept a single new sibling
// and leave every pre-existing item in its original relative position.
template<class Id, class MoveAfter>
bool AppendCreatedLayout (std::vector<Id>& expected, const std::vector<Id>& current, MoveAfter moveAfter)
{
	if (current.size () != expected.size () + 1) return false;
	size_t index = 0;
	while (index < expected.size () && expected[index] == current[index]) ++index;
	const Id& added = current[index];
	if (std::find (expected.begin (), expected.end (), added) != expected.end ()) return false;
	for (size_t i = index; i < expected.size (); ++i)
		if (current[i + 1] != expected[i]) return false;
	if (index != expected.size () && !moveAfter (added, expected.back ())) return false;
	expected.push_back (added);
	return true;
}

// IDs are for reference in the spreadsheet only. No target lookup uses them.
inline std::wstring Quote (const std::wstring& value)
{
	std::wstring out = L"\"";
	for (const auto c : value) {
		if (c == L'"') out += L'"';
		out += c;
	}
	return out + L'"';
}

inline std::wstring Serialize (const std::vector<Sheet>& rows, bool csv)
{
	std::wstring out;
	if (csv) out = L"\uFEFFID;\u041D\u0430\u0437\u0432\u0430\u043D\u0438\u0435 \u043C\u0430\u043A\u0435\u0442\u0430";
	for (const auto& row : rows) {
		if (!out.empty ()) out += L"\r\n";
		if (csv) out += Quote (row.id) + L";" + Quote (row.name);
		else out += row.name;
	}
	return out;
}

inline bool ReadField (const std::wstring& line, size_t& pos, wchar_t delimiter, std::wstring& field)
{
	if (pos < line.size () && line[pos] == L'"') {
		++pos;
		while (pos < line.size ()) {
			const auto c = line[pos++];
			if (c != L'"') field += c;
			else if (pos < line.size () && line[pos] == L'"') {
				field += L'"';
				++pos;
			} else return pos == line.size () || line[pos] == delimiter;
		}
		return false;
	}
	while (pos < line.size () && line[pos] != delimiter) {
		if (line[pos] == L'"') return false;
		field += line[pos++];
	}
	return true;
}

inline bool ValidName (const std::wstring& name)
{
	if (name.empty () || name.size () > MaxName || name.find_first_not_of (L" \u00A0") == std::wstring::npos)
		return false;
	for (size_t i = 0; i < name.size (); ++i) {
		const auto c = name[i];
		if (c < 32 || (c >= 0xDC00 && c <= 0xDFFF)) return false;
		if (c >= 0xD800 && c <= 0xDBFF) {
			if (++i == name.size () || name[i] < 0xDC00 || name[i] > 0xDFFF) return false;
		}
	}
	return true;
}

enum class Error { None, Empty, Header, Format, Name, Count };
struct Parsed {
	std::vector<std::wstring> names;
	Error error = Error::None;
	size_t line = 0;
};

// Files contain a header and two columns. The clipboard is plain text,
// one name per line, so punctuation and leading digits always remain literal.
inline Parsed Parse (const std::wstring& input, bool csv)
{
	Parsed result;
	size_t pos = !input.empty () && input.front () == 0xFEFF ? 1 : 0;
	wchar_t delimiter = L';';
	bool header = csv;
	while (pos < input.size ()) {
		++result.line;
		const size_t end = input.find_first_of (L"\r\n", pos);
		const auto line = input.substr (pos, end - pos);
		pos = end == std::wstring::npos ? input.size () : end + 1;
		if (pos < input.size () && input[pos - 1] == L'\r' && input[pos] == L'\n') ++pos;
		if (line.empty ()) continue;
		std::wstring name;
		if (csv) {
			if (header && (line.find (L"ID,") == 0 || line.find (L"\"ID\",") == 0)) delimiter = L',';
			std::wstring id;
			size_t cursor = 0;
			if (!ReadField (line, cursor, delimiter, id) || cursor == line.size () ||
				line[cursor++] != delimiter || !ReadField (line, cursor, delimiter, name) || cursor != line.size ()) {
				result.error = Error::Format;
				break;
			}
			if (header) {
				if (id != L"ID" || name.empty ()) { result.error = Error::Header; break; }
				header = false;
				continue;
			}
		} else name = line;
		if (!ValidName (name)) { result.error = Error::Name; break; }
		if (result.names.size () >= MaxRows) { result.error = Error::Count; break; }
		result.names.push_back (std::move (name));
	}
	if (result.error != Error::None) result.names.clear ();
	else if (result.names.empty ()) result.error = Error::Empty;
	return result;
}

} // namespace Layouts
} // namespace PC
