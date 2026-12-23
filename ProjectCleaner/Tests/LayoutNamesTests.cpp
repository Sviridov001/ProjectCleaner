#include "LayoutNames.hpp"
#include "LayoutCsvFile.hpp"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::printf ("Failure at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int main ()
{
	using namespace PC::Layouts;
	// A2 landscape with asymmetric margins. A change to any individual
	// setting, including the AC26 80 x 80 reset, must stop the batch.
	const MasterFormat original {594, 420, 20, 10, 5, 15, false};
	CHECK (original.Matches (original));
	CHECK (!original.Matches ({80, 80, 0, 0, 0, 0, true}));
	CHECK (!original.Matches ({420, 594, 20, 10, 5, 15, false}));
	for (auto field : {&MasterFormat::width, &MasterFormat::height, &MasterFormat::left,
					   &MasterFormat::top, &MasterFormat::right, &MasterFormat::bottom}) {
		auto changed = original;
		changed.*field += 0.1;
		CHECK (!original.Matches (changed));
	}
	auto changed = original;
	changed.showBelow = true;
	CHECK (!original.Matches (changed));
	const std::vector<Sheet> sheets {{L"2", L"Фасад 1-11 М1:100"}, {L"3;4", L"План на отм. +3,000; \"А\""},
		{L"", L"Фасад 1-11 М1:100"}, {L"02", L"  01 Вход  "}};
	for (bool csv : {false, true}) {
		auto data = Serialize (sheets, csv);
		auto rows = Parse (data + L"\r\n", csv);
		CHECK (rows.error == Error::None && rows.names.size () == sheets.size ());
		for (size_t i = 0; i < sheets.size (); ++i) CHECK (rows.names[i] == sheets[i].name);
		CHECK (Parse (Serialize ({}, csv), csv).error == Error::Empty);

		// Direct creation after the last sibling should require no later move.
		std::vector<int> placed {11, 12, 90};
		for (size_t i = 0; i < rows.names.size (); ++i) {
			auto siblings = placed;
			siblings.push_back (100 + static_cast<int> (i));
			CHECK (AppendCreatedLayout (placed, siblings, [] (int, int) { return false; }));
			CHECK (placed == siblings);
		}

		// Simulate Archicad inserting each new layout first, even when two
		// titles are identical. ID 90 represents a trailing nested subset.
		for (const auto& initial : {std::vector<int> {}, {11, 12}, {11, 12, 90}}) {
			auto expected = initial, actual = initial;
			for (size_t i = 0; i < rows.names.size (); ++i) {
				const int created = 100 + static_cast<int> (i);
				actual.insert (actual.begin (), created);
				const auto snapshot = actual;
				CHECK (AppendCreatedLayout (expected, snapshot, [&] (int added, int previous) {
					if (added != created || actual.back () != previous) return false;
					actual.erase (actual.begin ());
					actual.push_back (added);
					return IsAppended (expected, actual, added);
				}));
			}
			auto wanted = initial;
			wanted.insert (wanted.end (), {100, 101, 102, 103});
			CHECK (expected == wanted && actual == wanted);
		}
	}
	std::vector<int> order {1, 2, 3};
	CHECK (IsAppended (order, {1, 2, 3, 4}, 4));
	CHECK (!IsAppended (order, {4, 1, 2, 3}, 4));
	CHECK (!IsAppended (order, {1, 2, 3, 5}, 4));
	CHECK (!IsAppended (order, {2, 1, 3, 4}, 4));
	CHECK (!IsAppended (order, {}, 4));
	CHECK (!AppendCreatedLayout (order, {4, 1, 2, 3}, [&] (int added, int) {
		// The host reported success, but the new sheet stayed at the front.
		return IsAppended (order, {4, 1, 2, 3}, added);
	}));
	CHECK (order == std::vector<int> ({1, 2, 3}));
	int moves = 0;
	auto move = [&] (int added, int previous) { ++moves; return added == 5 && previous == 4; };
	CHECK (AppendCreatedLayout (order, {1, 2, 3, 4}, move) && moves == 0);
	CHECK (AppendCreatedLayout (order, {1, 5, 2, 3, 4}, move) && moves == 1);
	CHECK (!AppendCreatedLayout (order, {1, 2, 3, 4, 5}, move));
	CHECK (!AppendCreatedLayout (order, {1, 2, 3, 4, 5, 5}, move));
	CHECK (!AppendCreatedLayout (order, {6, 1, 2, 4, 3, 5}, move));
	CHECK (!AppendCreatedLayout (order, {6, 7, 1, 2, 3, 4, 5}, move));
	CHECK (moves == 1);
	CHECK (!AppendCreatedLayout (order, {6, 1, 2, 3, 4, 5}, move) && moves == 2);
	CHECK (order == std::vector<int> ({1, 2, 3, 4, 5}));
	CHECK (Parse (L"ID,Название\n3,\"План, 1\"\n", true).names == std::vector<std::wstring> {L"План, 1"});
	CHECK (Parse (L"ID;Название\n1;План\n2;\"Ошибка", true).names.empty ());
	CHECK (Parse (L"ID;Название\n1;План\n2;\"Ошибка", true).line == 3);
	CHECK (Parse (L"ID;Название\n1;A;B", true).error == Error::Format);
	CHECK (Parse (L"ID;Название\n1;", true).error == Error::Name);
	CHECK (Parse (L"1;A\n2;B", true).error == Error::Header);
	CHECK (Parse (L"План\n\nФасад\rРазрез\r\n", false).names.size () == 3);
	CHECK (Parse (L"План\nФасад\tРазрез", false).names.empty ());
	CHECK (Parse (L"   ", false).error == Error::Name);
	CHECK (Parse (std::wstring (255, L'Я'), false).names.size () == 1);
	CHECK (Parse (std::wstring (256, L'Я'), false).error == Error::Name);
	CHECK (!ValidName (std::wstring (1, 0xD800)));
	CHECK (!ValidName (std::wstring (1, 0xDC00)));
	CHECK (ValidName (std::wstring (1, 0xD800) + std::wstring (1, 0xDC00)));
	std::wstring large;
	for (size_t i = 0; i <= MaxRows; ++i) large += L"A\n";
	CHECK (Parse (large, false).error == Error::Count);

	// Use a unique file in the test build directory. Exercise real UTF-8
	// conversion, replacement and the same import path used by the dialog.
	wchar_t path[MAX_PATH] = {};
	CHECK (GetTempFileNameW (L".", L"мак", 0, path) != 0);
	const auto csv = Serialize (sheets, true);
	CHECK (WriteCsv (path, csv));
	std::wstring loaded;
	CHECK (ReadCsv (path, loaded) && loaded == csv);
	CHECK (Parse (loaded, true).names.size () == sheets.size ());
	CHECK (!WriteCsv (path, std::wstring (1, 0xD800)));
	CHECK (ReadCsv (path, loaded) && loaded == csv);
	CHECK (WriteCsv (path, L"ID;Название\r\n01;План"));
	CHECK (ReadCsv (path, loaded) && Parse (loaded, true).names == std::vector<std::wstring> {L"План"});
	CHECK (DeleteFileW (path));
	return 0;
}
