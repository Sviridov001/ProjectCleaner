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

	// 280 + (800 + 350 + 800) + 250 mm. Both reference lines are on the
	// inside faces. The right return stops at the near side of the host.
	const std::vector<PC::LintelOpening> pairDoors {{0.180, 0.980, 0}, {1.330, 2.130, 1}};
	LintelWallEnds inside (2.280, 7);
	inside.IncludeJoint (7, LintelContact::Crossing, -0.100, 0, -1, 1, 0.050);
	CHECK (LintelSpans (inside, pairDoors)[0].shortSides == 1);
	auto through = inside;
	through.IncludeJoint (7, LintelContact::Flush, 2.230, 2.330, -1, 1, 0.050);
	CHECK (std::fabs (through.end - 2.330) < 1e-8);
	for (const auto kind : { LintelContact::Crossing, LintelContact::Flush }) {
		auto joined = inside;
		const auto atEnd = joined.ResolveContact (kind, 2.280, 0);
		CHECK (atEnd == LintelContact::End);
		joined.IncludeJoint (7, atEnd, 2.280, 2.380, -1, -0.050, 0.050);
		const auto pair = LintelSpans (joined, pairDoors);
		CHECK (pair.size () == 1 && pair[0].doors.size () == 2);
		CHECK (std::fabs (pair[0].leftSupport - 0.280) < 1e-8);
		CHECK (std::fabs (pair[0].rightSupport - 0.250) < 1e-8);
		CHECK (LintelMark (0.100, pair[0].width, pair[0].shortSides) == u8"Пм1-19,5");
		auto nearOpening = pairDoors;
		nearOpening.push_back ({0.001, 0.020, -1});
		const auto blocked = LintelSpans (joined, nearOpening);
		CHECK (blocked[0].shortSides == 1 && std::fabs (blocked[0].leftSupport - 0.160) < 1e-8);

		LintelWallEnds reversePair (2.280, 7);
		reversePair.IncludeJoint (7, kind, 2.380, 2.280, 1, -1, 0.050);
		reversePair.IncludeJoint (7, reversePair.ResolveContact (kind, 0, 0), 0, -0.100, 0.050, 1, 0.050);
		CHECK (LintelSpans (reversePair, {{0.150, 0.950, 1}, {1.300, 2.100, 0}})[0].shortSides == 0);
		CHECK (inside.ResolveContact (kind, 2.280, 0.001) == kind);
		CHECK (inside.ResolveContact (kind, 2.279, 0) == kind);

		auto outline = inside;
		outline.ObserveOutline (2.380);
		outline.IncludeJoint (8, atEnd, 2.280, 2.380, -1, -0.050, 0.050);
		outline.IncludeJoint (7, kind, 2.281, 2.381, -1, -0.050, 0.050);
		outline.IncludeJoint (7, kind, 2.280, 2.380, -1, -0.051, 0.050);
		CHECK (outline.end == 2.280);
		outline.IncludeJoint (7, kind, 2.280, 2.379, -1, -0.050, 0.050);
		CHECK (LintelSpans (outline, pairDoors)[0].shortSides == 1);
		outline.IncludeJoint (7, kind, 2.280, 2.400, -1, -0.050, 0.050);
		CHECK (outline.end == 2.380 && LintelSpans (outline, pairDoors)[0].shortSides == 0);
	}
	CHECK (LintelBearing (1.3999999, 0.700, 0.900).ShortSides () == 0);
	CHECK (LintelBearing (1.3999900, 0.700, 0.900).ShortSides () == 0);
	CHECK (LintelBearing (1.3999000, 0.700, 0.900).ShortSides () == 0);
	CHECK (LintelBearing (1.3998990, 0.700, 0.900).ShortSides () == 1);
	// Reported shared span: 280 / 249.999 mm must read 280 / 250 mm.
	const auto rounded = LintelSpans (2.479999, {{0.280, 1.080, 0}, {1.430, 2.230, 1}});
	CHECK (rounded.size () == 1 && rounded[0].rightSupport == 0.250);
	CHECK (std::fabs (rounded[0].leftSupport - 0.280) < 1e-8);
	CHECK (LintelMark (0.100, rounded[0].width, rounded[0].shortSides) == u8"Пм1-19,5");
	// The same threshold applies to neighbouring openings on both sides.
	for (const double gap : {0.249899, 0.249900, 0.249999, 0.250, 0.250100}) {
		const auto single = LintelSpans (3.0, {{0.1, 1.0 - gap, -1}, {1.0, 2.0, 0}, {2.0 + gap, 2.9, -1}});
		const double displayed = gap >= 0.2499 && gap <= 0.250 ? 0.250 : gap;
		CHECK (single.size () == 1 && single[0].shortSides == (gap < 0.2499 ? 2 : 0));
		CHECK (std::fabs (single[0].leftSupport - displayed) < 1e-10);
		CHECK (std::fabs (single[0].rightSupport - displayed) < 1e-10);
	}

	// 200 mm host, 1000 mm door, 100 mm on one side and zero to the
	// other end. A 300 mm continuation aligned on one face supports it.
	for (bool atStart : { false, true }) {
		for (bool fromBeg : { false, true }) {
			LintelWallEnds host (1.100, 7);
			const double left = atStart ? 0.0 : 0.100;
			const double joint = atStart ? 0.0 : 1.100;
			const double farEnd = atStart ? -0.800 : 1.900;
			const std::vector<PC::LintelOpening> door {{left, left + 1.0, 0}};
			CHECK (LintelSpans (host, door)[0].shortSides == 2);
			PC::LintelContinuation support;
			CHECK (support.Init (host, 7, fromBeg ? joint : farEnd, fromBeg ? farEnd : joint,
								 fromBeg ? -0.100 : 0.100, fromBeg ? 0.200 : -0.200, 0.100));
			auto extended = host;
			support.Apply (extended);
			support.Apply (extended); // Also seen during the fallback scan.
			const auto result = LintelSpans (extended, door)[0];
			CHECK (LintelMark (0.200, result.width, result.shortSides) == u8"Пм2-10.1");
			CHECK (std::fabs ((atStart ? result.leftSupport : result.rightSupport) - 0.800) < 1e-8);
			CHECK (std::fabs ((atStart ? result.rightSupport : result.leftSupport) - 0.100) < 1e-8);
			// A neighbouring opening in the continuation limits its usable length.
			support.ConsiderOpening (0.250, 0.550);
			auto limited = host;
			support.Apply (limited);
			CHECK (LintelSpans (limited, door)[0].shortSides == 1);
			support.ConsiderOpening (fromBeg ? 0.249 : 0.500, fromBeg ? 0.300 : 0.551);
			support.Apply (host);
			CHECK (LintelSpans (host, door)[0].shortSides == 2);
		}
	}
	PC::LintelContinuation continuation;
	const LintelWallEnds narrow (1.100, 7);
	CHECK (!continuation.Init (narrow, 8, 1.100, 1.900, -0.100, 0.200, 0.100));
	CHECK (!continuation.Init (narrow, 7, 1.101, 1.901, -0.100, 0.200, 0.100));
	CHECK (!continuation.Init (narrow, 7, 1.100, 1.900, -0.099, 0.201, 0.100));
	CHECK (!continuation.Init (narrow, 7, 1.100, 1.900, -0.050, 0.050, 0.100));
	CHECK (!continuation.Init (narrow, 7, 0.000, 1.100, -0.100, 0.100, 0.100));
	CHECK (continuation.Init (narrow, 7, 1.100, 1.900, -0.100, 0.100, 0.100));

	// Shared 1950 mm span. At one end 100 mm to the junction + 100 mm
	// across the return. The third wall starts on its far face.
	for (bool atStart : { false, true }) {
		for (bool fromBeg : { false, true }) {
			const double length = 2.380001;
			const double edge = atStart ? 0.100 : 0.330001;
			const std::vector<PC::LintelOpening> pair {{edge, edge + 0.800, 0},
				{edge + 1.150, edge + 1.950, 1}};
			LintelWallEnds joint (length, 7);
			const double axis = atStart ? 0.0 : length;
			const double sign = atStart ? -1.0 : 1.0;
			const double face = axis + sign * 0.100;
			auto connect = [&] (PC::LintelContinuation& part, double nearS, int mat) {
				const double farS = face + sign * 0.600;
				return part.Init (joint, mat, fromBeg ? nearS : farS, fromBeg ? farS : nearS,
								  -0.050, 0.050, 0.050);
			};
			PC::LintelContinuation part;
			CHECK (!connect (part, face, 7)); // No bearing through an empty gap.
			joint.IncludeJoint (7, atStart ? LintelContact::Start : LintelContact::End,
								axis, face, -1.0, 0.050, 0.050);
			const auto before = LintelSpans (joint, pair)[0];
			CHECK (LintelMark (0.100, before.width, before.shortSides) == u8"Пм1-19,5.1");
			CHECK (std::fabs ((atStart ? before.leftSupport : before.rightSupport) - 0.200) < 1e-8);
			CHECK (!connect (part, face, 8));
			CHECK (!connect (part, face + sign * 0.001, 7));
			CHECK (connect (part, face, 7));
			auto extended = joint;
			part.Apply (extended);
			part.Apply (extended);
			const auto after = LintelSpans (extended, pair)[0];
			CHECK (LintelMark (0.100, after.width, after.shortSides) == u8"Пм1-19,5");
			CHECK (std::fabs ((atStart ? after.leftSupport : after.rightSupport) - 0.800) < 1e-8);
			CHECK (std::fabs ((atStart ? after.rightSupport : after.leftSupport) - 0.330001) < 1e-8);
			for (double distance : {0.049, 0.050}) {
				auto blocked = joint;
				auto interrupted = part;
				interrupted.ConsiderOpening (fromBeg ? distance : 0.200, fromBeg ? 0.400 : 0.600 - distance);
				interrupted.Apply (blocked);
				CHECK (LintelSpans (blocked, pair)[0].shortSides == (distance < 0.050 ? 1 : 0));
			}
			// Reference lines ending inside the return must give the same total length.
			for (double nearS : {axis, (face + axis) * 0.5}) {
				auto overlapping = joint;
				CHECK (connect (part, nearS, 7));
				part.Apply (overlapping);
				CHECK (std::fabs (overlapping.start - extended.start) < 1e-8);
				CHECK (std::fabs (overlapping.end - extended.end) < 1e-8);
			}
		}
	}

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
