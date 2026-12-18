#pragma once

#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace PC {
namespace Schedule {

inline bool IsNumber (const std::string& value)
{
	const size_t first = value.find_first_not_of (" \t\r\n");
	return first != std::string::npos &&
		value.find_first_not_of ("0123456789", first) > value.find_last_not_of (" \t\r\n");
}

// Archicad sorts text properties lexicographically.
inline std::string FormatOpeningNumber (int number)
{
	return (number >= 1 && number <= 9 ? " " : "") + std::to_string (number);
}

// Integer micrometres avoid splitting equal dimensions because of floating-point noise.
using Size = std::pair<int, int>;

inline bool FromMetres (double width, double height, Size& size)
{
	if (!(width > 0 && width <= 1000 && height > 0 && height <= 1000))
		return false;
	size = { static_cast<int> (std::lround (width * 1e6)), static_cast<int> (std::lround (height * 1e6)) };
	return size.first > 0 && size.second > 0;
}

inline std::string Millimetres (int microns)
{
	std::string result = std::to_string (microns / 1000);
	if (microns % 1000 != 0) {
		result += "," + std::to_string (1000 + microns % 1000).substr (1);
		while (result.back () == '0') result.pop_back ();
	}
	return result;
}

inline void Replace (std::string& text, const std::string& token, const std::string& replacement)
{
	size_t pos = 0;
	while ((pos = text.find (token, pos)) != std::string::npos) {
		text.replace (pos, token.size (), replacement);
		pos += replacement.size ();
	}
}

inline std::string Compact (std::string text)
{
	for (const char* space : { " ", "\t", "\r", "\n", u8"\u00a0", u8"\u202f" })
		Replace (text, space, "");
	for (const char* separator : { "X", u8"\u00d7", u8"\u0445", u8"\u0425" })
		Replace (text, separator, "x");
	return text;
}

// Accept metric W x H values, including one trailing unit shared by both fields.
inline bool ReadDimension (const std::string& text, double& value, double& scale)
{
	size_t pos = 0;
	value = 0;
	scale = 0;
	while (pos < text.size () && text[pos] >= '0' && text[pos] <= '9')
		value = 10 * value + (text[pos++] - '0');
	if (pos == 0) return false;
	if (pos < text.size () && (text[pos] == ',' || text[pos] == '.')) {
		const size_t start = ++pos;
		double place = 0.1;
		while (pos < text.size () && text[pos] >= '0' && text[pos] <= '9') {
			value += place * (text[pos++] - '0');
			place *= 0.1;
		}
		if (pos == start) return false;
	}
	const std::string unit = text.substr (pos);
	if (unit == "mm" || unit == u8"\u043c\u043c") scale = 0.001;
	else if (unit == "cm" || unit == u8"\u0441\u043c") scale = 0.01;
	else if (unit == "m" || unit == u8"\u043c") scale = 1.0;
	else if (!unit.empty ()) return false;
	return value > 0;
}

inline bool ParseSize (const std::string& text, Size& size)
{
	const auto compact = Compact (text);
	const auto x = compact.find ('x');
	double w, h, sw, sh;
	if (x == std::string::npos || !ReadDimension (compact.substr (0, x), w, sw) ||
		!ReadDimension (compact.substr (x + 1), h, sh))
		return false;
	if (sw == 0) sw = sh == 0 ? 0.001 : sh;
	if (sh == 0) sh = sw;
	return FromMetres (w * sw, h * sh, size);
}

// Number only the accepted sizes. std::pair sorts by width, then height.
template<class Door>
class Groups {
	std::map<Size, std::vector<Door>> bySize;
public:
	void Add (const Size& size, const Door& door) { bySize[size].push_back (door); }

	template<class Visitor>
	void Enumerate (Visitor visit) const
	{
		int number = 0;
		for (const auto& entry : bySize)
			visit (++number, entry.first, entry.second);
	}
};

} // namespace Schedule
} // namespace PC
