#pragma once
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cwchar>
#include <tuple>

namespace PC { namespace Finish {
using W = std::wstring;
using Fields = std::vector<W>;
struct Type {
	W code, name, ceiling, wall, lower;
	int split = 0;
};
using Catalog = std::vector<Type>;

inline W Trim (const W& s)
{
	const auto i = s.find_first_not_of (L" \t\r\n");
	return i == W::npos ? W () : s.substr (i, s.find_last_not_of (L" \t\r\n")-i+1);
}
inline bool Valid (const Type& t)
{
	return !Trim (t.code).empty () && !Trim (t.name).empty () && !Trim (t.ceiling).empty () && !Trim (t.wall).empty () &&
		t.code.find_first_of (L"\r\n\t") == W::npos && t.code.size () <= 40 && t.name.size () <= 140 &&
		t.wall.size () <= 3000 && t.ceiling.size () <= 3000 && t.lower.size () <= 3000 &&
		t.split >= 0 && t.split <= 50000 && (t.split == 0) == Trim (t.lower).empty ();
}
inline W CsvLine (const Fields& cells)
{
	W line;
	for (const W& cell : cells) {
		if (!line.empty ()) line += L';';
		line += L'"';
		for (auto c : cell) {
			if (c == L'"') line += L'"';
			line += c;
		}
		line += L'"';
	}
	return line + L"\r\n";
}
inline Fields Columns () { return { L"Код", L"Назначение", L"Потолок", L"Стены", L"Низ стен", L"Высота низа, мм" }; }
inline W Serialize (const Catalog& book)
{
	W text = W (1, 0xFEFF) + CsvLine (Columns ());
	for (const auto& t : book)
		text += CsvLine ({t.code,t.name,t.ceiling,t.wall,t.lower,std::to_wstring (t.split)});
	return text;
}
inline bool Parse (const W& text, Catalog& book)
{
	Catalog parsed;
	Fields row;
	W cell;
	std::map<W, bool> used;
	bool header = false, quoted = false, ended = false;
	for (size_t i = !text.empty () && text.front () == 0xFEFF ? 1 : 0; i <= text.size (); ++i) {
		wchar_t c = i == text.size () ? L'\n' : text[i];
		if (!c || cell.size () > 3000 || row.size () > 6) return false;
		if (quoted) {
			if (c != L'"') cell += c;
			else if (i+1 < text.size () && text[i+1] == L'"') { cell += c; ++i; }
			else { ended = true; quoted = false; }
			continue;
		}
		if (c == L';' || c == L'\r' || c == L'\n') {
			row.push_back (Trim (cell)); cell.clear (); ended = false;
			if (c == L';') continue;
			if (row.size () == 1 && row.front ().empty ()) { row.clear (); continue; }
			if (!header) {
				if (row != Columns ()) return false;
				header = true;
			} else {
				if (row.size () != 6 || used[row[0]] || row[5].empty () || row[5].size () > 5 ||
					row[5].find_first_not_of (L"0123456789") != W::npos) return false;
				Type t { row[0], row[1], row[2], row[3], row[4], int (std::wcstol (row[5].c_str (), nullptr, 10)) };
				if (!Valid (t) || parsed.size () >= 1000) return false;
				used[t.code] = true;
				parsed.push_back (t);
			}
			row.clear ();
		} else if (ended) return false;
		else if (c == L'"' && cell.empty ()) quoted = true;
		else if (c == L'"') return false;
		else cell += c;
	}
	if (quoted || parsed.empty ()) return false;
	book.swap (parsed);
	return true;
}

inline bool Natural (const W& a, const W& b)
{
	size_t i = 0, j = 0;
	auto digit = [] (wchar_t c) { return c >= L'0' && c <= L'9'; };
	while (i < a.size () && j < b.size ()) {
		if (digit (a[i]) && digit (b[j])) {
			size_t p = i, q = j;
			while (i < a.size () && digit (a[i])) ++i;
			while (j < b.size () && digit (b[j])) ++j;
			while (p < i && a[p] == L'0') ++p;
			while (q < j && b[q] == L'0') ++q;
			if (i-p != j-q) return i-p < j-q;
			int n = a.compare (p,i-p,b,q,j-q);
			if (n != 0) return n < 0;
		} else {
			if (a[i] != b[j]) return a[i] < b[j];
			++i; ++j;
		}
	}
	return i == a.size () && (j < b.size () || a < b);
}
inline W Caption (const W& group, Fields numbers)
{
	std::sort (numbers.begin (), numbers.end (), Natural);
	W list;
	for (const auto& n : numbers) if (!n.empty ()) list += (list.empty () ? L"" : L", ") + n;
	return list.empty () ? group : group + L" (" + list + L")";
}
} }
