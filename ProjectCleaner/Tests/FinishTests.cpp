#include "FinishBreakdown.hpp"
#include "FinishCatalog.hpp"
#include <iostream>
#include <cstdlib>

using namespace PC::Finish;
#define CHECK(b) do { if (!(b)) { std::cerr << "Failed on line " << __LINE__ << ": " #b << '\n'; std::exit (1); } } while (false)
bool Near (double a, double b) { return std::abs (a-b) < 1.e-6; }

int main ()
{
	Polygon p { {{0,0},{6,0},{6,4},{0,4},{0,0}} };
	std::vector<Face> walls {
		{{6,0},{0,0},{3,-.1},-.2,3.2,{{.5,1.4,0,2.1,CutKind::Door},{3.,4.5,.9,2.4,CutKind::Window}}},
		{{6,0},{6,4},{6.1,2},0,3,{}},
		{{0,4},{6,4},{3,4.2},0,3,{}},
		{{0,0},{0,4},{-.1,2},0,3,{}}
	};
	Areas a;
	const Perimeter wallsOnly { false, {} };
	auto calc = [&] (double split, double depth = 0.) { return Calculate (p,walls,0,2.8,split,depth,.005,a,wallsOnly); };
	CHECK (calc (2.3));
	CHECK (Near (a.ceiling,24) && Near (a.upper,9.85) && Near (a.lower,42.01));
	auto reconciles = [&] () {
		for (auto part : {Part::Walls, Part::Base, Part::All}) for (bool plain : {false,true}) {
			const auto c = Explain (a,part,plain);
			CHECK (Near (c.band.Net (a.UsedLength ()),c.net));
		}
	};
	reconciles ();
	CHECK (Near (a.perimeter,20) && Near (a.UsedLength (),20));
	CHECK (Near (a.upperBand.windows,.15) && Near (a.upperBand.doors,0));
	CHECK (Near (a.lowerBand.windows,2.1) && Near (a.lowerBand.doors,1.89));
	CHECK (Near (Explain (a,Part::All,false).net,51.86));
	CHECK (Near (Explain (a,Part::All,true).net,42.01));
	CHECK (Formula (a,Explain (a,Part::Walls,false),L"9,85") == L"20,00 × (2,80 − 2,30) − 0,15 = 9,85 м²");
	CHECK (Formula (a,Explain (a,Part::Base,false),L"42,01") == L"20,00 × 2,30 − 1,89 − 2,10 = 42,01 м²");
	CHECK (Operand (2.0345) == L"2,0345" && Operand (2.01) == L"2,01");
	CHECK (Near (a.missing,0) && !a.overlap && !a.incomplete);
	CHECK (!calc (3.0) && !calc (-.2));
	CHECK (calc (0) && Near (a.upper,51.86) && Near (a.lower,0));
	CHECK (calc (2.3,.1) && Near (a.lower,42.01+.79) && Near (a.upper,9.85+.17));
	reconciles ();
	CHECK (Near (a.lowerBand.reveals,.79) && Near (a.upperBand.reveals,.17));
	std::reverse (p[0].begin (),p[0].end ());
	CHECK (calc (2.3) && Near (a.lower,42.01) && Near (a.upper,9.85));
	p.push_back ({{1,1},{2,1},{2,2},{1,2}});
	CHECK (calc (2.3) && Near (a.ceiling,23) && Near (a.missing,4));
	p.pop_back ();
	walls.push_back (walls.front ());
	CHECK (calc (2.3) && Near (a.lower,42.01) && a.overlap);
	walls.pop_back ();
	walls[0].cuts.push_back (walls[0].cuts.front ());
	CHECK (calc (0) && Near (a.upper,51.86));
	CHECK (calc (0,.1) && a.incomplete);
	walls[1].a.x = walls[1].b.x = 6.005;
	CHECK (calc (0) && Near (a.missing,0));
	walls[1].a.x = walls[1].b.x = 6.0051;
	CHECK (calc (0) && Near (a.missing,4));
	CHECK (Near (a.UsedLength (),16));
	reconciles ();
	walls[3].top = 2.4;
	CHECK (calc (0) && Near (a.shortWall,4));
	CHECK (Near (a.upperBand.heightLoss,1.6));
	reconciles ();
	walls.clear ();
	CHECK (calc (0) && !a.matched && Near (a.missing,20));
	walls.push_back ({{-3.,0},{3.,0},{0,-1},0,3,{{2.,4.,0,2}}});
	walls.push_back ({{3.,0},{7.,0},{3.,-1},0,3,{}});
	CHECK (calc (0) && Near (a.upper,14.8) && Near (a.missing,14));
	CHECK (Calculate (p,walls,.1,2,0,0,.005,a,wallsOnly) && Near (a.upper,10.1));
	Polygon sloped { {{0,0},{3,4},{-1,7},{-4,3}} };
	std::vector<Face> tilted { {{0,0},{3,4},{1.6,1.9},0,3,{}}, {{0,0},{3,4},{1.4,2.1},0,3,{}} };
	CHECK (Calculate (sloped,tilted,0,3,1,0,0,a,wallsOnly));
	CHECK (Near (a.upper,10) && Near (a.lower,5) && Near (a.ceiling,25) && !a.overlap);
	Polygon splitEdge { {{0,0},{2,0},{6,0},{6,4},{0,4}} };
	std::vector<Face> face { {{0,0},{6,0},{3,-1},0,3,{{1,3,0,2}}} };
	CHECK (Calculate (splitEdge,face,0,3,0,.1,0,a,wallsOnly) && Near (a.upper,14.6));

	// A manual room with no model walls defaults to its full perimeter.
	CHECK (Calculate (p,{},0,3,2,0,.005,a));
	CHECK (Near (a.ceiling,24) && Near (a.upper,20) && Near (a.lower,40) && Near (a.inferred,20));
	Outline kitchen, living;
	kitchen.rings = splitEdge;
	living.rings = {{{1,0},{1,-2},{4,-2},{4,0},{3,0}}};
	CHECK (kitchen.Prepare () && living.Prepare () && kitchen.CloseTo (living,0));
	Perimeter mode;
	mode.neighbours = living.borders;
	CHECK (Calculate (kitchen.rings,{},0,3,2,0,.005,a,mode));
	CHECK (Near (a.shared,3) && Near (a.inferred,17) && Near (a.lower,34) && Near (a.upper,17));
	reconciles ();
	CHECK (Formula (a,Explain (a,Part::All,false),L"51,00") == L"(20,00 − 3,00) × 3,00 = 51,00 м²");
	// The same edge is excluded on the other side, independent of vertex order.
	mode.neighbours = kitchen.borders;
	CHECK (Calculate (living.rings,{},0,3,0,0,0,a,mode) && Near (a.shared,3) && Near (a.upper,21));
	std::reverse (living.rings[0].begin (),living.rings[0].end ());
	CHECK (living.Prepare ());
	mode.neighbours = living.borders;
	mode.neighbours.insert (mode.neighbours.end (),living.borders.begin (),living.borders.end ());
	CHECK (Calculate (p,{},0,3,0,0,0,a,mode) && Near (a.shared,3) && Near (a.upper,51));
	// A wall covers 2 m of the 3 m common section. Keep its door cut and reveals.
	face = {{{2,0},{4,0},{3,-.1},0,3,{{.5,1.5,0,2}}}};
	CHECK (Calculate (p,face,0,3,2,.1,.005,a,mode));
	CHECK (Near (a.shared,1) && Near (a.inferred,17) && Near (a.lower,36.5) && Near (a.upper,19));
	reconciles ();
	CHECK (Near (a.lowerBand.openings,2) && Near (a.lowerBand.reveals,.5));
	face[0].top = 2.5;
	CHECK (Calculate (p,face,0,3,2,0,.005,a,mode) && Near (a.upper,18) && Near (a.shortWall,2));
	reconciles ();
	CHECK (Near (a.upperBand.heightLoss,1) && Near (a.lowerBand.heightLoss,0));
	face[0].cuts.push_back ({.5,1.5,0,2,CutKind::Window});
	face[0].cuts.push_back ({.5,1,0,2,CutKind::Door});
	CHECK (Calculate (p,face,0,3,2,0,.005,a,mode));
	CHECK (Near (a.lowerBand.doors,1) && Near (a.lowerBand.windows,1) && Near (a.lowerBand.openings,0));
	reconciles ();
	// Coincident copies on the same side, crossing lines and point contacts are not neighbours.
	mode.neighbours = kitchen.borders;
	mode.neighbours.push_back ({{6,0},{8,0},-1});
	mode.neighbours.push_back ({{2,-1},{2,1},-1});
	CHECK (Calculate (p,{},0,3,0,0,.005,a,mode) && Near (a.shared,0) && Near (a.upper,60));
	mode.neighbours = {{{-2,-.005},{3,-.005},-1},{{3,-.0051},{6,-.0051},-1}};
	CHECK (Calculate (p,{},0,3,0,0,.005,a,mode) && Near (a.shared,3));
	CHECK (Calculate (p,{},0,3,0,0,0,a,mode) && Near (a.shared,0));
	mode.neighbours = {{{0,0},{3,4},-1}};
	CHECK (Calculate (sloped,{},0,3,1,0,0,a,mode) && Near (a.shared,5) && Near (a.lower,15));
	// A zone wholly inside an opening in another zone can have zero wall finish.
	Outline outer;
	outer.rings = {p.front (),{{1,1},{2,1},{2,2},{1,2}}};
	CHECK (outer.Prepare ());
	mode.neighbours = outer.borders;
	CHECK (Calculate ({outer.rings[1]}, {},0,3,1,0,0,a,mode));
	CHECK (Near (a.shared,4) && Near (a.upper+a.lower,0) && Near (a.ceiling,1));
	Catalog c {{L"ОТ-01",L"Санузел",L"Потолок \"А\"; Б\nОкраска",L"Штукатурка",L"Плитка",2300}};
	Catalog parsed;
	CHECK (Parse (Serialize (c),parsed) && Serialize (parsed) == Serialize (c));
	CHECK (!Parse (Serialize (c) + L"\"abc",parsed) && parsed.size () == 1);
	c.push_back (c[0]);
	CHECK (!Parse (Serialize (c),parsed));
	c.pop_back (); c[0].split = 0;
	CHECK (!Valid (c[0]));
	CHECK (Caption (L"Общее", {L"1.1.10",L"1.1.2",L"1.1.1"}) == L"Общее (1.1.1, 1.1.2, 1.1.10)");
	return 0;
}
