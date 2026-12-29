#pragma once
#include "FinishGeometry.hpp"
#include <cwchar>
#include <string>

namespace PC { namespace Finish {

enum class Part { Walls, Base, All };

// Keep the final value from the geometry pass. Intermediate numbers are
// rounded only for display and never used to update the zone.
struct Calculation {
	Band band;
	double net = 0;
	bool upperIncluded = false, lowerIncluded = false;
};

inline Calculation Explain (const Areas& a, Part part, bool plain)
{
	Calculation c;
	c.upperIncluded = part != Part::Base && !plain && a.upperBand.height > 0;
	c.lowerIncluded = part != Part::Walls && a.lowerBand.height > 0;
	if (c.upperIncluded) {
		c.band = a.upperBand;
		c.net = a.upper;
	}
	if (c.lowerIncluded) {
		const auto& b = a.lowerBand;
		c.band.height += b.height;
		c.band.heightLoss += b.heightLoss;
		c.band.doors += b.doors;
		c.band.windows += b.windows;
		c.band.openings += b.openings;
		c.band.reveals += b.reveals;
		c.net += a.lower;
	}
	return c;
}

inline std::wstring Operand (double x)
{
	wchar_t buf[64] = {};
	std::swprintf (buf,64,L"%.4f",x);
	std::wstring s = buf;
	std::replace (s.begin (),s.end (),L'.',L',');
	while (s.size () > 2 && s.back () == L'0' && s[s.size ()-3] != L',') s.pop_back ();
	return s;
}

inline std::wstring Formula (const Areas& a, const Calculation& c, const std::wstring& result)
{
	const auto& b = c.band;
	bool approx = false;
	auto shown = [&] (double v) {
		if (std::abs (v-std::round (v*10000.)/10000.) > 1.e-9) approx = true;
		return Operand (v);
	};
	std::wstring p = shown (a.perimeter), h;
	if (a.shared+a.missing > Eps) p = L"(" + p + L" − " + shown (a.shared+a.missing) + L")";
	if (c.upperIncluded && !c.lowerIncluded && a.lowerBand.height > 0)
		h = L"(" + shown (b.height+a.lowerBand.height) + L" − " + shown (a.lowerBand.height) + L")";
	else h = shown (b.height);
	std::wstring s = p + L" × " + h;
	for (const double v : {b.heightLoss,b.doors,b.windows,b.openings})
		if (v > Eps) s += L" − " + shown (v);
	if (b.reveals > Eps) s += L" + " + shown (b.reveals);
	if (std::abs (c.net-std::round (c.net*100.)/100.) > 1.e-9) approx = true;
	return s + (approx ? L" ≈ " : L" = ") + result + L" м²";
}

} }
