#include "LintelMark.hpp"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::printf ("Failure at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int main ()
{
	using PC::LintelBearing;
	using PC::LintelMark;
	using PC::LintelSpans;
	using PC::LintelWallEnds;
	using PC::LintelContact;

	// 250 mm on both sides, then 249 mm on one or both sides.
	CHECK (LintelBearing (1.400, 0.700, 0.900).ShortSides () == 0);
	CHECK (LintelBearing (1.399, 0.699, 0.900).ShortSides () == 1);
	CHECK (LintelBearing (1.399, 0.700, 0.900).ShortSides () == 1);
	CHECK (LintelBearing (1.398, 0.699, 0.900).ShortSides () == 2);
	CHECK (!LintelBearing (1.4, 0.2, 0.9).IsValid ());

	// Door spans [1, 2] m. Multiple interruptions on one side count only once.
	LintelBearing span (3.0, 1.5, 1.0);
	span.ConsiderOpening (0.25, 0.75);
	span.ConsiderOpening (2.25, 2.75);
	CHECK (span.ShortSides () == 0);
	span.ConsiderOpening (0.25, 0.751);
	span.ConsiderOpening (0.8, 1.0);
	CHECK (span.ShortSides () == 1);
	span.ConsiderOpening (2.249, 2.75);
	CHECK (span.ShortSides () == 2);

	CHECK (LintelMark (0.1, 0.9, 0) == u8"Пм1-9");
	CHECK (LintelMark (0.12, 0.95, 1) == u8"Пм1,2-9,5.1");
	CHECK (LintelMark (0.2, 1.0, 2) == u8"Пм2-10.2");
	CHECK (LintelMark (0.125, 0.905, 0) == u8"Пм1,25-9,05");

	// Reported corner: 770 + 800 + 130 to the inner face, then 120 to the outer face.
	LintelWallEnds corner (1.700, 7);
	CHECK (LintelSpans (corner, {{0.770, 1.570, 0}})[0].shortSides == 1);
	corner.IncludeJoint (7, LintelContact::End, 1.700, 1.820, 0.060, 2, 0.060);
	const auto corrected = LintelSpans (corner, {{0.770, 1.570, 0}});
	CHECK (LintelMark (0.120, corrected[0].width, corrected[0].shortSides) == u8"Пм1,2-8");
	corner.IncludeJoint (7, LintelContact::End, 1.820, 1.700, 2, 0.060, 0.060);
	CHECK (std::fabs (corner.end - 1.820) < 1e-8);
	CHECK (LintelSpans (corner, {{0.771, 1.571, 0}})[0].shortSides == 1);
	// Reversed wall, reference line at mid-thickness, and an L-joint owned by the other wall.
	LintelWallEnds reversed (1.700, 7);
	reversed.IncludeJoint (7, LintelContact::Start, 0, -0.120, 0, 2, 0.060);
	CHECK (LintelSpans (reversed, {{0.130, 0.930, 0}})[0].shortSides == 0);
	CHECK (LintelSpans (reversed, {{0.129, 0.929, 0}})[0].shortSides == 1);
	LintelWallEnds middle (1.760, 7);
	middle.IncludeJoint (7, LintelContact::End, 1.700, 1.820, 0, 2, 0.060);
	CHECK (LintelSpans (middle, {{0.770, 1.570, 0}})[0].shortSides == 0);
	// An unrelated face, an actual free end and a nearby opening must not gain bearing.
	LintelWallEnds freeEnd (1.700, 7);
	freeEnd.IncludeJoint (7, LintelContact::End, 1.701, 1.821, 0, 2, 0.060);
	CHECK (LintelSpans (freeEnd, {{0.770, 1.570, 0}})[0].shortSides == 1);
	CHECK (LintelSpans (corner, {{0.770, 1.570, 0}, {1.690, 1.810, -1}})[0].shortSides == 1);
	LintelWallEnds pairEnd (2.280, 7);
	pairEnd.IncludeJoint (7, LintelContact::End, 2.280, 2.400, 0, 2, 0.060);
	CHECK (LintelSpans (pairEnd, {{0.25, 1.05, 0}, {1.35, 2.15, 1}})[0].shortSides == 0);

	// Reported 1400 mm opening. One L corner and one transverse wall continuing
	// past the host: 100 mm clear + 200 mm to the outside face on each side.
	LintelWallEnds transverse (1.600, 7);
	transverse.IncludeJoint (7, LintelContact::End, 1.600, 1.800, -0.100, 2, 0.100);
	const auto beforeJoint = LintelSpans (transverse, {{0.100, 1.500, 0}});
	CHECK (LintelMark (0.200, beforeJoint[0].width, beforeJoint[0].shortSides) == u8"Пм2-14.1");
	// A mismatched or unknown material, an internal T, and a side contact are not bearings.
	transverse.IncludeJoint (8, LintelContact::Crossing, -0.200, 0, -2, 0.200, 0.100);
	transverse.IncludeJoint (0, LintelContact::Start, -0.200, 0, -2, 0.200, 0.100);
	transverse.IncludeJoint (7, LintelContact::Crossing, 0.400, 0.600, -2, 0.200, 0.100);
	transverse.IncludeJoint (7, LintelContact::Crossing, -0.200, 0, -2, -0.100, 0.100);
	CHECK (transverse.start == 0 && LintelBearing (transverse, 0.8, 1.4).ShortSides () == 1);
	LintelWallEnds different (1.600, 7);
	different.IncludeJoint (8, LintelContact::End, 1.600, 1.800, -0.100, 2, 0.100);
	different.IncludeJoint (8, LintelContact::Flush, -0.200, 0, -2, 0.200, 0.100);
	different.IncludeJoint (7, LintelContact::Flush, -0.201, -0.001, -2, 0.200, 0.100);
	CHECK (LintelBearing (different, 0.8, 1.4).ShortSides () == 2);
	for (const auto kind : { LintelContact::Crossing, LintelContact::Flush }) {
		auto both = transverse;
		both.IncludeJoint (7, kind, 0, -0.200, 0.200, -2, 0.100);
		auto joint = LintelSpans (both, {{0.100, 1.500, 0}});
		CHECK (LintelMark (0.200, joint[0].width, joint[0].shortSides) == u8"Пм2-14");
		// No double counting at stacked joints. A real neighbouring opening still interrupts bearing.
		both.IncludeJoint (7, kind, -0.400, -0.200, 0.200, -2, 0.100);
		CHECK (std::fabs (both.start + 0.200) < 1e-8);
		CHECK (LintelSpans (both, {{0.100, 1.500, 0}, {1.540, 1.580, -1}})[0].shortSides == 1);
	}
	LintelWallEnds opposite (1.600, 7);
	opposite.IncludeJoint (7, LintelContact::Start, -0.200, 0, -2, 0.100, 0.100);
	opposite.IncludeJoint (7, LintelContact::Flush, 1.600, 1.800, -0.099, 2, 0.100);
	CHECK (LintelBearing (opposite, 0.8, 1.4).ShortSides () == 1);
	opposite.IncludeJoint (7, LintelContact::Crossing, 1.749, 1.600, -0.100, 2, 0.100);
	CHECK (LintelBearing (opposite, 0.8, 1.4).ShortSides () == 1);
	opposite.IncludeJoint (7, LintelContact::Crossing, 1.750, 1.600, -0.100, 2, 0.100);
	CHECK (LintelBearing (opposite, 0.8, 1.4).ShortSides () == 0);

	// Input is in reverse selection order. The 300 mm pier is inside the 1900 mm span.
	auto spans = LintelSpans (3.0, {{1.6, 2.4, 0}, {0.5, 1.3, 1}});
	CHECK (spans.size () == 1 && spans[0].doors.size () == 2);
	CHECK (spans[0].doors[0] == 1 && spans[0].doors[1] == 0);
	CHECK (LintelMark (0.1, spans[0].width, spans[0].shortSides) == u8"Пм1-19");

	// Reported vertical wall: 730 + 800 + (120 + 120 + 60) + 800 + 850 mm.
	// Reversing the wall swaps the end margins, not the shared span.
	for (double margin : { 0.730, 0.850 }) {
		spans = LintelSpans (3.480, {{margin + 1.100, margin + 1.900, 0}, {margin, margin + 0.800, 1}});
		CHECK (spans.size () == 1 && spans[0].doors == std::vector<int> ({1, 0}));
		CHECK (LintelMark (0.120, spans[0].width, spans[0].shortSides) == u8"Пм1,2-19");
	}
	// With the same dimensions split into two independent hosts, the local end
	// distances at the joint are 120 and 180 mm.
	const auto lower = LintelSpans (1.650, {{0.730, 1.530, 0}});
	const auto upper = LintelSpans (1.830, {{0.180, 0.980, 0}});
	CHECK (LintelMark (0.120, lower[0].width, lower[0].shortSides) == u8"Пм1,2-8.1");
	CHECK (LintelMark (0.120, upper[0].width, upper[0].shortSides) == u8"Пм1,2-8.1");

	// Same geometry on touching 120 mm segments, in arbitrary draw/selection order.
	using PC::LintelSegment;
	using PC::LintelRuns;
	const LintelSegment bottom { 2, 5, 10, 0, 1, 1.650,
		{ 0.120, LintelWallEnds (1.650, 7), {{0.730, 1.530, 0}} } };
	const LintelSegment top { 2, 5, 11.650, 0, 1, 1.830,
		{ 0.120, LintelWallEnds (1.830, 7), {{0.180, 0.980, 1}} } };
	auto flip = [] (LintelSegment s) {
		s.x += s.length * s.ux;
		s.y += s.length * s.uy;
		s.ux = -s.ux;
		s.uy = -s.uy;
		for (auto& op : s.local.openings)
			op = { s.length - op.right, s.length - op.left, op.door };
		return s;
	};
	for (const auto& a : { bottom, flip (bottom) }) {
		for (const auto& b : { top, flip (top) }) {
			for (bool swapped : { false, true }) {
				const auto runs = swapped ? LintelRuns ({ b, a }) : LintelRuns ({ a, b });
				CHECK (runs.size () == 1);
				spans = LintelSpans (runs[0].ends, runs[0].openings);
				CHECK (spans.size () == 1 && spans[0].doors == std::vector<int> ({0, 1}));
				CHECK (LintelMark (runs[0].thickness, spans[0].width, spans[0].shortSides) == u8"Пм1,2-19");
			}
		}
	}
	for (const double angle : { 0.0, -0.7853981633974483, 1.230 }) {
		auto a = bottom, b = top;
		a.ux = b.ux = std::cos (angle);
		a.uy = b.uy = std::sin (angle);
		b.x = a.x + a.length * a.ux;
		b.y = a.y + a.length * a.uy;
		const auto rotated = LintelRuns ({ flip (b), a });
		CHECK (rotated.size () == 1);
		spans = LintelSpans (rotated[0].ends, rotated[0].openings);
		CHECK (spans.size () == 1 && LintelMark (0.120, spans[0].width, spans[0].shortSides) == u8"Пм1,2-19");
	}
	auto separate = top;
	separate.local.ends.material = 8;
	CHECK (LintelRuns ({ bottom, separate }).size () == 2);
	separate.local.ends.material = 0;
	CHECK (LintelRuns ({ bottom, separate }).size () == 2);
	separate = top;
	separate.y += 0.001;
	CHECK (LintelRuns ({ bottom, separate }).size () == 2);
	separate = top;
	separate.x += 0.001;
	CHECK (LintelRuns ({ bottom, separate }).size () == 2);
	separate = top;
	separate.story = 3;
	CHECK (LintelRuns ({ bottom, separate }).size () == 2);
	separate = top;
	separate.local.thickness = 0.100;
	CHECK (LintelRuns ({ bottom, separate }).size () == 2);
	separate = top;
	separate.ux = -1;
	separate.uy = 0;
	CHECK (LintelRuns ({ bottom, separate }).size () == 2);
	CHECK (LintelRuns ({ bottom, separate, top }).size () == 2);
	CHECK (LintelRuns ({ bottom, top, top }).size () == 3);

	// An unselected opening in the pier still interrupts the pair.
	auto obstructed = top;
	obstructed.local.openings.push_back ({0.020, 0.100, -1});
	auto runs = LintelRuns ({ bottom, obstructed });
	spans = LintelSpans (runs[0].ends, runs[0].openings);
	CHECK (spans.size () == 2 && spans[0].shortSides == 1 && spans[1].shortSides == 1);
	// Exactly 500 mm between openings; the internal seam is not a wall end.
	auto distant = top;
	distant.local.openings[0] = {0.380, 1.180, 1};
	runs = LintelRuns ({ bottom, distant });
	spans = LintelSpans (runs[0].ends, runs[0].openings);
	CHECK (spans.size () == 2 && spans[0].shortSides == 0 && spans[1].shortSides == 0);

	// Three doors on adjoining walls must never produce a partial pair.
	auto middlePart = top;
	middlePart.length = 1.1;
	middlePart.local.ends = LintelWallEnds (1.1, 7);
	auto finalPart = top;
	finalPart.y += 1.1;
	finalPart.local.openings[0].door = 2;
	runs = LintelRuns ({ flip (middlePart), bottom, finalPart });
	CHECK (runs.size () == 1);
	spans = LintelSpans (runs[0].ends, runs[0].openings);
	CHECK (spans.size () == 1 && spans[0].IsChain () && spans[0].doors.size () == 3);

	spans = LintelSpans (3.0, {{0.5, 1.3, 0}, {1.799, 2.6, 1}});
	CHECK (spans.size () == 1 && spans[0].doors.size () == 2);
	spans = LintelSpans (3.0, {{0.5, 1.3, 0}, {1.8, 2.6, 1}});
	CHECK (spans.size () == 2 && spans[0].shortSides == 0 && spans[1].shortSides == 0);

	// Ignore the internal pier. Only outside openings and wall ends affect the suffix.
	spans = LintelSpans (2.4, {{0.25, 1.05, 0}, {1.15, 2.15, 1}});
	CHECK (spans.size () == 1 && spans[0].shortSides == 0);
	spans = LintelSpans (2.399, {{0.25, 1.05, 0}, {1.15, 2.15, 1}});
	CHECK (spans.size () == 1 && spans[0].shortSides == 1);
	spans = LintelSpans (3.0, {{0.1, 0.9, 0}, {1.1, 2.0, 1}, {2.2, 2.8, -1}});
	CHECK (spans.size () == 1 && spans[0].shortSides == 2);
	spans = LintelSpans (3.0, {{0.5, 1.3, 0}, {1.4, 1.5, -1}, {1.6, 2.4, 1}});
	CHECK (spans.size () == 2 && spans[0].shortSides == 1 && spans[1].shortSides == 1);

	// Long runs must not leave a pair or singleton behind.
	spans = LintelSpans (6.0, {{2.5, 3.3, 2}, {0.5, 1.3, 0}, {1.5, 2.3, 1}, {4.0, 4.8, 3}});
	CHECK (spans.size () == 2 && spans[0].IsChain () && spans[0].doors.size () == 3);
	CHECK (spans[1].doors.size () == 1 && spans[1].doors[0] == 3);
	spans = LintelSpans (5.0, {{0.5, 1.3, 0}, {1.5, 2.3, 1}, {2.5, 3.3, 2}, {3.5, 4.3, 3}});
	CHECK (spans.size () == 1 && spans[0].IsChain () && spans[0].doors.size () == 4);
	return 0;
}
