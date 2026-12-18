#include "OpeningSchedule.hpp"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::printf ("Failure at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int main ()
{
	using namespace PC::Schedule;
	for (const char* valid : { "0", "01", " 12 ", "99999999999999999999" })
		CHECK (IsNumber (valid));
	for (const char* invalid : { "", " \t", "1 2", "1.5", "-1", u8"1а", u8"ДП-1", "---", u8"<Не определено>" })
		CHECK (!IsNumber (invalid));

	for (int n = 1; n <= 9; ++n) {
		const auto label = FormatOpeningNumber (n);
		CHECK (label == " " + std::to_string (n));
		CHECK (IsNumber (label));
		CHECK (FormatOpeningNumber (std::stoi (label)) == label);
	}
	CHECK (FormatOpeningNumber (9) < FormatOpeningNumber (10));
	for (int n : { 0, 10, 11, 99, 100 })
		CHECK (FormatOpeningNumber (n) == std::to_string (n));

	Size measured, parsed;
	CHECK (FromMetres (0.7000000000001, 2.1, measured));
	for (const char* value : { "700x2100", "700 X 2100", u8"700×2100", u8"700 х 2 100 мм",
							   u8"700 мм Х 2100 мм", u8"70×210 см", u8"0,7 × 2,1 м", "0.7m x 2.1m" }) {
		CHECK (ParseSize (value, parsed));
		CHECK (parsed == measured);
	}
	for (const char* value : { "x2100", "700", "700x0", "-700x2000", "700x2100x5", "700x2100?" })
		CHECK (!ParseSize (value, parsed));
	CHECK (ParseSize ("802.5x2100", parsed));
	CHECK (Millimetres (parsed.first) == "802,5" && Millimetres (parsed.second) == "2100");

	// Input is deliberately out of order, with duplicate sizes and excluded marks.
	const char* previous[] = { "3", "7", "", "01", "0", "15", u8"ДП-1", "2" };
	const char* sizes[] = { "800x2100", "900x2100", "600x2100", "700x2400",
							"800x2000", "700x2400", "650x2100", "800x2100" };
	auto renumber = [&] (bool addSmallest) {
		Groups<int> groups;
		for (int i = 0; i < 8; ++i) {
			Size size;
			if (IsNumber (previous[i]) && ParseSize (sizes[i], size))
				groups.Add (size, i);
		}
		if (addSmallest) groups.Add ({600000, 2100000}, 8);
		std::vector<int> numbers (9);
		groups.Enumerate ([&] (int number, const Size&, const std::vector<int>& rows) {
			for (int row : rows) numbers[row] = number;
		});
		return numbers;
	};
	CHECK (renumber (false) == std::vector<int> ({3, 4, 0, 1, 2, 1, 0, 3, 0}));
	CHECK (renumber (true) == std::vector<int> ({4, 5, 0, 2, 3, 2, 0, 4, 1}));
	return 0;
}
