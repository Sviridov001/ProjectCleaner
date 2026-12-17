#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace PC {

// All abscissas stay relative to the original wall reference line, including
// door centres. The outside corner of a cleaned junction may lie beyond it.
struct LintelWallEnds {
	double start = 0.0;
	double end;

	explicit LintelWallEnds (double length) : end (length) {}

	void IncludeOutline (double s)
	{
		if (!std::isfinite (s)) return;
		if (s < start) start = s;
		if (s > end) end = s;
	}

	// At an L-joint the partner can own the corner in the cleaned polygon.
	// Use its far face only when its thickness actually spans this end.
	void IncludeCorner (bool atStart, double faceA, double faceB)
	{
		if (!std::isfinite (faceA) || !std::isfinite (faceB)) return;
		if (faceA > faceB) std::swap (faceA, faceB);
		const double joint = atStart ? start : end;
		if (faceA > joint + 1e-8 || faceB < joint - 1e-8) return;
		IncludeOutline (atStart ? faceA : faceB);
	}
};

// All geometry is in metres. Only the displayed dimensions are rounded.
struct LintelBearing {
	double left;
	double right;
	LintelWallEnds wall;

	bool leftShort;
	bool rightShort;

	static constexpr double Required () { return 0.250; }
	static constexpr double Tolerance () { return 1e-8; }

	LintelBearing (const LintelWallEnds& ends, double center, double width) :
		left (center - width / 2), right (center + width / 2), wall (ends),
		leftShort (left - ends.start < Required () - Tolerance ()),
		rightShort (ends.end - right < Required () - Tolerance ())
	{
	}

	LintelBearing (double length, double center, double width) :
		LintelBearing (LintelWallEnds (length), center, width) {}

	bool IsValid () const
	{
		return std::isfinite (wall.end) && left >= wall.start - Tolerance () &&
			   right <= wall.end + Tolerance () && right > left;
	}

	// A neighbouring opening can interrupt either or both bearing intervals.
	void ConsiderOpening (double begin, double end)
	{
		if (begin < left - Tolerance () && end > left - Required () + Tolerance ())
			leftShort = true;
		if (end > right + Tolerance () && begin < right + Required () - Tolerance ())
			rightShort = true;
	}

	int ShortSides () const { return int (leftShort) + int (rightShort); }
};

struct LintelOpening {
	double left, right;
	int door; // Index in the wall's selection, or -1 for an unselected opening.
};

struct LintelSpan {
	std::vector<int> doors;
	double width;
	int shortSides;

	bool IsChain () const { return doors.size () > 2; }
};

// Each call covers one wall on one story. Sort along the wall, not by click order.
inline std::vector<LintelSpan> LintelSpans (const LintelWallEnds& ends, std::vector<LintelOpening> openings)
{
	std::sort (openings.begin (), openings.end (), [] (const LintelOpening& a, const LintelOpening& b) {
		return a.left < b.left || (a.left == b.left && a.right < b.right);
	});
	std::vector<LintelSpan> result;
	for (size_t first = 0; first < openings.size ();) {
		if (openings[first].door < 0) {
			++first;
			continue;
		}
		// Consume the entire run before deciding whether a pair can be assigned.
		size_t last = first;
		while (last + 1 < openings.size () && openings[last + 1].door >= 0) {
			const double gap = openings[last + 1].left - openings[last].right;
			if (gap < -LintelBearing::Tolerance () || gap >= 0.500 - LintelBearing::Tolerance ())
				break;
			++last;
		}
		const double left = openings[first].left;
		const double right = openings[last].right;
		LintelBearing bearing (ends, (left + right) / 2, right - left);
		LintelSpan span = {};
		for (size_t i = 0; i < openings.size (); ++i) {
			if (i >= first && i <= last)
				span.doors.push_back (openings[i].door);
			else
				bearing.ConsiderOpening (openings[i].left, openings[i].right);
		}
		span.width = right - left;
		span.shortSides = bearing.ShortSides ();
		result.push_back (std::move (span));
		first = last + 1;
	}
	return result;
}

inline std::vector<LintelSpan> LintelSpans (double length, std::vector<LintelOpening> openings)
{
	return LintelSpans (LintelWallEnds (length), std::move (openings));
}

inline std::string Decimetres (double metres)
{
	// One thousandth of a decimetre is 0.1 mm. Use a locale-independent comma.
	const long long units = std::llround (metres * 10000.0);
	std::string result = std::to_string (units / 1000);
	if (units % 1000 != 0) {
		result += "," + std::to_string (1000 + units % 1000).substr (1);
		while (result.back () == '0')
			result.pop_back ();
	}
	return result;
}

inline std::string LintelMark (double thickness, double width, int shortSides)
{
	std::string mark = u8"\u041f\u043c" + Decimetres (thickness) + "-" + Decimetres (width);
	if (shortSides != 0)
		mark += "." + std::to_string (shortSides);
	return mark;
}

} // namespace PC
