#include "LintelMark.hpp"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::printf ("Failure at line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int main ()
{
	using PC::LintelBearing;
	using PC::LintelMark;
	using PC::LintelSpans;
	using PC::LintelWallEnds;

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
	LintelWallEnds corner (1.700);
	CHECK (LintelSpans (corner, {{0.770, 1.570, 0}})[0].shortSides == 1);
	corner.IncludeOutline (1.820);
	const auto corrected = LintelSpans (corner, {{0.770, 1.570, 0}});
	CHECK (LintelMark (0.120, corrected[0].width, corrected[0].shortSides) == u8"Пм1,2-8");
	corner.IncludeCorner (false, 1.820, 1.700);
	CHECK (std::fabs (corner.end - 1.820) < 1e-8);
	CHECK (LintelSpans (corner, {{0.771, 1.571, 0}})[0].shortSides == 1);
	// Reversed wall, reference line at mid-thickness, and an L-joint owned by the other wall.
	LintelWallEnds reversed (1.700);
	reversed.IncludeCorner (true, 0, -0.120);
	CHECK (LintelSpans (reversed, {{0.130, 0.930, 0}})[0].shortSides == 0);
	CHECK (LintelSpans (reversed, {{0.129, 0.929, 0}})[0].shortSides == 1);
	LintelWallEnds middle (1.760);
	middle.IncludeCorner (false, 1.700, 1.820);
	CHECK (LintelSpans (middle, {{0.770, 1.570, 0}})[0].shortSides == 0);
	// An unrelated face, an actual free end and a nearby opening must not gain bearing.
	LintelWallEnds freeEnd (1.700);
	freeEnd.IncludeCorner (false, 1.701, 1.821);
	CHECK (LintelSpans (freeEnd, {{0.770, 1.570, 0}})[0].shortSides == 1);
	CHECK (LintelSpans (corner, {{0.770, 1.570, 0}, {1.690, 1.810, -1}})[0].shortSides == 1);
	LintelWallEnds pairEnd (2.280);
	pairEnd.IncludeOutline (2.400);
	CHECK (LintelSpans (pairEnd, {{0.25, 1.05, 0}, {1.35, 2.15, 1}})[0].shortSides == 0);

	// Input is in reverse selection order. The 300 mm pier is inside the 1900 mm span.
	auto spans = LintelSpans (3.0, {{1.6, 2.4, 0}, {0.5, 1.3, 1}});
	CHECK (spans.size () == 1 && spans[0].doors.size () == 2);
	CHECK (spans[0].doors[0] == 1 && spans[0].doors[1] == 0);
	CHECK (LintelMark (0.1, spans[0].width, spans[0].shortSides) == u8"Пм1-19");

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
