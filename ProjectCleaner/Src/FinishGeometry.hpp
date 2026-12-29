#pragma once
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace PC { namespace Finish {
constexpr double Eps = 1.e-7;
struct Point { double x, y; };
inline Point operator- (Point a, Point b) { return { a.x-b.x, a.y-b.y }; }
inline double Dot (Point a, Point b) { return a.x*b.x+a.y*b.y; }
inline double Cross (Point a, Point b) { return a.x*b.y-a.y*b.x; }
inline double Length (Point a) { return std::hypot (a.x, a.y); }
using Ring = std::vector<Point>;
using Polygon = std::vector<Ring>;
enum class CutKind { Opening, Window, Door };
struct Rect {
	double x1, x2, z1, z2;
	CutKind kind = CutKind::Opening;
};
struct Face {
	Point a, b, inside; // endpoints in the positive wall direction, and a point inside the wall
	double bottom, top;
	std::vector<Rect> cuts; // distance from a, elevations relative to storey
	bool incomplete = false;
};
struct Band {
	double height = 0, heightLoss = 0;
	double doors = 0, windows = 0, openings = 0, reveals = 0;

	void Deduct (CutKind kind, double area)
	{
		switch (kind) {
			case CutKind::Door: doors += area; break;
			case CutKind::Window: windows += area; break;
			case CutKind::Opening: openings += area; break;
		}
	}

	double Net (double perimeter) const
	{
		return perimeter*height - heightLoss - doors - windows - openings + reveals;
	}
};
struct Areas {
	double ceiling = 0, upper = 0, lower = 0, missing = 0, shortWall = 0;
	double inferred = 0, shared = 0;
	double perimeter = 0;
	Band upperBand, lowerBand;
	bool incomplete = false, overlap = false, matched = false;

	double UsedLength () const { return std::max (0.,perimeter-shared-missing); }
};
struct Strip {
	double lo, hi, base, top;
	std::vector<Rect> holes;
};

inline double SignedArea (const Ring& r)
{
	double twice = 0;
	for (size_t i = 2; i < r.size (); ++i) twice += Cross (r[i-1]-r[0], r[i]-r[0]);
	return twice * .5;
}

struct Border {
	Point a, b;
	int roomSide;
};

struct Outline {
	Polygon rings;
	std::vector<Border> borders;
	double xmin = 0, xmax = 0, ymin = 0, ymax = 0;
	bool curved = false;

	// Archicad numbers the vertices of all rings consecutively, starting at 1.
	// Never use the chord of an arc as a shared straight border.
	bool Prepare (const std::vector<size_t>& arcs = {})
	{
		if (rings.empty () || rings.front ().empty ()) return false;
		borders.clear ();
		curved = !arcs.empty ();
		xmin = xmax = rings.front ().front ().x;
		ymin = ymax = rings.front ().front ().y;
		size_t vertex = 1;
		for (size_t k = 0; k < rings.size (); ++k) {
			const auto& r = rings[k];
			const double area = SignedArea (r);
			if (!std::isfinite (area) || std::abs (area) < Eps) return false;
			const int side = (area > 0 ? 1 : -1)*(k == 0 ? 1 : -1);
			for (size_t i = 0; i < r.size (); ++i, ++vertex) {
				const Point a = r[i], b = r[(i+1)%r.size ()];
				xmin = std::min (xmin,a.x); xmax = std::max (xmax,a.x);
				ymin = std::min (ymin,a.y); ymax = std::max (ymax,a.y);
				if (Length (b-a) > Eps && std::find (arcs.begin (),arcs.end (),vertex) == arcs.end ())
					borders.push_back ({a,b,side});
			}
		}
		return true;
	}

	bool CloseTo (const Outline& other, double tolerance) const
	{
		const double pad = tolerance + Eps;
		return !(xmax+pad < other.xmin || other.xmax+pad < xmin || ymax+pad < other.ymin || other.ymax+pad < ymin);
	}
};

struct Perimeter {
	bool enabled = true;
	std::vector<Border> neighbours;
};

inline void Unique (std::vector<double>& values)
{
	std::sort (values.begin (), values.end ());
	values.erase (std::unique (values.begin (), values.end (), [] (double x, double y) {
		return std::abs (x-y) < Eps;
	}), values.end ());
}

// Intersect a zone edge with the facing sides of straight walls. Split at every
// wall and aperture boundary so an overlapping projection is never billed twice.
inline void Edge (Point a, Point b, int roomSide, const std::vector<Face>& faces, double floor,
				  double height, double split, double depth, double tolerance, Areas& out, const Perimeter& mode)
{
	const double len = Length (b-a);
	if (len < Eps) return;
	out.perimeter += len;
	const Point u { (b.x-a.x)/len, (b.y-a.y)/len };
	const double pad = tolerance+Eps;
	const double xmin = std::min (a.x,b.x)-pad, xmax = std::max (a.x,b.x)+pad;
	const double ymin = std::min (a.y,b.y)-pad, ymax = std::max (a.y,b.y)+pad;
	std::vector<Strip> strips;
	std::vector<double> xs {0, len}, zs {0, height, split};
	std::vector<std::pair<double,double>> shared;
	// Compare only the overlapping part, even if a neighbour extends past this edge.
	auto overlap = [&] (Point from, Point to, double& lo, double& hi) {
		if ((from.x < xmin && to.x < xmin) || (from.x > xmax && to.x > xmax) ||
			(from.y < ymin && to.y < ymin) || (from.y > ymax && to.y > ymax)) return false;
		const double x = Dot (from-a,u), y = Dot (to-a,u);
		lo = std::max (0.,std::min (x,y)); hi = std::min (len,std::max (x,y));
		if (hi-lo < Eps) return false;
		const double slope = Cross (u,to-from)/(y-x);
		if (std::abs (slope) > .005) return false;
		const double off = Cross (u,from-a);
		return std::max (std::abs (off+slope*(lo-x)),std::abs (off+slope*(hi-x))) <= pad;
	};
	if (mode.enabled) for (const auto& other : mode.neighbours) {
		// Adjacent interiors must be on opposite sides, regardless of polygon winding.
		if (roomSide*other.roomSide*Dot (u,other.b-other.a) >= 0) continue;
		double lo, hi;
		if (!overlap (other.a,other.b,lo,hi)) continue;
		shared.emplace_back (lo,hi);
		xs.push_back (lo); xs.push_back (hi);
	}
	for (const auto& face : faces) {
		double lo, hi;
		if (face.top <= floor+Eps || face.bottom >= floor+height-Eps || !overlap (face.a,face.b,lo,hi) ||
			roomSide*Cross (u, face.inside-a) >= -Eps) continue;
		const double x = Dot (face.a-a, u), y = Dot (face.b-a, u);
		const double base = std::max (0., face.bottom-floor), top = std::min (height, face.top-floor);
		Strip strip { lo, hi, base, top, {} };
		xs.push_back (lo); xs.push_back (hi);
		zs.push_back (base); zs.push_back (top);
		out.incomplete |= face.incomplete;
		const double scale = (y-x)/Length (face.b-face.a);
		for (const auto& c : face.cuts) {
			double left = x+scale*c.x1, right = x+scale*c.x2;
			if (left > right) std::swap (left, right);
			const double low = std::max (base, c.z1-floor), high = std::min (top, c.z2-floor);
			if (high-low < Eps || right <= lo+Eps || left >= hi-Eps) continue;
			for (const auto& other : strip.holes) {
				if (std::min (right,other.x2) > std::max (left,other.x1)+Eps &&
					std::min (high,other.z2) > std::max (low,other.z1)+Eps && depth > 0) out.incomplete = true;
			}
			xs.push_back (std::max (left,lo)); xs.push_back (std::min (right,hi));
			zs.push_back (low); zs.push_back (high);
			strip.holes.push_back ({left,right,c.z1-floor,c.z2-floor,c.kind});
		}
		strips.push_back (std::move (strip));
	}
	Unique (xs); Unique (zs);
	for (size_t i = 1; i < xs.size (); ++i) {
		const double x = (xs[i-1]+xs[i])*.5, width = xs[i]-xs[i-1];
		bool found = false, partial = false;
		double upperLoss = 0, lowerLoss = 0;
		for (size_t j = 1; j < zs.size (); ++j) {
			const double z = (zs[j-1]+zs[j])*.5, dz = zs[j]-zs[j-1];
			int walls = 0;
			bool hole = false, left = false, right = false, head = false;
			CutKind kind = CutKind::Opening;
			for (const auto& s : strips) {
				if (x < s.lo || x > s.hi || z < s.base || z > s.top) continue;
				++walls;
				for (const auto& h : s.holes) {
					if (x < h.x1 || x > h.x2 || z < h.z1 || z > h.z2) continue;
					hole = true;
					// Charge an overlapping cell once. A door takes precedence
					// over a window and both take precedence over a generic cut.
					kind = std::max (kind,h.kind);
					left |= std::abs (xs[i-1]-h.x1) < Eps;
					right |= std::abs (xs[i]-h.x2) < Eps;
					head |= std::abs (zs[j]-h.z2) < Eps;
				}
			}
			if (!walls) {
				partial = true;
				(z < split ? lowerLoss : upperLoss) += width*dz;
				continue;
			}
			found = out.matched = true;
			if (walls > 1) out.overlap = true;
			auto& band = z < split ? out.lowerBand : out.upperBand;
			auto& net = z < split ? out.lower : out.upper;
			if (!hole) net += width*dz;
			else {
				band.Deduct (kind,width*dz);
				if (depth > 0) {
					const double sides = depth*dz*(int (left)+int (right));
					band.reveals += sides;
					net += sides;
					if (head) {
						const bool below = zs[j] <= split+Eps;
						(below ? out.lowerBand : out.upperBand).reveals += width*depth;
						(below ? out.lower : out.upper) += width*depth;
					}
				}
			}
		}
		// A real wall takes precedence, including its openings and limited height.
		if (found) {
			if (partial) out.shortWall += width;
			out.lowerBand.heightLoss += lowerLoss;
			out.upperBand.heightLoss += upperLoss;
		} else if (!mode.enabled) out.missing += width;
		else if (std::any_of (shared.begin (),shared.end (),[x] (const std::pair<double,double>& s) {
			return s.first <= x && x <= s.second;
		})) out.shared += width;
		else {
			out.inferred += width;
			out.lower += width*split;
			out.upper += width*(height-split);
		}
	}
}

inline bool Calculate (const Polygon& rings, const std::vector<Face>& faces, double floor,
					   double height, double split, double depth, double tolerance, Areas& out,
					   const Perimeter& mode = {})
{
	out = {};
	if (rings.empty () || !std::isfinite (floor+height+split+depth+tolerance) || height <= Eps ||
		split < 0 || split > height+Eps || depth < 0 || tolerance < 0) return false;
	out.lowerBand.height = std::min (height,split);
	out.upperBand.height = height-out.lowerBand.height;
	for (size_t k = 0; k < rings.size (); ++k) {
		const auto& r = rings[k];
		const double area = SignedArea (r);
		if (!std::isfinite (area) || std::abs (area) < Eps) return false;
		out.ceiling += (k == 0 ? 1 : -1)*std::abs (area);
		const int side = (area > 0 ? 1 : -1)*(k == 0 ? 1 : -1);
		for (size_t i = 0; i < r.size (); ++i)
			Edge (r[i], r[(i+1)%r.size ()], side, faces, floor, height, std::min (height, split), depth, tolerance, out, mode);
	}
	return out.ceiling > Eps && std::isfinite (out.ceiling + out.upper + out.lower);
}
} }
