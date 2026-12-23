#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace PC {

enum class LintelContact { Start, End, Crossing, Flush };

// Coordinates are measured along the host wall, with n=0 at its mid-thickness.
// Only an actual contact at the original end can extend the bearing.
struct LintelWallEnds {
	double start = 0.0;
	double end;
	double referenceLength;
	int material;
	double outlineStart = 0.0, outlineEnd;

	static constexpr double JointTolerance () { return 1e-6; } // 0.001 mm

	explicit LintelWallEnds (double length, int buildingMaterial = 0) :
		end (length), referenceLength (length), material (buildingMaterial), outlineEnd (length) {}

	bool SameMaterial (int other) const
	{
		return material > 0 && material == other;
	}

	// A corner can be reported as a crossing. Compare reference endpoints
	// in the host's reference frame, before shifting to its physical midline.
	LintelContact ResolveContact (LintelContact kind, double s, double n) const
	{
		if (kind == LintelContact::Start || kind == LintelContact::End || std::fabs (n) > JointTolerance ())
			return kind;
		if (std::fabs (s) <= JointTolerance ()) return LintelContact::Start;
		if (std::fabs (s - referenceLength) <= JointTolerance ()) return LintelContact::End;
		return kind;
	}

	void ObserveOutline (double s)
	{
		if (!std::isfinite (s)) return;
		outlineStart = (std::min) (outlineStart, s);
		outlineEnd = (std::max) (outlineEnd, s);
	}

	void IncludeJoint (int otherMaterial, LintelContact contact, double faceA, double faceB,
					   double nA, double nB, double halfWidth)
	{
		constexpr double eps = JointTolerance ();
		if (!SameMaterial (otherMaterial) || !std::isfinite (faceA) || !std::isfinite (faceB) ||
			!std::isfinite (nA) || !std::isfinite (nB)) return;
		if (faceA > faceB) std::swap (faceA, faceB);
		if (nA > nB) std::swap (nA, nB);
		if (nA > halfWidth + eps || nB < -halfWidth - eps) return;
		// A shared endpoint can terminate at the inside face. For a side
		// contact that falls short of the usual reach, require confirmation
		// from BOTH the cleaned host contour and the same-material return.
		const double reach = contact == LintelContact::Flush ? halfWidth :
			(contact == LintelContact::Crossing ? 0.0 : -halfWidth);
		if (nA > -reach + eps || nB < reach - eps) {
			faceA = (std::max) (faceA, outlineStart);
			faceB = (std::min) (faceB, outlineEnd);
		}
		if (contact != LintelContact::End && faceA < start && faceB >= -eps)
			start = faceA;
		if (contact != LintelContact::Start && faceA <= referenceLength + eps && faceB > end)
			end = faceB;
	}
};

// A parallel wall can support the lintel without being eligible for a shared
// mark. Project its faces onto the host midline frame, and measure only the
// solid length from the touching end to the first opening.
struct LintelContinuation {
	bool atStart = false;
	bool fromBeg = false;
	double jointS = 0.0;
	double length = 0.0;
	double solid = 0.0;

	bool Init (const LintelWallEnds& host, int material, double sBeg, double sEnd,
			   double nA, double nB, double halfWidth)
	{
		constexpr double eps = LintelWallEnds::JointTolerance ();
		if (!host.SameMaterial (material) || !std::isfinite (sBeg) || !std::isfinite (sEnd) ||
			!std::isfinite (nA) || !std::isfinite (nB) || std::fabs (sEnd - sBeg) <= eps)
			return false;
		if (nA > nB) std::swap (nA, nB);
		if (nA > -halfWidth + eps || nB < halfWidth - eps) return false;
		// At a three-wall junction the continuation may stop anywhere
		// between the reference endpoint and a verified transverse face.
		atStart = (std::max) (sBeg, sEnd) <= eps;
		jointS = atStart ? (std::max) (sBeg, sEnd) : (std::min) (sBeg, sEnd);
		if (jointS < host.start - eps || jointS > host.end + eps ||
			(!atStart && jointS < host.referenceLength - eps))
			return false;
		fromBeg = atStart ? sBeg > sEnd : sBeg < sEnd;
		length = solid = std::fabs (sEnd - sBeg);
		return true;
	}

	void ConsiderOpening (double begin, double end)
	{
		if (end <= 0.0 || begin >= length) return;
		solid = (std::min) (solid, (std::max) (0.0, fromBeg ? begin : length - end));
	}

	void Apply (LintelWallEnds& host) const
	{
		// Absolute positions avoid counting the return twice on overlapping walls.
		if (atStart) host.start = (std::min) (host.start, jointS - solid);
		else host.end = (std::max) (host.end, jointS + solid);
	}
};

// All geometry is in metres. The bearing allowance does not affect wall
// contacts, opening widths or the 500 mm rule for pairing doors.
struct LintelBearing {
	double left;
	double right;
	LintelWallEnds wall;

	double leftSupport;
	double rightSupport;

	static constexpr double Required () { return 0.250; }
	static constexpr double Tolerance () { return 1e-8; }

	static double EffectiveSupport (double distance)
	{
		// Treat 249.9 through 250 mm as 250 mm for both the mark and the report.
		constexpr double allowance = 0.0001;
		constexpr double roundoff = 1e-12;
		return distance >= Required () - allowance - roundoff && distance < Required ()
			? Required () : distance;
	}

	LintelBearing (const LintelWallEnds& ends, double center, double width) :
		left (center - width / 2), right (center + width / 2), wall (ends),
		leftSupport (left - ends.start), rightSupport (ends.end - right)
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
		if (begin < left - Tolerance ())
			leftSupport = (std::min) (leftSupport, (std::max) (0.0, left - end));
		if (end > right + Tolerance ())
			rightSupport = (std::min) (rightSupport, (std::max) (0.0, begin - right));
	}

	int ShortSides () const
	{
		return int (EffectiveSupport (leftSupport) < Required ()) +
			   int (EffectiveSupport (rightSupport) < Required ());
	}
};

struct LintelOpening {
	double left, right;
	int door; // Index in the command's selection, or -1 for an unselected opening.
};

struct LintelRun {
	double thickness;
	LintelWallEnds ends;
	std::vector<LintelOpening> openings;
};

struct LintelSegment {
	int story;
	double x, y;   // Physical wall midline at the reference line's start.
	double ux, uy; // Unit vector from start to end.
	double length;
	LintelRun local;

	// Consistent order for split walls regardless of the order of selection
	// and the direction in which each part was drawn.
	bool Backwards () const
	{
		return std::fabs (ux) < 1e-8 ? uy < 0 : ux < 0;
	}

	bool ContinuesWith (const LintelSegment& next) const
	{
		constexpr double tolerance = 1e-6; // metres; do not bridge a physical gap
		if (story != next.story || !local.ends.SameMaterial (next.local.ends.material) ||
			length <= tolerance || next.length <= tolerance ||
			std::fabs (local.thickness - next.local.thickness) > tolerance ||
			std::fabs (ux * next.uy - uy * next.ux) > 1e-8)
			return false;
		if ((ux * next.ux + uy * next.uy < 0) != (Backwards () != next.Backwards ())) return false;
		// Compare actual midline endpoints, not outlines extended for corner bearings.
		const double end = Backwards () ? 0 : length;
		const double beg = next.Backwards () ? next.length : 0;
		const double dx = (x - next.x) + ux * end - next.ux * beg;
		const double dy = (y - next.y) + uy * end - next.uy * beg;
		return dx * dx + dy * dy <= tolerance * tolerance;
	}
};

inline std::vector<LintelRun> LintelRuns (const std::vector<LintelSegment>& segments)
{
	// Join only unambiguous end-to-end continuations. A transverse T-joint
	// has no effect, and overlapping alternatives must not duplicate a door.
	const size_t n = segments.size ();
	std::vector<size_t> next (n, n), previous (n, n);
	for (size_t i = 0; i < n; ++i) {
		for (size_t j = 0; j < n; ++j) {
			if (i == j || !segments[i].ContinuesWith (segments[j])) continue;
			next[i] = next[i] == n ? j : n + 1;
			previous[j] = previous[j] == n ? i : n + 1;
		}
	}
	std::vector<LintelRun> runs;
	for (size_t first = 0; first < n; ++first) {
		if (previous[first] < n && next[previous[first]] == first) continue;
		const auto& start = segments[first];
		if (next[first] >= n || previous[next[first]] != first) {
			runs.push_back (start.local); // Keep the original direction for an unsplit wall.
			continue;
		}
		LintelRun run { start.local.thickness, LintelWallEnds (0, start.local.ends.material), {} };
		double offset = 0;
		for (size_t i = first; ; i = next[i]) {
			const auto& segment = segments[i];
			const bool reverse = segment.Backwards ();
			const auto& ends = segment.local.ends;
			if (i == first) run.ends.start = reverse ? segment.length - ends.end : ends.start;
			run.ends.referenceLength = offset + segment.length;
			run.ends.end = offset + (reverse ? segment.length - ends.start : ends.end);
			for (const auto& op : segment.local.openings) {
				const double left = reverse ? segment.length - op.right : op.left;
				const double right = reverse ? segment.length - op.left : op.right;
				run.openings.push_back ({ offset + left, offset + right, op.door });
			}
			if (next[i] >= n || previous[next[i]] != i) break;
			offset += segment.length;
		}
		runs.push_back (std::move (run));
	}
	return runs;
}

struct LintelSpan {
	std::vector<int> doors;
	double width;
	int shortSides;
	double leftSupport, rightSupport;

	bool IsChain () const { return doors.size () > 2; }
};

// Each call covers one continuous wall on one story. Sort along the wall, not by click order.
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
		span.leftSupport = LintelBearing::EffectiveSupport (bearing.leftSupport);
		span.rightSupport = LintelBearing::EffectiveSupport (bearing.rightSupport);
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
