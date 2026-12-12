#include "ProjectCleanerMasonryDims.hpp"
#include "ProjectCleanerDimCommon.hpp"
#include "ProjectCleanerCompat.hpp"
#include "DGModule.hpp"

#include <cmath>
#include <utility>

#define STR_RES_REPORT			32501
#define DLG_RES_MASONRY_OPTS	32610

// String IDs in STR# 32501
#define RS_MASONRY_TITLE		186
#define RS_MASONRY_NO_ELEMS		187

namespace {

// =============================================================================
// Settings & presets
// =============================================================================

enum MasonryPresetId : short {
	PresetMasonry      = 1,
	PresetMeasurement  = 2,
	PresetExteriorOnly = 3,
	PresetRoomsOnly    = 4,
	PresetGridsOnly    = 5,
	PresetCustom       = 6
};

enum MasonryColumnMode : short {
	ColModeExtremeHotspots = 1, // По крайним хотспотам (граням) — по умолчанию
	ColModeCenterHotspot   = 2, // По центральному хотспоту (оси)
	ColModeBoth            = 3, // Крайние + центральный хотспоты
	ColModeSkip            = 4  // Не образмеривать колонны
};

struct MasonryDimSettings {
	short	presetId             = PresetMasonry;
	short	columnMode           = ColModeExtremeHotspots;
	bool	onlySelected         = false;
	bool	doExterior           = true;
	bool	doInterior           = true;
	bool	doRooms              = true;
	bool	doGridAll            = true;
	bool	doGridOuter          = true;
	// Paper-space offsets & clearances (mm on paper, independent of drawing scale)
	UInt32	extOffsetMm          = 12;
	UInt32	intOffsetMm          = 4;
	UInt32	roomOffsetMm         = 7;
	UInt32	antiOverlapMm        = 6;
	UInt32	minWallGapMm         = 3;
	// Model-space geometry filters (physical mm)
	UInt32	minRoomSizeMm        = 1000;
	UInt32	minDimValueMm        = 20;
	bool	breakOnDoorsAndWalls = true;
	bool	skipDuplicates       = true;
	bool	extUseGridAxes       = true;
};

static void ApplyMasonryPreset (MasonryDimSettings& cfg, short presetId)
{
	cfg.presetId = presetId;
	cfg.columnMode = ColModeExtremeHotspots;
	cfg.minDimValueMm = 20;
	switch (presetId) {
		case PresetMasonry:
			cfg.doExterior           = true;
			cfg.doInterior           = true;
			cfg.doRooms              = true;
			cfg.doGridAll            = true;
			cfg.doGridOuter          = true;
			cfg.extOffsetMm          = 12;
			cfg.intOffsetMm          = 4;
			cfg.roomOffsetMm         = 7;
			cfg.antiOverlapMm        = 6;
			cfg.minWallGapMm         = 3;
			cfg.minRoomSizeMm        = 1000;
			cfg.breakOnDoorsAndWalls = true;
			cfg.skipDuplicates       = true;
			cfg.extUseGridAxes       = true;
			break;
		case PresetMeasurement:
			cfg.doExterior           = false;
			cfg.doInterior           = true;
			cfg.doRooms              = true;
			cfg.doGridAll            = false;
			cfg.doGridOuter          = false;
			cfg.extOffsetMm          = 12;
			cfg.intOffsetMm          = 3;
			cfg.roomOffsetMm         = 7;
			cfg.antiOverlapMm        = 5;
			cfg.minWallGapMm         = 3;
			cfg.minRoomSizeMm        = 800;
			cfg.breakOnDoorsAndWalls = false;
			cfg.skipDuplicates       = true;
			cfg.extUseGridAxes       = false;
			break;
		case PresetExteriorOnly:
			cfg.doExterior           = true;
			cfg.doInterior           = false;
			cfg.doRooms              = false;
			cfg.doGridAll            = true;
			cfg.doGridOuter          = true;
			cfg.extOffsetMm          = 12;
			cfg.intOffsetMm          = 4;
			cfg.roomOffsetMm         = 7;
			cfg.antiOverlapMm        = 6;
			cfg.minWallGapMm         = 3;
			cfg.minRoomSizeMm        = 1000;
			cfg.breakOnDoorsAndWalls = true;
			cfg.skipDuplicates       = true;
			cfg.extUseGridAxes       = true;
			break;
		case PresetRoomsOnly:
			cfg.doExterior           = false;
			cfg.doInterior           = false;
			cfg.doRooms              = true;
			cfg.doGridAll            = false;
			cfg.doGridOuter          = false;
			cfg.extOffsetMm          = 12;
			cfg.intOffsetMm          = 4;
			cfg.roomOffsetMm         = 7;
			cfg.antiOverlapMm        = 6;
			cfg.minWallGapMm         = 3;
			cfg.minRoomSizeMm        = 1000;
			cfg.breakOnDoorsAndWalls = true;
			cfg.skipDuplicates       = true;
			cfg.extUseGridAxes       = true;
			break;
		case PresetGridsOnly:
			cfg.doExterior           = false;
			cfg.doInterior           = false;
			cfg.doRooms              = false;
			cfg.doGridAll            = true;
			cfg.doGridOuter          = true;
			cfg.extOffsetMm          = 12;
			cfg.intOffsetMm          = 4;
			cfg.roomOffsetMm         = 7;
			cfg.antiOverlapMm        = 6;
			cfg.minWallGapMm         = 3;
			cfg.minRoomSizeMm        = 1000;
			cfg.breakOnDoorsAndWalls = true;
			cfg.skipDuplicates       = true;
			cfg.extUseGridAxes       = true;
			break;
		default:
			break;
	}
}

static MasonryDimSettings s_lastMasonrySettings;

// =============================================================================
// Geometry & data structures
// =============================================================================

struct OpeningRecord {
	API_Guid		guid;
	API_ElemTypeID	elemType; // API_DoorID, API_WindowID, API_OpeningID
	double			sL;
	double			sR;
	bool			hasHsL;
	Int32			idxL;
	API_Coord		coordL;
	bool			hasHsR;
	Int32			idxR;
	API_Coord		coordR;
};

struct MasonryWallData {
	PC_HostWallFrame		frame;
	API_Coord				corners[4]; // 0:OutBeg, 1:OutEnd, 2:InEnd, 3:InBeg
	Int32					idxOut;
	Int32					idxIn;
	bool					idxVerified;
	bool					inScope;
	bool					isExterior;
	double					extNormalSign; // +1 -> nMax face, -1 -> nMin face
	GS::Array<OpeningRecord> openings;
};

struct MasonryColData {
	API_Element		col;
	bool			inScope;
	bool			isRect;
	API_Coord		center;
	double			minX, maxX, minY, maxY;
	API_Coord		corners[4];
	API_Neig		cornerNeigs[4];
	bool			cornerAssoc[4];
};

struct MasonryObstaclePoly {
	API_Guid				guid;
	GS::Array<API_Coord>	pts;
	double					minX, maxX, minY, maxY;
};

struct MasonryGridAxis {
	API_Guid		guid;
	API_ElemType	elemType;
	API_Coord		p0;
	API_Coord		p1;
	double			ux, uy;
	double			nx, ny;
	API_Neig		neig0;
	API_Neig		neig1;
	bool			hasAssoc0;
	bool			hasAssoc1;
	bool			hasMarker0;
	bool			hasMarker1;
	bool			markerInfoKnown;
	double			markerRadiusPaperMm;
};

struct ExistingDimLine {
	double				ux, uy; // canonical direction
	double				nx, ny; // -uy, ux
	double				nLine;
	double				tMin, tMax;
	GS::Array<double>	pointTs;
};

struct MasonryDimStyle {
	bool			hasFavorite = false;
	API_Element		favElem = {};
	GS::UniString	styleName;
};

struct MasonryDimEndpoint {
	double			t;
	API_Coord		coord;
	API_ElemType	elemType;
	API_Guid		elemGuid;
	bool			isLine;
	char			special;
	Int32			inIndex;
	bool			associative;
	int				priority; // 3: opening jamb, 2: grid axis, 1: wall face / col, 0: wall end
};

struct MasonryStats {
	UInt32	extCreated = 0;
	UInt32	intCreated = 0;
	UInt32	roomCreated = 0;
	UInt32	gridAllCreated = 0;
	UInt32	gridOuterCreated = 0;
	UInt32	skippedDuplicates = 0;
	UInt32	staticFallbacks = 0;
	UInt32	failedCreates = 0;

	GS::Array<GS::UniString> skippedDetails;
};

struct MasonryInventory {
	PC_CurrentStoryContext			storyCtx;
	short							targetFloorInd = 0;
	bool							hasSelectionScope = false;
	double							drawingScale = 100.0;

	GS::Array<MasonryWallData>		walls;
	GS::Array<MasonryColData>		cols;
	GS::Array<MasonryObstaclePoly>	obstacles;
	GS::Array<MasonryGridAxis>		grids;
	GS::Array<ExistingDimLine>		existingDims;

	double							bMinX = 0.0, bMaxX = 0.0, bMinY = 0.0, bMaxY = 0.0;
	bool							hasBBox = false;

	UInt32							skippedNonStraightWalls = 0;
	UInt32							skippedProfileCols = 0;

	double PaperMmToModel (double paperMm) const
	{
		return paperMm * 0.001 * drawingScale;
	}
};

// =============================================================================
// Small math & polygon helpers
// =============================================================================

static void CanonicalDir (double dx, double dy, double& outUx, double& outUy)
{
	const double L = sqrt (dx * dx + dy * dy);
	if (L < 1e-12) {
		outUx = 1.0;
		outUy = 0.0;
		return;
	}
	outUx = dx / L;
	outUy = dy / L;
	if (outUx < -1e-6 || (fabs (outUx) <= 1e-6 && outUy < 0.0)) {
		outUx = -outUx;
		outUy = -outUy;
	}
}

static bool PointInWorldPoly (double x, double y, const GS::Array<API_Coord>& poly)
{
	const UInt32 n = poly.GetSize ();
	if (n < 3)
		return false;
	bool inside = false;
	for (UInt32 i = 0, j = n - 1; i < n; j = i++) {
		const bool yi = (poly[i].y > y);
		const bool yj = (poly[j].y > y);
		if (yi != yj) {
			const double xInt = (poly[j].x - poly[i].x) * (y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x;
			if (x < xInt)
				inside = !inside;
		}
	}
	return inside;
}

static bool SegmentsIntersect2D (const API_Coord& a, const API_Coord& b,
								 const API_Coord& c, const API_Coord& d,
								 double& outT)
{
	const double rX = b.x - a.x;
	const double rY = b.y - a.y;
	const double sX = d.x - c.x;
	const double sY = d.y - c.y;
	const double denom = rX * sY - rY * sX;
	if (fabs (denom) < 1e-12)
		return false;

	const double qpx = c.x - a.x;
	const double qpy = c.y - a.y;
	const double t = (qpx * sY - qpy * sX) / denom;
	const double u = (qpx * rY - qpy * rX) / denom;
	if (t >= 0.0 && t <= 1.0 && u >= -1e-4 && u <= 1.0 + 1e-4) {
		outT = t;
		return true;
	}
	return false;
}

static bool RayHitsPoly (const API_Coord& orig, const API_Coord& rayEnd, const GS::Array<API_Coord>& poly)
{
	const UInt32 n = poly.GetSize ();
	if (n < 2)
		return false;
	for (UInt32 i = 0, j = n - 1; i < n; j = i++) {
		double t = 0.0;
		if (SegmentsIntersect2D (orig, rayEnd, poly[j], poly[i], t))
			return true;
	}
	return false;
}

static bool PointInsideAnyWall (double x, double y, const MasonryInventory& inv, const API_Guid* ignoreWall = nullptr)
{
	for (const auto& w : inv.walls) {
		if (ignoreWall != nullptr && w.frame.wall.header.guid == *ignoreWall)
			continue;
		const PC_LocalPt2D lp = w.frame.ToLocal ({ x, y });
		if (lp.s >= -0.01 && lp.s <= w.frame.L + 0.01 &&
			lp.n >= w.frame.nMin - 0.01 && lp.n <= w.frame.nMax + 0.01)
			return true;
	}
	for (const auto& ob : inv.obstacles) {
		if (x < ob.minX - 0.01 || x > ob.maxX + 0.01 || y < ob.minY - 0.01 || y > ob.maxY + 0.01)
			continue;
		if (PointInWorldPoly (x, y, ob.pts))
			return true;
	}
	return false;
}

// =============================================================================
// Style Loader (Rule R7: Favorite "Линейный для кладочных")
// =============================================================================

static GS::UniString Utf8Str (const char* utf8)
{
	return GS::UniString (utf8, CC_UTF8);
}

static MasonryDimStyle LoadMasonryDimStyle (void)
{
	MasonryDimStyle style;
	const GS::UniString targetName = Utf8Str ("Линейный для кладочных");

	auto tryLoadByName = [&] (const GS::UniString& name) -> bool {
		API_Favorite fav (name);
		fav.memo.New ();
		GSErrCode err = ACAPI_Favorite_Get (&fav);
		ACAPI_DisposeElemMemoHdls (&fav.memo.Get ());
		if (err == NoError && fav.element.header.type == API_DimensionID) {
			style.hasFavorite = true;
			style.favElem = fav.element;
			style.styleName = name;
			return true;
		}
		return false;
	};

	if (tryLoadByName (targetName))
		return style;

	GS::Array<GS::UniString> names;
	if (ACAPI_Favorite_GetNum (API_ElemType (API_DimensionID), nullptr, nullptr, &names) == NoError) {
		GS::UniString targetLower = targetName;
		targetLower.ToLowerCase ();

		for (const auto& n : names) {
			GS::UniString nl = n;
			nl.ToLowerCase ();
			nl.Trim ();
			if (nl == targetLower && tryLoadByName (n))
				return style;
		}
		const GS::UniString hint = Utf8Str ("кладоч");
		for (const auto& n : names) {
			GS::UniString nl = n;
			nl.ToLowerCase ();
			if (nl.Contains (hint) && tryLoadByName (n))
				return style;
		}
	}

	style.styleName = Utf8Str ("Линейный для кладочных (резервный стиль R7)");
	return style;
}

// =============================================================================
// Anti-overlap & duplicate checks (Rule R6)
// =============================================================================

static bool SpanOverlaps (double aMin, double aMax, double bMin, double bMax, double minRatio)
{
	const double low = (aMin > bMin) ? aMin : bMin;
	const double high = (aMax < bMax) ? aMax : bMax;
	const double overlap = high - low;
	if (overlap <= 0.02)
		return false;
	const double spanA = aMax - aMin;
	const double spanB = bMax - bMin;
	const double refSpan = (spanA < spanB) ? spanA : spanB;
	if (refSpan < 1e-4)
		return false;
	return (overlap / refSpan) >= minRatio;
}

static bool IsDuplicateDimLine (const GS::Array<ExistingDimLine>& existingDims,
								  double ux, double uy, double nLine,
								  double tMin, double tMax,
								  const GS::Array<double>& newTs,
								  double bandTol = 0.25)
{
	for (const auto& ed : existingDims) {
		const double cross = fabs (ed.ux * uy - ed.uy * ux);
		if (cross > 0.02) // not parallel
			continue;
		if (fabs (ed.nLine - nLine) > bandTol)
			continue;
		if (!SpanOverlaps (ed.tMin, ed.tMax, tMin, tMax, 0.50))
			continue;

		// Check if witness point projections match closely
		UInt32 matched = 0;
		for (double nt : newTs) {
			for (double et : ed.pointTs) {
				if (fabs (nt - et) <= 0.02) {
					matched++;
					break;
				}
			}
		}
		if (matched >= 2 && matched * 2 >= newTs.GetSize ())
			return true;
	}
	return false;
}

static UInt32 CountParallelConflicts (const GS::Array<ExistingDimLine>& existingDims,
									  double ux, double uy, double nLine,
									  double tMin, double tMax,
									  double minClearance)
{
	UInt32 conflicts = 0;
	for (const auto& ed : existingDims) {
		const double cross = fabs (ed.ux * uy - ed.uy * ux);
		if (cross > 0.02)
			continue;
		if (!SpanOverlaps (ed.tMin, ed.tMax, tMin, tMax, 0.40))
			continue;
		if (fabs (ed.nLine - nLine) < minClearance)
			conflicts++;
	}
	return conflicts;
}

static UInt32 CountSameLineCollisions (const GS::Array<ExistingDimLine>& existingDims,
									   double ux, double uy, double nLine,
									   double tMin, double tMax,
									   double sameLineTol = 0.22)
{
	UInt32 collisions = 0;
	for (const auto& ed : existingDims) {
		const double cross = fabs (ed.ux * uy - ed.uy * ux);
		if (cross > 0.02)
			continue;
		if (fabs (ed.nLine - nLine) >= sameLineTol)
			continue;
		const double ovLow = (ed.tMin > tMin) ? ed.tMin : tMin;
		const double ovHigh = (ed.tMax < tMax) ? ed.tMax : tMax;
		if (ovHigh - ovLow > 0.05) // any >= 50 mm overlap on the same line
			collisions++;
	}
	return collisions;
}

static bool IsLineClearOfWalls (const MasonryInventory& inv,
								double ux, double uy, double nx, double ny,
								double nLine, double tMin, double tMax)
{
	const double fracs[3] = { 0.15, 0.50, 0.85 };
	for (int i = 0; i < 3; i++) {
		const double t = tMin + (tMax - tMin) * fracs[i];
		const double x = ux * t + nx * nLine;
		const double y = uy * t + ny * nLine;
		if (PointInsideAnyWall (x, y, inv))
			return false;
	}
	return true;
}

static bool SegmentCrossesAnyWall (const API_Coord& pA, const API_Coord& pB, const MasonryInventory& inv)
{
	for (const auto& w : inv.walls) {
		for (int k = 0; k < 4; k++) {
			double t = 0.0;
			if (SegmentsIntersect2D (pA, pB, w.corners[k], w.corners[(k + 1) % 4], t))
				return true;
		}
	}
	for (const auto& ob : inv.obstacles) {
		if (RayHitsPoly (pA, pB, ob.pts))
			return true;
	}
	return false;
}

static bool HasIdenticalDimensionInSameRoom (const MasonryInventory& inv,
											 double ux, double uy, double nx, double ny,
											 double nLine, double tMin, double tMax,
											 const GS::Array<double>& newTs)
{
	const double tMid = 0.5 * (tMin + tMax);
	const API_Coord pNew = { ux * tMid + nx * nLine, uy * tMid + ny * nLine };

	for (const auto& ed : inv.existingDims) {
		const double cross = fabs (ed.ux * uy - ed.uy * ux);
		if (cross > 0.02)
			continue;
		if (fabs (ed.nLine - nLine) > 8.0) // too far to be in the same room
			continue;
		if (fabs (ed.tMin - tMin) > 0.03 || fabs (ed.tMax - tMax) > 0.03)
			continue;
		if (ed.pointTs.GetSize () != newTs.GetSize ())
			continue;

		// Check all witness point projections match within 20 mm
		bool allMatch = true;
		for (double nt : newTs) {
			bool found = false;
			for (double et : ed.pointTs) {
				if (fabs (nt - et) <= 0.02) {
					found = true;
					break;
				}
			}
			if (!found) {
				allMatch = false;
				break;
			}
		}
		if (!allMatch)
			continue;

		// If the segment between the two parallel dimension lines does not cross any wall,
		// they are in the same room -> skip duplicate!
		const API_Coord pOld = { ux * tMid + nx * ed.nLine, uy * tMid + ny * ed.nLine };
		if (!SegmentCrossesAnyWall (pOld, pNew, inv))
			return true;
	}
	return false;
}

static double ResolveNonOverlappingLine (const MasonryInventory& inv,
										 double ux, double uy, double nx, double ny,
										 double baseNLine, double stepSign,
										 double minAllowedN, double maxAllowedN,
										 double tMin, double tMax,
										 double antiOverlap)
{
	const double lowN = (minAllowedN < maxAllowedN) ? minAllowedN : maxAllowedN;
	const double highN = (minAllowedN > maxAllowedN) ? minAllowedN : maxAllowedN;

	const double minStep = inv.PaperMmToModel (2.5);
	const double maxStep = inv.PaperMmToModel (3.5);
	const double step = (antiOverlap >= minStep) ? ((antiOverlap < maxStep) ? antiOverlap : maxStep) : minStep;
	const double backStep = inv.PaperMmToModel (1.5);
	const double sameLineTol = inv.PaperMmToModel (2.2);
	const double shifts[5] = {
		0.0,
		stepSign * step,
		-stepSign * backStep,
		stepSign * step * 2.0,
		-stepSign * step
	};

	double bestN = baseNLine;
	double bestScore = 1e30;
	for (int i = 0; i < 5; i++) {
		const double cand = baseNLine + shifts[i];
		if (cand < lowN - 1e-4 || cand > highN + 1e-4)
			continue;
		if (i > 0 && !IsLineClearOfWalls (inv, ux, uy, nx, ny, cand, tMin, tMax))
			continue;

		const UInt32 sameHits = CountSameLineCollisions (inv.existingDims, ux, uy, cand, tMin, tMax, sameLineTol);
		const UInt32 antiHits = (antiOverlap > 1e-4)
			? CountParallelConflicts (inv.existingDims, ux, uy, cand, tMin, tMax, antiOverlap)
			: 0;
		const double score = static_cast<double> (sameHits) * 1000.0
						   + static_cast<double> (antiHits) * 10.0
						   + fabs (cand - baseNLine);
		if (score < bestScore) {
			bestScore = score;
			bestN = cand;
			if (sameHits == 0 && antiHits == 0)
				break;
		}
	}
	return bestN;
}

// =============================================================================
// Dimension creation & verification
// =============================================================================

static void SortAndDeduplicateEndpoints (GS::Array<MasonryDimEndpoint>& pts, double minSegM = 0.002)
{
	for (UInt32 i = 0; i < pts.GetSize (); i++) {
		for (UInt32 j = i + 1; j < pts.GetSize (); j++) {
			if (pts[j].t < pts[i].t) {
				MasonryDimEndpoint tmp = pts[i];
				pts[i] = pts[j];
				pts[j] = tmp;
			}
		}
	}

	const double tol = (minSegM > 0.002) ? minSegM : 0.002;
	GS::Array<MasonryDimEndpoint> dedup;
	for (UInt32 i = 0; i < pts.GetSize (); i++) {
		if (dedup.IsEmpty ()) {
			dedup.Push (pts[i]);
			continue;
		}
		MasonryDimEndpoint& last = dedup[dedup.GetSize () - 1];
		const double dt = fabs (pts[i].t - last.t);
		const bool sameOpening = (pts[i].priority == 3 && last.priority == 3 && pts[i].elemGuid == last.elemGuid);
		if (dt <= 0.002 || (!sameOpening && dt < tol)) {
			// Keep higher priority (opening jamb > grid > wall face > end)
			if (pts[i].priority > last.priority ||
				(pts[i].priority == last.priority && pts[i].associative && !last.associative))
			{
				last = pts[i];
			}
		} else {
			dedup.Push (pts[i]);
		}
	}
	pts = dedup;
}

static bool CreateMasonryDimensionChain (MasonryInventory& inv,
										 const MasonryDimStyle& style,
										 const MasonryDimSettings& cfg,
										 const API_Element& layerRefElem,
										 double rawDx, double rawDy,
										 double nLineOffset, // along canonical normal (-uy, ux)
										 GS::Array<MasonryDimEndpoint>& pts,
										 MasonryStats& stats,
										 UInt32& categoryCounter)
{
	double ux = 1.0, uy = 0.0;
	CanonicalDir (rawDx, rawDy, ux, uy);
	const double nx = -uy;
	const double ny = ux;

	for (auto& p : pts)
		p.t = p.coord.x * ux + p.coord.y * uy;

	const double minSegM = static_cast<double> (cfg.minDimValueMm) * 0.001;
	SortAndDeduplicateEndpoints (pts, minSegM);
	if (pts.GetSize () < 2)
		return false;

	const double tMin = pts[0].t;
	const double tMax = pts[pts.GetSize () - 1].t;
	if (tMax - tMin < ((minSegM > 0.002) ? minSegM : 0.002))
		return false;

	GS::Array<double> newTs;
	for (const auto& p : pts)
		newTs.Push (p.t);

	if (cfg.skipDuplicates) {
		if (IsDuplicateDimLine (inv.existingDims, ux, uy, nLineOffset, tMin, tMax, newTs, inv.PaperMmToModel (2.5)) ||
			HasIdenticalDimensionInSameRoom (inv, ux, uy, nx, ny, nLineOffset, tMin, tMax, newTs))
		{
			stats.skippedDuplicates++;
			return false;
		}
	}

	const API_Coord refC = {
		ux * tMin + nx * nLineOffset,
		uy * tMin + ny * nLineOffset
	};

	auto tryCreate = [&] (bool forceStatic, API_Guid& outGuid) -> GSErrCode {
		API_Element element = {};
		API_ElementMemo memo = {};
		GSErrCode err = PC_InitWallDimChainElement (layerRefElem, inv.targetFloorInd, refC, ux, uy,
													 (Int32) pts.GetSize (), forceStatic, element, memo);
		if (err != NoError)
			return err;

		if (style.hasFavorite) {
			const short savedFloor = element.header.floorInd;
			const API_AttributeIndex savedLayer = element.header.layer;
			element.dimension = style.favElem.dimension;
			element.header.floorInd = savedFloor;
			element.header.layer = savedLayer;
		} else {
			element.dimension.markerData.markerType = APIMark_SlashLine45;
			element.dimension.markerData.markerPen = 21;
			if (element.dimension.markerData.markerSize < 0.5)
				element.dimension.markerData.markerSize = 2.5;
			element.dimension.linPen = 120;
		}

		element.dimension.dimAppear = APIApp_Normal;
		element.dimension.textPos = APIPos_Above;
		element.dimension.textWay = APIDir_Parallel;
		element.dimension.defStaticDim = forceStatic;
		element.dimension.usedIn3D = false;
		element.dimension.horizontalText = false;
		element.dimension.refC = refC;
		element.dimension.direction.x = ux;
		element.dimension.direction.y = uy;
		element.dimension.nDimElem = (Int32) pts.GetSize ();

		for (Int32 i = 0; i < element.dimension.nDimElem; i++) {
			const MasonryDimEndpoint& ep = pts[(UInt32) i];
			API_DimElem& de = (*memo.dimElems)[i];
			de.note = element.dimension.defNote;
			de.witnessVal = element.dimension.defWitnessVal;
			de.witnessForm = element.dimension.defWitnessForm;
			de.pos = {
				ux * ep.t + nx * nLineOffset,
				uy * ep.t + ny * nLineOffset
			};

			if (!forceStatic && ep.associative) {
				de.base.base.type = ep.elemType;
				de.base.base.guid = ep.elemGuid;
				de.base.base.line = ep.isLine;
				de.base.base.special = ep.special;
				de.base.base.inIndex = ep.inIndex;
				de.base.loc = ep.coord;
				de.fixedPos = false;
			} else {
				de.base.loc = ep.coord;
				de.fixedPos = true;
			}
		}

		err = ACAPI_Element_Create (&element, &memo);
		if (err == NoError)
			outGuid = element.header.guid;
		ACAPI_DisposeElemMemoHdls (&memo);
		return err;
	};

	bool anyAssoc = false;
	for (const auto& p : pts) {
		if (p.associative) {
			anyAssoc = true;
			break;
		}
	}

	API_Guid createdGuid = APINULLGuid;
	GSErrCode err = NoError;
	if (anyAssoc) {
		err = tryCreate (false, createdGuid);
		if (err != NoError) {
			err = tryCreate (true, createdGuid);
			if (err == NoError)
				stats.staticFallbacks++;
		}
	} else {
		err = tryCreate (true, createdGuid);
	}

	if (err != NoError) {
		stats.failedCreates++;
		return false;
	}

	// Verify created dimension by reading back and register in existingDims for R6 anti-overlap
	ExistingDimLine ed = {};
	ed.ux = ux;
	ed.uy = uy;
	ed.nx = nx;
	ed.ny = ny;
	ed.nLine = nLineOffset;
	ed.tMin = tMin;
	ed.tMax = tMax;
	ed.pointTs = newTs;

	API_Element checkElem = {};
	checkElem.header.guid = createdGuid;
	if (ACAPI_Element_Get (&checkElem) == NoError) {
		double vUx = 1.0, vUy = 0.0;
		CanonicalDir (checkElem.dimension.direction.x, checkElem.dimension.direction.y, vUx, vUy);
		ed.ux = vUx;
		ed.uy = vUy;
		ed.nx = -vUy;
		ed.ny = vUx;
		ed.nLine = checkElem.dimension.refC.x * ed.nx + checkElem.dimension.refC.y * ed.ny;
	}
	inv.existingDims.Push (ed);
	categoryCounter++;
	return true;
}

// =============================================================================
// Floor Inventory
// =============================================================================

static void CollectWallOpeningsForMasonry (MasonryWallData& wd, const PC_CurrentStoryContext& storyCtx)
{
	const PC_HostWallFrame& hf = wd.frame;

	auto addOpening = [&] (const API_Guid& opGuid, API_ElemTypeID opType, double loc, double w) {
		if (w < 1e-6)
			return;
		OpeningRecord rec = {};
		rec.guid = opGuid;
		rec.elemType = opType;
		rec.sL = loc - w * 0.5;
		rec.sR = loc + w * 0.5;

		if (opType == API_DoorID || opType == API_WindowID) {
			const double nRef = 0.5 * (hf.nMin + hf.nMax);
			const API_Coord nearL = hf.FromLocal (rec.sL, nRef);
			const API_Coord nearR = hf.FromLocal (rec.sR, nRef);
			rec.hasHsL = PC_FindHoleHotspot (opGuid, opType, rec.sL, hf.beg, hf.ux, hf.uy, rec.idxL, rec.coordL, &nearL);
			rec.hasHsR = PC_FindHoleHotspot (opGuid, opType, rec.sR, hf.beg, hf.ux, hf.uy, rec.idxR, rec.coordR, &nearR);
			if (rec.hasHsL)
				rec.sL = hf.ToLocal (rec.coordL).s;
			else
				rec.coordL = nearL;
			if (rec.hasHsR)
				rec.sR = hf.ToLocal (rec.coordR).s;
			else
				rec.coordR = nearR;
		} else {
			const double nRef = 0.5 * (hf.nMin + hf.nMax);
			rec.hasHsL = false;
			rec.hasHsR = false;
			rec.coordL = hf.FromLocal (rec.sL, nRef);
			rec.coordR = hf.FromLocal (rec.sR, nRef);
		}
		if (rec.sR < rec.sL) {
			std::swap (rec.sL, rec.sR);
			std::swap (rec.hasHsL, rec.hasHsR);
			std::swap (rec.idxL, rec.idxR);
			std::swap (rec.coordL, rec.coordR);
		}
		wd.openings.Push (rec);
	};

	const API_ElemTypeID opTypes[3] = { API_WindowID, API_DoorID, API_OpeningID };
	for (int ti = 0; ti < 3; ti++) {
		GS::Array<API_Guid> guids;
		PC_GetConnectedElements (hf.wall.header.guid, opTypes[ti], &guids);
		for (const API_Guid& og : guids) {
			API_Element op = {};
			op.header.guid = og;
			if (ACAPI_Element_Get (&op) != NoError)
				continue;
			if (!PC_IsOpeningOnCurrentStory (op, storyCtx))
				continue;
			if (op.header.type == API_WindowID)
				addOpening (og, API_WindowID, op.window.objLoc, op.window.openingBase.width);
			else if (op.header.type == API_DoorID)
				addOpening (og, API_DoorID, op.door.objLoc, op.door.openingBase.width);
			else if (op.header.type == API_OpeningID) {
				const double w = op.opening.extrusionGeometryData.parameters.width;
				const API_Coord3D bp = op.opening.extrusionGeometryData.frame.basePoint;
				const double proj = (bp.x - hf.beg.x) * hf.ux + (bp.y - hf.beg.y) * hf.uy;
				addOpening (og, API_OpeningID, proj, w);
			}
		}
	}
}

static void ExpandBBox (MasonryInventory& inv, double x, double y)
{
	if (!inv.hasBBox) {
		inv.bMinX = inv.bMaxX = x;
		inv.bMinY = inv.bMaxY = y;
		inv.hasBBox = true;
	} else {
		if (x < inv.bMinX) inv.bMinX = x;
		if (x > inv.bMaxX) inv.bMaxX = x;
		if (y < inv.bMinY) inv.bMinY = y;
		if (y > inv.bMaxY) inv.bMaxY = y;
	}
}

static bool HasMasonrySelection (void)
{
	API_SelectionInfo selInfo = {};
	GS::Array<API_Neig> selNeigs;
	bool found = false;
	if (ACAPI_Selection_Get (&selInfo, &selNeigs, true, false, API_InsidePartially) == NoError) {
		for (const auto& neig : selNeigs) {
			if (neig.guid == APINULLGuid)
				continue;
			API_Element elem = {};
			elem.header.guid = neig.guid;
			if (ACAPI_Element_Get (&elem) != NoError)
				continue;
			if (elem.header.type == API_WallID || elem.header.type == API_ColumnID) {
				found = true;
				break;
			}
		}
		if (selInfo.marquee.coords != nullptr)
			BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
	}
	return found;
}

static void CollectMasonryInventory (MasonryInventory& inv, const MasonryDimSettings& cfg, MasonryStats& stats)
{
	inv.storyCtx = PC_GetCurrentStoryContext ();
	inv.targetFloorInd = inv.storyCtx.hasContext ? inv.storyCtx.actStory : 0;

	double scaleVal = 100.0;
	if (PC_GetDrawingScale (&scaleVal) == NoError && scaleVal >= 1.0 && scaleVal <= 100000.0)
		inv.drawingScale = scaleVal;
	else
		inv.drawingScale = 100.0;

	// Current selection (used only if cfg.onlySelected is enabled)
	GS::HashSet<API_Guid> selGuids;
	if (cfg.onlySelected) {
		API_SelectionInfo selInfo = {};
		GS::Array<API_Neig> selNeigs;
		if (ACAPI_Selection_Get (&selInfo, &selNeigs, true, false, API_InsidePartially) == NoError) {
			for (const auto& neig : selNeigs) {
				if (neig.guid == APINULLGuid || selGuids.Contains (neig.guid))
					continue;
				API_Element elem = {};
				elem.header.guid = neig.guid;
				if (ACAPI_Element_Get (&elem) != NoError)
					continue;
				if (elem.header.type == API_WallID || elem.header.type == API_ColumnID) {
					selGuids.Add (neig.guid);
					inv.hasSelectionScope = true;
				}
			}
			if (selInfo.marquee.coords != nullptr)
				BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
		}
	}

	const API_ElemFilterFlags filt = APIFilt_OnVisLayer | APIFilt_OnActFloor | APIFilt_IsVisibleByRenovation;

	// 1. Walls
	GS::Array<API_Guid> wallGuids;
	ACAPI_Element_GetElemList (API_WallID, &wallGuids, filt);
	for (const auto& wg : wallGuids) {
		API_Element w = {};
		w.header.guid = wg;
		if (ACAPI_Element_Get (&w) != NoError || w.header.type != API_WallID)
			continue;
		if (!inv.storyCtx.hasContext && inv.walls.IsEmpty ())
			inv.targetFloorInd = w.header.floorInd;

		const bool inScope = !inv.hasSelectionScope || selGuids.Contains (wg);
		PC_HostWallFrame hf = {};
		if (hf.Init (w) && fabs (w.wall.thickness - w.wall.thickness1) <= 1e-6) {
			MasonryWallData wd = {};
			wd.frame = hf;
			double dummyUx = 0.0, dummyUy = 0.0;
			PC_BuildStraightWallQuad (w, wd.corners, dummyUx, dummyUy);
			wd.idxVerified = PC_ResolveWallFaceNeigIndices (w, wd.corners[0], wd.corners[3], hf.ux, hf.uy, wd.idxOut, wd.idxIn);
			wd.inScope = inScope;
			for (int k = 0; k < 4; k++)
				ExpandBBox (inv, wd.corners[k].x, wd.corners[k].y);
			CollectWallOpeningsForMasonry (wd, inv.storyCtx);
			inv.walls.Push (wd);
		} else {
			if (inScope)
				inv.skippedNonStraightWalls++;
			if (w.wall.type == APIWtyp_Poly) {
				API_ElementMemo memo = {};
				if (ACAPI_Element_GetMemo (wg, &memo, APIMemoMask_Polygon) == NoError) {
					if (memo.coords != nullptr && memo.pends != nullptr && w.wall.poly.nSubPolys >= 1) {
						MasonryObstaclePoly ob = {};
						ob.guid = wg;
						ob.minX = ob.minY = 1e30;
						ob.maxX = ob.maxY = -1e30;
						const Int32 endInd = (*memo.pends)[1];
						for (Int32 vi = 1; vi <= endInd; vi++) {
							const API_Coord c = (*memo.coords)[vi];
							ob.pts.Push (c);
							if (c.x < ob.minX) ob.minX = c.x;
							if (c.x > ob.maxX) ob.maxX = c.x;
							if (c.y < ob.minY) ob.minY = c.y;
							if (c.y > ob.maxY) ob.maxY = c.y;
							ExpandBBox (inv, c.x, c.y);
						}
						if (ob.pts.GetSize () >= 3)
							inv.obstacles.Push (ob);
					}
					ACAPI_DisposeElemMemoHdls (&memo);
				}
			} else {
				API_Box3D box = {};
				if (PC_CalcBounds (&w.header, &box) == NoError) {
					MasonryObstaclePoly ob = {};
					ob.guid = wg;
					ob.minX = box.xMin; ob.maxX = box.xMax;
					ob.minY = box.yMin; ob.maxY = box.yMax;
					ob.pts.Push ({ box.xMin, box.yMin });
					ob.pts.Push ({ box.xMax, box.yMin });
					ob.pts.Push ({ box.xMax, box.yMax });
					ob.pts.Push ({ box.xMin, box.yMax });
					inv.obstacles.Push (ob);
					ExpandBBox (inv, box.xMin, box.yMin);
					ExpandBBox (inv, box.xMax, box.yMax);
				}
			}
		}
	}

	// 2. Columns
	GS::Array<API_Guid> colGuids;
	ACAPI_Element_GetElemList (API_ColumnID, &colGuids, filt);
	for (const auto& cg : colGuids) {
		API_Element col = {};
		col.header.guid = cg;
		if (ACAPI_Element_Get (&col) != NoError || col.header.type != API_ColumnID)
			continue;
		const bool inScope = !inv.hasSelectionScope || selGuids.Contains (cg);

		bool isProfileOrCircle = false;
		API_ElementMemo colMemo = {};
		if (ACAPI_Element_GetMemo (cg, &colMemo) == NoError) {
			if (col.column.nSegments > 0 && colMemo.columnSegments != nullptr) {
				const API_AssemblySegmentData& seg = colMemo.columnSegments[0].assemblySegmentData;
				if (seg.circleBased || seg.modelElemStructureType == API_ProfileStructure)
					isProfileOrCircle = true;
			}
			ACAPI_DisposeElemMemoHdls (&colMemo);
		}

		API_Box3D box = {};
		if (PC_CalcBounds (&col.header, &box) == NoError) {
			ExpandBBox (inv, box.xMin, box.yMin);
			ExpandBBox (inv, box.xMax, box.yMax);
		}

		if (isProfileOrCircle) {
			if (inScope)
				inv.skippedProfileCols++;
			MasonryObstaclePoly ob = {};
			ob.guid = cg;
			ob.minX = box.xMin; ob.maxX = box.xMax;
			ob.minY = box.yMin; ob.maxY = box.yMax;
			ob.pts.Push ({ box.xMin, box.yMin });
			ob.pts.Push ({ box.xMax, box.yMin });
			ob.pts.Push ({ box.xMax, box.yMax });
			ob.pts.Push ({ box.xMin, box.yMax });
			inv.obstacles.Push (ob);
			continue;
		}

		MasonryColData cd = {};
		cd.col = col;
		cd.inScope = inScope;
		cd.isRect = true;
		cd.minX = box.xMin; cd.maxX = box.xMax;
		cd.minY = box.yMin; cd.maxY = box.yMax;
		cd.center = { 0.5 * (box.xMin + box.xMax), 0.5 * (box.yMin + box.yMax) };

		GS::Array<API_ElementHotspot> hotspots;
		GS::Array<API_ElementHotspot> cornerHs;
		if (ACAPI_Element_GetHotspots (cg, &hotspots) == NoError) {
			for (const auto& hs : hotspots) {
				const API_Neig& neig = hs.first;
				if (neig.neigID == APINeig_None || neig.neigID == APINeig_ColuOn || neig.neigID == APINeig_ColumnSegmentOn)
					continue;
				// Corner hotspots have inIndex > 0 and are offset from column center
				if (neig.inIndex <= 0)
					continue;
				if (fabs (hs.second.x - cd.center.x) < 1e-3 && fabs (hs.second.y - cd.center.y) < 1e-3)
					continue;
				cornerHs.Push (hs);
			}
		}

		if (cornerHs.GetSize () >= 4) {
			// Pick 4 extreme corners along NW/NE/SE/SW relative to column axis
			const double ca = cos (col.column.axisRotationAngle);
			const double sa = sin (col.column.axisRotationAngle);
			const double signs[4][2] = { { -1.0, -1.0 }, { 1.0, -1.0 }, { 1.0, 1.0 }, { -1.0, 1.0 } };
			for (int k = 0; k < 4; k++) {
				const double dx = signs[k][0] * ca - signs[k][1] * sa;
				const double dy = signs[k][0] * sa + signs[k][1] * ca;
				double bestScore = -1e30;
				UInt32 bestIdx = 0;
				for (UInt32 hi = 0; hi < cornerHs.GetSize (); hi++) {
					const double sc = cornerHs[hi].second.x * dx + cornerHs[hi].second.y * dy;
					if (sc > bestScore) {
						bestScore = sc;
						bestIdx = hi;
					}
				}
				cd.corners[k] = { cornerHs[bestIdx].second.x, cornerHs[bestIdx].second.y };
				cd.cornerNeigs[k] = cornerHs[bestIdx].first;
				cd.cornerAssoc[k] = true;
			}
		} else {
			cd.corners[0] = { box.xMin, box.yMin };
			cd.corners[1] = { box.xMax, box.yMin };
			cd.corners[2] = { box.xMax, box.yMax };
			cd.corners[3] = { box.xMin, box.yMax };
			for (int k = 0; k < 4; k++)
				cd.cornerAssoc[k] = false;
		}
		inv.cols.Push (cd);
	}

	// 3. Existing Dimensions (for anti-overlap & dedup)
	GS::Array<API_Guid> dimGuids;
	ACAPI_Element_GetElemList (API_DimensionID, &dimGuids, filt);
	for (const auto& dg : dimGuids) {
		API_Element d = {};
		d.header.guid = dg;
		if (ACAPI_Element_Get (&d) != NoError || d.header.type != API_DimensionID)
			continue;
		if (inv.storyCtx.hasContext && d.header.floorInd != inv.storyCtx.actStory)
			continue;

		API_ElementMemo memo = {};
		if (ACAPI_Element_GetMemo (dg, &memo) != NoError)
			continue;

		if (memo.dimElems != nullptr && d.dimension.nDimElem >= 2) {
			ExistingDimLine ed = {};
			CanonicalDir (d.dimension.direction.x, d.dimension.direction.y, ed.ux, ed.uy);
			ed.nx = -ed.uy;
			ed.ny = ed.ux;
			ed.nLine = d.dimension.refC.x * ed.nx + d.dimension.refC.y * ed.ny;
			ed.tMin = 1e30;
			ed.tMax = -1e30;
			for (Int32 i = 0; i < d.dimension.nDimElem; i++) {
				const API_Coord& pos = (*memo.dimElems)[i].pos;
				const double t = pos.x * ed.ux + pos.y * ed.uy;
				ed.pointTs.Push (t);
				if (t < ed.tMin) ed.tMin = t;
				if (t > ed.tMax) ed.tMax = t;
			}
			inv.existingDims.Push (ed);
		}
		ACAPI_DisposeElemMemoHdls (&memo);
	}

	// 4. Grid Axes (strictly APIVarId_GridElement via ACAPI_Element_Filter, excluding elevation/section markers)
	GS::Array<API_Guid> gridGuids;
	ACAPI_Element_GetElemList (API_ElemType (API_ObjectID, APIVarId_GridElement), &gridGuids, filt);
	if (gridGuids.IsEmpty ()) {
		GS::Array<API_Guid> objGuids;
		ACAPI_Element_GetElemList (API_ObjectID, &objGuids, filt);
		for (const auto& og : objGuids) {
			if (ACAPI_Element_Filter (og, filt, APIVarId_GridElement))
				gridGuids.Push (og);
		}
	}
	for (const auto& gg : gridGuids) {
		if (!ACAPI_Element_Filter (gg, filt, APIVarId_GridElement))
			continue;
		API_Element gElem = {};
		gElem.header.guid = gg;
		if (ACAPI_Element_Get (&gElem) != NoError)
			continue;
		if (gElem.header.type.typeID != API_ObjectID)
			continue;
		if (gElem.object.owner != APINULLGuid)
			continue;

		GS::Array<API_ElementHotspot> hotspots;
		if (ACAPI_Element_GetHotspots (gg, &hotspots) != NoError || hotspots.GetSize () < 2)
			continue;

		// Find the farthest pair of hotspots along the grid line
		double bestDistSq = -1.0;
		UInt32 idxA = 0, idxB = 1;
		for (UInt32 i = 0; i < hotspots.GetSize (); i++) {
			for (UInt32 j = i + 1; j < hotspots.GetSize (); j++) {
				const double dx = hotspots[j].second.x - hotspots[i].second.x;
				const double dy = hotspots[j].second.y - hotspots[i].second.y;
				const double dSq = dx * dx + dy * dy;
				if (dSq > bestDistSq) {
					bestDistSq = dSq;
					idxA = i;
					idxB = j;
				}
			}
		}
		if (bestDistSq < 4.0) // < 2.0 m — skip short marker symbols
			continue;

		MasonryGridAxis ga = {};
		ga.guid = gg;
		ga.elemType = gElem.header.type;
		ga.p0 = { hotspots[idxA].second.x, hotspots[idxA].second.y };
		ga.p1 = { hotspots[idxB].second.x, hotspots[idxB].second.y };
		CanonicalDir (ga.p1.x - ga.p0.x, ga.p1.y - ga.p0.y, ga.ux, ga.uy);
		ga.nx = -ga.uy;
		ga.ny = ga.ux;
		ga.neig0 = hotspots[idxA].first;
		ga.neig1 = hotspots[idxB].first;
		ga.hasAssoc0 = (ga.neig0.neigID != APINeig_None);
		ga.hasAssoc1 = (ga.neig1.neigID != APINeig_None);
		ga.hasMarker0 = false;
		ga.hasMarker1 = false;
		ga.markerInfoKnown = false;
		ga.markerRadiusPaperMm = 4.0; // Default 8 mm GOST bubble diameter -> 4 mm radius

		// Detect which end(s) of the grid line have marker bubbles:
		// 1) Try GDL parameters (AC_MarkerStart / AC_MarkerEnd / bShowMarker1 / bShowMarker2 / etc.)
		API_ElementMemo gMemo = {};
		if (ACAPI_Element_GetMemo (gg, &gMemo, APIMemoMask_AddPars) == NoError) {
			if (gMemo.params != nullptr) {
				const GSSize nParams = BMGetHandleSize ((GSHandle) gMemo.params) / sizeof (API_AddParType);
				bool foundStart = false, foundEnd = false;
				bool valStart = false, valEnd = false;
				for (GSSize pi = 0; pi < nParams; pi++) {
					const API_AddParType& par = (*gMemo.params)[pi];
					if (par.typeMod == API_ParArray)
						continue;
					GS::UniString pname (par.name);
					pname.ToLowerCase ();
					if (pname == "ac_markerstart" || pname == "bshowmarker1" || pname == "bmarker1" || pname == "bmarkerstart") {
						foundStart = true;
						valStart = (par.value.real > 0.5);
					} else if (pname == "ac_markerend" || pname == "bshowmarker2" || pname == "bmarker2" || pname == "bmarkerend") {
						foundEnd = true;
						valEnd = (par.value.real > 0.5);
					} else if (pname == "ac_markersize" || pname == "gs_marker_size" || pname == "dmarker") {
						if (par.value.real > 0.5 && par.value.real < 50.0)
							ga.markerRadiusPaperMm = par.value.real * 0.5;
						else if (par.value.real > 0.001 && par.value.real <= 0.5)
							ga.markerRadiusPaperMm = (par.value.real * 1000.0) * 0.5;
					} else if (pname == "rmarker") {
						if (par.value.real > 0.5 && par.value.real < 25.0)
							ga.markerRadiusPaperMm = par.value.real;
						else if (par.value.real > 0.001 && par.value.real <= 0.5)
							ga.markerRadiusPaperMm = par.value.real * 1000.0;
					}
				}
				if (foundStart || foundEnd) {
					const double d0Sq = (ga.p0.x - gElem.object.pos.x) * (ga.p0.x - gElem.object.pos.x) +
										(ga.p0.y - gElem.object.pos.y) * (ga.p0.y - gElem.object.pos.y);
					const double d1Sq = (ga.p1.x - gElem.object.pos.x) * (ga.p1.x - gElem.object.pos.x) +
										(ga.p1.y - gElem.object.pos.y) * (ga.p1.y - gElem.object.pos.y);
					const bool p0IsStart = (d0Sq <= d1Sq);
					ga.hasMarker0 = p0IsStart ? valStart : valEnd;
					ga.hasMarker1 = p0IsStart ? valEnd : valStart;
					ga.markerInfoKnown = true;
				}
			}
			ACAPI_DisposeElemMemoHdls (&gMemo);
		}

		// 2) Fallback: count hotspots clustered near each end (marker end has bubble + extension handles)
		if (!ga.markerInfoKnown) {
			const double nearR = inv.PaperMmToModel (15.0);
			const double nearRSq = nearR * nearR;
			UInt32 cnt0 = 0, cnt1 = 0;
			for (UInt32 hi = 0; hi < hotspots.GetSize (); hi++) {
				const double hx = hotspots[hi].second.x;
				const double hy = hotspots[hi].second.y;
				const double d0 = (hx - ga.p0.x) * (hx - ga.p0.x) + (hy - ga.p0.y) * (hy - ga.p0.y);
				const double d1 = (hx - ga.p1.x) * (hx - ga.p1.x) + (hy - ga.p1.y) * (hy - ga.p1.y);
				if (d0 <= nearRSq && d0 < d1) cnt0++;
				else if (d1 <= nearRSq && d1 < d0) cnt1++;
			}
			if (cnt0 != cnt1) {
				ga.hasMarker0 = (cnt0 > cnt1);
				ga.hasMarker1 = (cnt1 > cnt0);
				ga.markerInfoKnown = true;
			}
		}

		inv.grids.Push (ga);
	}

	if (inv.skippedNonStraightWalls > 0) {
		GS::UniString msg = Utf8Str ("Непрямые/криволинейные/трапец. стены: ");
		PC_AppendNumber (msg, inv.skippedNonStraightWalls);
		msg.Append (Utf8Str (" шт."));
		stats.skippedDetails.Push (msg);
	}
	if (inv.skippedProfileCols > 0) {
		GS::UniString msg = Utf8Str ("Профильные/круглые колонны (грани недоступны): ");
		PC_AppendNumber (msg, inv.skippedProfileCols);
		msg.Append (Utf8Str (" шт."));
		stats.skippedDetails.Push (msg);
	}
}

// =============================================================================
// Exterior Wall Detection (Geometric Envelope)
// =============================================================================

static bool AreParallelOverlappingWalls (const MasonryWallData& a, const MasonryWallData& b, double nTol = 0.03)
{
	if (a.frame.wall.header.guid == b.frame.wall.header.guid)
		return false;

	const double cross = fabs (a.frame.ux * b.frame.uy - a.frame.uy * b.frame.ux);
	if (cross > 0.02) // > ~1.1 deg
		return false;

	double bSMin = 1e30, bSMax = -1e30, bNMin = 1e30, bNMax = -1e30;
	for (int k = 0; k < 4; k++) {
		const PC_LocalPt2D lp = a.frame.ToLocal (b.corners[k]);
		if (lp.s < bSMin) bSMin = lp.s;
		if (lp.s > bSMax) bSMax = lp.s;
		if (lp.n < bNMin) bNMin = lp.n;
		if (lp.n > bNMax) bNMax = lp.n;
	}

	// Normal intervals overlap or touch within nTol
	if (bNMax < a.frame.nMin - nTol || bNMin > a.frame.nMax + nTol)
		return false;

	// Longitudinal spans overlap meaningfully
	const double ovLow = (0.0 > bSMin) ? 0.0 : bSMin;
	const double ovHigh = (a.frame.L < bSMax) ? a.frame.L : bSMax;
	const double ovS = ovHigh - ovLow;
	const double minLen = (a.frame.L < b.frame.L) ? a.frame.L : b.frame.L;
	return (ovS >= 0.15) || (minLen > 1e-4 && ovS >= 0.30 * minLen);
}

static bool PointInsideNonParallelWall (double x, double y, const MasonryWallData& selfWall, const MasonryInventory& inv)
{
	for (const auto& w : inv.walls) {
		if (w.frame.wall.header.guid == selfWall.frame.wall.header.guid)
			continue;
		if (AreParallelOverlappingWalls (selfWall, w, 0.05))
			continue;
		const PC_LocalPt2D lp = w.frame.ToLocal ({ x, y });
		if (lp.s >= -0.01 && lp.s <= w.frame.L + 0.01 &&
			lp.n >= w.frame.nMin - 0.01 && lp.n <= w.frame.nMax + 0.01)
			return true;
	}
	for (const auto& ob : inv.obstacles) {
		if (x < ob.minX - 0.01 || x > ob.maxX + 0.01 || y < ob.minY - 0.01 || y > ob.maxY + 0.01)
			continue;
		if (PointInWorldPoly (x, y, ob.pts))
			return true;
	}
	return false;
}

static bool DoesRayEscapeBuilding (const API_Coord& orig, double dirX, double dirY,
								   double rayLen, const MasonryInventory& inv, const MasonryWallData& selfWall)
{
	const API_Coord rayEnd = { orig.x + dirX * rayLen, orig.y + dirY * rayLen };

	for (const auto& w : inv.walls) {
		if (w.frame.wall.header.guid == selfWall.frame.wall.header.guid)
			continue;
		if (AreParallelOverlappingWalls (selfWall, w, 0.05))
			continue;
		for (int k = 0; k < 4; k++) {
			double t = 0.0;
			if (SegmentsIntersect2D (orig, rayEnd, w.corners[k], w.corners[(k + 1) % 4], t))
				return false;
		}
	}
	for (const auto& ob : inv.obstacles) {
		if (RayHitsPoly (orig, rayEnd, ob.pts))
			return false;
	}
	return true;
}

static void ClassifyExteriorWalls (MasonryInventory& inv)
{
	if (!inv.hasBBox || inv.walls.IsEmpty ())
		return;

	const double diag = sqrt ((inv.bMaxX - inv.bMinX) * (inv.bMaxX - inv.bMinX) +
							  (inv.bMaxY - inv.bMinY) * (inv.bMaxY - inv.bMinY));
	const double rayLen = diag + 5.0;
	const double fanAngles[5] = { 0.0, -0.22, 0.22, -0.44, 0.44 };
	const double sampleFracs[5] = { 0.15, 0.32, 0.50, 0.68, 0.85 };

	for (auto& wd : inv.walls) {
		wd.isExterior = false;
		wd.extNormalSign = 1.0;

		const PC_HostWallFrame& hf = wd.frame;
		if (hf.L < 0.20)
			continue;

		UInt32 validSamples = 0;
		UInt32 plusEscaped = 0;
		UInt32 minusEscaped = 0;
		UInt32 plusBlocked = 0;
		UInt32 minusBlocked = 0;

		for (int si = 0; si < 5; si++) {
			const double s = hf.L * sampleFracs[si];
			const API_Coord pMid = hf.FromLocal (s, 0.5 * (hf.nMin + hf.nMax));
			if (PointInsideNonParallelWall (pMid.x, pMid.y, wd, inv))
				continue;

			validSamples++;
			const double sides[2] = { 1.0, -1.0 };
			for (int sideIdx = 0; sideIdx < 2; sideIdx++) {
				const double sign = sides[sideIdx];
				const double nStart = (sign > 0.0) ? (hf.nMax + 0.04) : (hf.nMin - 0.04);
				const API_Coord orig = hf.FromLocal (s, nStart);

				const double baseNx = sign * hf.nx;
				const double baseNy = sign * hf.ny;
				UInt32 raysFree = 0;
				for (int ai = 0; ai < 5; ai++) {
					const double ca = cos (fanAngles[ai]);
					const double sa = sin (fanAngles[ai]);
					const double rx = baseNx * ca - baseNy * sa;
					const double ry = baseNx * sa + baseNy * ca;
					if (DoesRayEscapeBuilding (orig, rx, ry, rayLen, inv, wd))
						raysFree++;
				}
				const bool escaped = (raysFree >= 4);

				if (sideIdx == 0) {
					if (escaped) plusEscaped++; else plusBlocked++;
				} else {
					if (escaped) minusEscaped++; else minusBlocked++;
				}
			}
		}

		if (validSamples == 0)
			continue;

		const bool plusOut = (plusEscaped >= 1 && plusEscaped > plusBlocked);
		const bool minusOut = (minusEscaped >= 1 && minusEscaped > minusBlocked);

		if (plusOut && !minusOut && minusBlocked >= 1) {
			wd.isExterior = true;
			wd.extNormalSign = 1.0;
		} else if (minusOut && !plusOut && plusBlocked >= 1) {
			wd.isExterior = true;
			wd.extNormalSign = -1.0;
		}
	}

	// Propagate exterior status across duplicate / overlapping / face-touching parallel walls
	// (e.g., 200mm RC core wall + 310mm composite exterior wall in the same footprint)
	bool changed = true;
	while (changed) {
		changed = false;
		for (UInt32 i = 0; i < inv.walls.GetSize (); i++) {
			if (!inv.walls[i].isExterior)
				continue;
			const MasonryWallData& extW = inv.walls[i];
			const double extNx = extW.extNormalSign * extW.frame.nx;
			const double extNy = extW.extNormalSign * extW.frame.ny;
			for (UInt32 j = 0; j < inv.walls.GetSize (); j++) {
				if (i == j || inv.walls[j].isExterior)
					continue;
				if (!AreParallelOverlappingWalls (extW, inv.walls[j], 0.05))
					continue;
				inv.walls[j].isExterior = true;
				const double dot = extNx * inv.walls[j].frame.nx + extNy * inv.walls[j].frame.ny;
				inv.walls[j].extNormalSign = (dot >= 0.0) ? 1.0 : -1.0;
				changed = true;
			}
		}
	}
}

// =============================================================================
// Block A: Exterior Continuous Facade Chains (Rule R2)
// =============================================================================

static void BuildExteriorFacadeChains (MasonryInventory& inv, const MasonryDimStyle& style,
									   const MasonryDimSettings& cfg, MasonryStats& stats)
{
	struct ExtCluster {
		double				extNx, extNy;
		double				ux, uy;
		double				nExtFace; // max projection along (extNx, extNy)
		GS::Array<UInt32>	wallIndices;
	};

	GS::Array<ExtCluster> clusters;
	for (UInt32 wi = 0; wi < inv.walls.GetSize (); wi++) {
		const MasonryWallData& wd = inv.walls[wi];
		if (!wd.isExterior || !wd.inScope)
			continue;

		const double extNx = wd.extNormalSign * wd.frame.nx;
		const double extNy = wd.extNormalSign * wd.frame.ny;
		const double nFaceLocal = (wd.extNormalSign > 0.0) ? wd.frame.nMax : wd.frame.nMin;
		const API_Coord pFace = wd.frame.FromLocal (0.0, nFaceLocal);
		const double nProj = pFace.x * extNx + pFace.y * extNy;

		Int32 foundCluster = -1;
		for (UInt32 ci = 0; ci < clusters.GetSize (); ci++) {
			const double dot = clusters[ci].extNx * extNx + clusters[ci].extNy * extNy;
			if (dot > 0.999 && fabs (clusters[ci].nExtFace - nProj) <= 0.35) {
				foundCluster = (Int32) ci;
				break;
			}
		}

		if (foundCluster >= 0) {
			clusters[(UInt32) foundCluster].wallIndices.Push (wi);
			if (nProj > clusters[(UInt32) foundCluster].nExtFace)
				clusters[(UInt32) foundCluster].nExtFace = nProj;
		} else {
			ExtCluster cl = {};
			cl.extNx = extNx;
			cl.extNy = extNy;
			CanonicalDir (-extNy, extNx, cl.ux, cl.uy);
			cl.nExtFace = nProj;
			cl.wallIndices.Push (wi);
			clusters.Push (cl);
		}
	}

	for (const auto& cl : clusters) {
		double ux = 1.0, uy = 0.0;
		CanonicalDir (cl.ux, cl.uy, ux, uy);
		const double nx = -uy;
		const double ny = ux;
		const double extSignInCanon = cl.extNx * nx + cl.extNy * ny;

		// Wall span along (ux, uy) and outermost exterior face along canonical normal (nx, ny)
		double tMin = 1e30, tMax = -1e30;
		double nCanonExtFace = (extSignInCanon > 0.0) ? -1e30 : 1e30;
		GS::Array<MasonryDimEndpoint> pts;

		const MasonryWallData& firstW = inv.walls[cl.wallIndices[0]];
		MasonryDimEndpoint epWallMin = {}, epWallMax = {};
		bool hasWallMin = false, hasWallMax = false;

		for (UInt32 wi : cl.wallIndices) {
			const MasonryWallData& wd = inv.walls[wi];
			const double nFaceLocal = (wd.extNormalSign > 0.0) ? wd.frame.nMax : wd.frame.nMin;
			const Int32 faceIdx = (fabs (nFaceLocal - wd.frame.nOut) < 1e-4) ? wd.idxOut : wd.idxIn;
			const API_Coord c0 = wd.frame.FromLocal (0.0, nFaceLocal);
			const API_Coord c1 = wd.frame.FromLocal (wd.frame.L, nFaceLocal);
			const double n0 = c0.x * nx + c0.y * ny;
			if ((extSignInCanon > 0.0 && n0 > nCanonExtFace) || (extSignInCanon < 0.0 && n0 < nCanonExtFace))
				nCanonExtFace = n0;

			const double t0 = c0.x * ux + c0.y * uy;
			const double t1 = c1.x * ux + c1.y * uy;
			const double wMin = (t0 < t1) ? t0 : t1;
			const double wMax = (t0 > t1) ? t0 : t1;

			if (!hasWallMin || wMin < tMin) {
				hasWallMin = true;
				tMin = wMin;
				epWallMin = { wMin, (t0 <= t1) ? c0 : c1, API_ElemType (API_WallID), wd.frame.wall.header.guid, true, 0, faceIdx, wd.idxVerified, 0 };
			}
			if (!hasWallMax || wMax > tMax) {
				hasWallMax = true;
				tMax = wMax;
				epWallMax = { wMax, (t0 <= t1) ? c1 : c0, API_ElemType (API_WallID), wd.frame.wall.header.guid, true, 0, faceIdx, wd.idxVerified, 0 };
			}

			// Openings along exterior wall (both jambs)
			for (const auto& op : wd.openings) {
				MasonryDimEndpoint epL = {};
				epL.t = op.coordL.x * ux + op.coordL.y * uy;
				epL.coord = op.coordL;
				epL.elemType = API_ElemType (op.elemType);
				epL.elemGuid = op.guid;
				epL.isLine = false;
				epL.special = (op.hasHsL) ? 1 : 0;
				epL.inIndex = op.idxL;
				epL.associative = op.hasHsL;
				epL.priority = 3;
				pts.Push (epL);

				MasonryDimEndpoint epR = {};
				epR.t = op.coordR.x * ux + op.coordR.y * uy;
				epR.coord = op.coordR;
				epR.elemType = API_ElemType (op.elemType);
				epR.elemGuid = op.guid;
				epR.isLine = false;
				epR.special = (op.hasHsR) ? 1 : 0;
				epR.inIndex = op.idxR;
				epR.associative = op.hasHsR;
				epR.priority = 3;
				pts.Push (epR);
			}
		}

		// Find outermost grid axes crossing this facade (when enabled)
		bool hasGridMin = false, hasGridMax = false;
		MasonryDimEndpoint epGridMin = {}, epGridMax = {};
		if (cfg.extUseGridAxes) {
			for (const auto& ga : inv.grids) {
				const double cross = fabs (ga.ux * uy - ga.uy * ux);
				if (cross < 0.985) // not roughly perpendicular to facade (~10 deg)
					continue;

				// Project grid line onto facade axis (ux, uy)
				const double tGrid = ga.p0.x * ux + ga.p0.y * uy;
				if (tGrid < tMin - 0.60 || tGrid > tMax + 0.60)
					continue;

				// Also verify grid line overlaps facade normal band reasonably
				const double n0 = ga.p0.x * nx + ga.p0.y * ny;
				const double n1 = ga.p1.x * nx + ga.p1.y * ny;
				const double gNMin = (n0 < n1) ? n0 : n1;
				const double gNMax = (n0 > n1) ? n0 : n1;
				if (gNMax < nCanonExtFace - 10.0 || gNMin > nCanonExtFace + 10.0)
					continue;

				// Pick closest endpoint of grid axis to facade
				const bool useP0 = (fabs (n0 - nCanonExtFace) <= fabs (n1 - nCanonExtFace));
				const API_Coord& gc = useP0 ? ga.p0 : ga.p1;
				const API_Neig& gneig = useP0 ? ga.neig0 : ga.neig1;
				const bool gAssoc = useP0 ? ga.hasAssoc0 : ga.hasAssoc1;

				MasonryDimEndpoint gep = {};
				gep.t = tGrid;
				gep.coord = gc;
				gep.elemType = ga.elemType;
				gep.elemGuid = ga.guid;
				gep.isLine = false;
				gep.special = 0;
				gep.inIndex = gneig.inIndex;
				gep.associative = gAssoc;
				gep.priority = 2;

				if (!hasGridMin || tGrid < epGridMin.t) {
					hasGridMin = true;
					epGridMin = gep;
				}
				if (!hasGridMax || tGrid > epGridMax.t) {
					hasGridMax = true;
					epGridMax = gep;
				}
			}
		}

		if (hasGridMin && hasGridMax && fabs (epGridMax.t - epGridMin.t) > 0.5) {
			pts.Push (epGridMin);
			pts.Push (epGridMax);
		} else {
			if (hasWallMin) pts.Push (epWallMin);
			if (hasWallMax) pts.Push (epWallMax);
		}

		// Choose offset near cfg.extOffsetMm (paper mm) avoiding existing/same-line parallel dims (R2 + R6)
		const double baseOff = inv.PaperMmToModel (static_cast<double> (cfg.extOffsetMm));
		const double antiOverlap = inv.PaperMmToModel (static_cast<double> (cfg.antiOverlapMm));
		const double baseNLine = nCanonExtFace + extSignInCanon * baseOff;
		const double minAllowed = nCanonExtFace + extSignInCanon * inv.PaperMmToModel (2.5);
		const double maxAllowed = nCanonExtFace + extSignInCanon * (baseOff + inv.PaperMmToModel (24.0));
		const double nLine = ResolveNonOverlappingLine (inv, ux, uy, nx, ny, baseNLine, extSignInCanon,
														minAllowed, maxAllowed, tMin, tMax, antiOverlap);
		CreateMasonryDimensionChain (inv, style, cfg, firstW.frame.wall, ux, uy, nLine, pts, stats, stats.extCreated);
	}
}

// =============================================================================
// Block B: Interior Pier Chains (Rules R3 & R4)
// =============================================================================

struct RowMember {
	bool		isWall = true;
	UInt32		index = 0;
	double		tMin = 0.0;
	double		tMax = 0.0;
	double		nMin = 0.0;
	double		nMax = 0.0;
};

static double MeasureClearanceToParallelWalls (const MasonryInventory& inv,
											   double ux, double uy,
											   double nx, double ny,
											   double nFace, double sideSign,
											   double tMin, double tMax,
											   const GS::HashSet<API_Guid>& rowGuids)
{
	double bestGap = 1e9;
	for (const auto& w : inv.walls) {
		if (rowGuids.Contains (w.frame.wall.header.guid))
			continue;
		const double cross = fabs (w.frame.ux * uy - w.frame.uy * ux);
		if (cross > 0.05) // not parallel
			continue;

		double wTMin = 1e30, wTMax = -1e30;
		double wNMin = 1e30, wNMax = -1e30;
		for (int k = 0; k < 4; k++) {
			const double t = w.corners[k].x * ux + w.corners[k].y * uy;
			const double n = w.corners[k].x * nx + w.corners[k].y * ny;
			if (t < wTMin) wTMin = t;
			if (t > wTMax) wTMax = t;
			if (n < wNMin) wNMin = n;
			if (n > wNMax) wNMax = n;
		}
		if (wTMax < tMin + 0.05 || wTMin > tMax - 0.05)
			continue;

		const double wallSpanN = (sideSign > 0.0) ? (wNMin - nFace) : (nFace - wNMax);
		if (wallSpanN > 0.01 && wallSpanN < bestGap)
			bestGap = wallSpanN;
	}
	return bestGap;
}

static void BuildInteriorPierChains (MasonryInventory& inv, const MasonryDimStyle& style,
									 const MasonryDimSettings& cfg, MasonryStats& stats)
{
	struct RowCluster {
		double				ux, uy;
		double				nx, ny;
		double				nRefFace;
		double				nMin;
		double				nMax;
		GS::Array<RowMember> members;
	};

	GS::HashSet<API_Guid> assignedWalls;
	GS::Array<RowCluster> clusters;

	// Cluster interior walls only (exterior walls already get a single exterior chain in R2)
	GS::Array<UInt32> wallOrder;
	for (UInt32 wi = 0; wi < inv.walls.GetSize (); wi++) {
		if (inv.walls[wi].inScope && !inv.walls[wi].isExterior)
			wallOrder.Push (wi);
	}
	for (UInt32 i = 0; i < wallOrder.GetSize (); i++) {
		for (UInt32 j = i + 1; j < wallOrder.GetSize (); j++) {
			if (inv.walls[wallOrder[j]].frame.L > inv.walls[wallOrder[i]].frame.L) {
				UInt32 tmp = wallOrder[i]; wallOrder[i] = wallOrder[j]; wallOrder[j] = tmp;
			}
		}
	}

	for (UInt32 wi : wallOrder) {
		const MasonryWallData& wd = inv.walls[wi];
		if (assignedWalls.Contains (wd.frame.wall.header.guid))
			continue;

		double ux = 1.0, uy = 0.0;
		CanonicalDir (wd.frame.ux, wd.frame.uy, ux, uy);
		const double nx = -uy;
		const double ny = ux;

		double tMin = 1e30, tMax = -1e30, nMin = 1e30, nMax = -1e30;
		for (int k = 0; k < 4; k++) {
			const double t = wd.corners[k].x * ux + wd.corners[k].y * uy;
			const double n = wd.corners[k].x * nx + wd.corners[k].y * ny;
			if (t < tMin) tMin = t;
			if (t > tMax) tMax = t;
			if (n < nMin) nMin = n;
			if (n > nMax) nMax = n;
		}

		Int32 bestCluster = -1;
		for (UInt32 ci = 0; ci < clusters.GetSize (); ci++) {
			const double cross = fabs (clusters[ci].ux * uy - clusters[ci].uy * ux);
			if (cross > 0.0087) // > 0.5 deg
				continue;
			const bool faceClose = (fabs (clusters[ci].nRefFace - nMin) <= 0.06 || fabs (clusters[ci].nRefFace - nMax) <= 0.06);
			bool memberOverlap = false;
			if (!faceClose) {
				// Only merge by thickness overlap if it truly overlaps an existing member in BOTH t and n
				for (const auto& m : clusters[ci].members) {
					const double ovT = ((tMax < m.tMax) ? tMax : m.tMax) - ((tMin > m.tMin) ? tMin : m.tMin);
					if (ovT > 0.10 && nMax >= m.nMin - 0.03 && nMin <= m.nMax + 0.03) {
						memberOverlap = true;
						break;
					}
				}
			}
			if (faceClose || memberOverlap) {
				bestCluster = (Int32) ci;
				break;
			}
		}

		RowMember rm;
		rm.isWall = true;
		rm.index = wi;
		rm.tMin = tMin;
		rm.tMax = tMax;
		rm.nMin = nMin;
		rm.nMax = nMax;

		if (bestCluster >= 0) {
			RowCluster& cl = clusters[(UInt32) bestCluster];
			if (nMin < cl.nMin) cl.nMin = nMin;
			if (nMax > cl.nMax) cl.nMax = nMax;
			cl.members.Push (rm);
		} else {
			RowCluster cl;
			cl.ux = ux;
			cl.uy = uy;
			cl.nx = nx;
			cl.ny = ny;
			cl.nRefFace = nMin;
			cl.nMin = nMin;
			cl.nMax = nMax;
			cl.members.Push (rm);
			clusters.Push (cl);
		}
		assignedWalls.Add (wd.frame.wall.header.guid);
	}

	// Attach aligned rectangular columns into matching wall clusters (unless skipped)
	if (cfg.columnMode != ColModeSkip) {
		for (UInt32 ci = 0; ci < inv.cols.GetSize (); ci++) {
			const MasonryColData& cd = inv.cols[ci];
			if (!cd.inScope || !cd.isRect)
				continue;
			for (auto& cl : clusters) {
				double tMin = 1e30, tMax = -1e30, nMin = 1e30, nMax = -1e30;
				for (int k = 0; k < 4; k++) {
					const double t = cd.corners[k].x * cl.ux + cd.corners[k].y * cl.uy;
					const double n = cd.corners[k].x * cl.nx + cd.corners[k].y * cl.ny;
					if (t < tMin) tMin = t;
					if (t > tMax) tMax = t;
					if (n < nMin) nMin = n;
					if (n > nMax) nMax = n;
				}
				if (fabs (cl.nRefFace - nMin) <= 0.06 || fabs (cl.nRefFace - nMax) <= 0.06 ||
					(nMax >= cl.nMin - 0.03 && nMin <= cl.nMax + 0.03))
				{
					RowMember rm;
					rm.isWall = false;
					rm.index = ci;
					rm.tMin = tMin;
					rm.tMax = tMax;
					rm.nMin = nMin;
					rm.nMax = nMax;
					cl.members.Push (rm);
					break;
				}
			}
		}
	}

	// Process each cluster -> split by gaps > 2.5 m -> classify & split segments
	for (auto& cl : clusters) {
		for (UInt32 i = 0; i < cl.members.GetSize (); i++) {
			for (UInt32 j = i + 1; j < cl.members.GetSize (); j++) {
				if (cl.members[j].tMin < cl.members[i].tMin) {
					RowMember tmp = cl.members[i]; cl.members[i] = cl.members[j]; cl.members[j] = tmp;
				}
			}
		}

		// Split into contiguous sub-chains where gap <= 2.5 m
		GS::Array<GS::Array<RowMember>> subChains;
		for (const auto& rm : cl.members) {
			if (subChains.IsEmpty ()) {
				GS::Array<RowMember> sc;
				sc.Push (rm);
				subChains.Push (sc);
			} else {
				GS::Array<RowMember>& cur = subChains[subChains.GetSize () - 1];
				double curTMax = -1e30;
				for (const auto& m : cur) {
					if (m.tMax > curTMax) curTMax = m.tMax;
				}
				if (rm.tMin - curTMax > 2.5) {
					GS::Array<RowMember> sc;
					sc.Push (rm);
					subChains.Push (sc);
				} else {
					cur.Push (rm);
				}
			}
		}

		for (const auto& sc : subChains) {
			double scTMin = 1e30, scTMax = -1e30;
			double scNMin = 1e30, scNMax = -1e30;
			GS::HashSet<API_Guid> rowGuids;
			const API_Element* layerRefElem = nullptr;

			for (const auto& m : sc) {
				if (m.tMin < scTMin) scTMin = m.tMin;
				if (m.tMax > scTMax) scTMax = m.tMax;
				if (m.nMin < scNMin) scNMin = m.nMin;
				if (m.nMax > scNMax) scNMax = m.nMax;
				if (m.isWall) {
					const MasonryWallData& wd = inv.walls[m.index];
					rowGuids.Add (wd.frame.wall.header.guid);
					if (layerRefElem == nullptr)
						layerRefElem = &wd.frame.wall;
				} else {
					rowGuids.Add (inv.cols[m.index].col.header.guid);
					if (layerRefElem == nullptr)
						layerRefElem = &inv.cols[m.index].col;
				}
			}
			if (layerRefElem == nullptr || (scTMax - scTMin) < 0.05)
				continue;

			// Choose side (+1 vs -1 along cl.nx, cl.ny)
			double gapPlus = MeasureClearanceToParallelWalls (inv, cl.ux, cl.uy, cl.nx, cl.ny, scNMax, 1.0, scTMin, scTMax, rowGuids);
			double gapMinus = MeasureClearanceToParallelWalls (inv, cl.ux, cl.uy, cl.nx, cl.ny, scNMin, -1.0, scTMin, scTMax, rowGuids);

			// Count crossing perpendicular walls protruding on each side
			UInt32 crossPlus = 0, crossMinus = 0;
			struct CrossingWallInfo {
				const MasonryWallData*	w;
				double					fMin;
				double					fMax;
				MasonryDimEndpoint		epMin;
				MasonryDimEndpoint		epMax;
			};
			GS::Array<CrossingWallInfo> crossingWalls;

			for (UInt32 wi = 0; wi < inv.walls.GetSize (); wi++) {
				const MasonryWallData& cw = inv.walls[wi];
				if (rowGuids.Contains (cw.frame.wall.header.guid))
					continue;
				const double cross = fabs (cw.frame.ux * cl.uy - cw.frame.uy * cl.ux);
				if (cross < 0.05)
					continue;

				double cwTMin = 1e30, cwTMax = -1e30, cwNMin = 1e30, cwNMax = -1e30;
				for (int k = 0; k < 4; k++) {
					const double t = cw.corners[k].x * cl.ux + cw.corners[k].y * cl.uy;
					const double n = cw.corners[k].x * cl.nx + cw.corners[k].y * cl.ny;
					if (t < cwTMin) cwTMin = t;
					if (t > cwTMax) cwTMax = t;
					if (n < cwNMin) cwNMin = n;
					if (n > cwNMax) cwNMax = n;
				}
				if (cwTMax < scTMin - 0.015 || cwTMin > scTMax + 0.015)
					continue;
				if (cwNMax < scNMin - 0.015 || cwNMin > scNMax + 0.015)
					continue;

				if (cwNMax > scNMax + 0.05) crossPlus++;
				if (cwNMin < scNMin - 0.05) crossMinus++;

				// Compute intersection of crossing wall's two long faces with cluster center line
				const double nMid = 0.5 * (scNMin + scNMax);
				const PC_LocalPt2D fA[2] = {
					{ (cw.corners[0].x * cl.ux + cw.corners[0].y * cl.uy), (cw.corners[0].x * cl.nx + cw.corners[0].y * cl.ny) },
					{ (cw.corners[3].x * cl.ux + cw.corners[3].y * cl.uy), (cw.corners[3].x * cl.nx + cw.corners[3].y * cl.ny) }
				};
				const PC_LocalPt2D fB[2] = {
					{ (cw.corners[1].x * cl.ux + cw.corners[1].y * cl.uy), (cw.corners[1].x * cl.nx + cw.corners[1].y * cl.ny) },
					{ (cw.corners[2].x * cl.ux + cw.corners[2].y * cl.uy), (cw.corners[2].x * cl.nx + cw.corners[2].y * cl.ny) }
				};
				const Int32 fIdx[2] = { cw.idxOut, cw.idxIn };

				MasonryDimEndpoint eps[2];
				bool validPair = true;
				for (int fi = 0; fi < 2; fi++) {
					const double dn = fB[fi].n - fA[fi].n;
					double tHit = 0.0;
					if (fabs (dn) > 1e-6) {
						const double r = (nMid - fA[fi].n) / dn;
						if (r < -0.05 || r > 1.05) {
							validPair = false;
							break;
						}
						tHit = fA[fi].s + (fB[fi].s - fA[fi].s) * r;
					} else {
						validPair = false;
						break;
					}
					eps[fi].t = tHit;
					eps[fi].coord = { cl.ux * tHit + cl.nx * nMid, cl.uy * tHit + cl.ny * nMid };
					eps[fi].elemType = API_ElemType (API_WallID);
					eps[fi].elemGuid = cw.frame.wall.header.guid;
					eps[fi].isLine = true;
					eps[fi].special = 0;
					eps[fi].inIndex = fIdx[fi];
					eps[fi].associative = cw.idxVerified && (fabs (cw.frame.ux * cl.ux + cw.frame.uy * cl.uy) <= 0.0087);
					eps[fi].priority = 1;
				}
				if (validPair) {
					CrossingWallInfo cwi = {};
					cwi.w = &cw;
					if (eps[0].t <= eps[1].t) {
						cwi.fMin = eps[0].t; cwi.fMax = eps[1].t;
						cwi.epMin = eps[0]; cwi.epMax = eps[1];
					} else {
						cwi.fMin = eps[1].t; cwi.fMax = eps[0].t;
						cwi.epMin = eps[1]; cwi.epMax = eps[0];
					}
					crossingWalls.Push (cwi);
				}
			}

			// Determine preferred side (paper-space offsets converted by drawingScale)
			const double targetIntOff = inv.PaperMmToModel (static_cast<double> (cfg.intOffsetMm));
			const double doubleIntOff = 2.0 * targetIntOff;
			const double minWallGap = inv.PaperMmToModel (static_cast<double> (cfg.minWallGapMm));
			const double antiOverlap = inv.PaperMmToModel (static_cast<double> (cfg.antiOverlapMm));
			const double sameLineTol = inv.PaperMmToModel (2.2);

			double chosenSign = -1.0;
			{
				const double offPlus = (gapPlus < doubleIntOff) ? (0.5 * gapPlus) : targetIntOff;
				const double offMinus = (gapMinus < doubleIntOff) ? (0.5 * gapMinus) : targetIntOff;
				const bool okPlus = (gapPlus >= minWallGap) && !PointInsideAnyWall (
					cl.ux * 0.5 * (scTMin + scTMax) + cl.nx * (scNMax + offPlus),
					cl.uy * 0.5 * (scTMin + scTMax) + cl.ny * (scNMax + offPlus), inv);
				const bool okMinus = (gapMinus >= minWallGap) && !PointInsideAnyWall (
					cl.ux * 0.5 * (scTMin + scTMax) + cl.nx * (scNMin - offMinus),
					cl.uy * 0.5 * (scTMin + scTMax) + cl.ny * (scNMin - offMinus), inv);

				if (okPlus && !okMinus) {
					chosenSign = 1.0;
				} else if (okMinus && !okPlus) {
					chosenSign = -1.0;
				} else if (okPlus && okMinus) {
					const bool plusExterior = (gapPlus > 50.0);
					const bool minusExterior = (gapMinus > 50.0);
					const UInt32 samePlus = CountSameLineCollisions (inv.existingDims, cl.ux, cl.uy, scNMax + offPlus, scTMin, scTMax, sameLineTol);
					const UInt32 sameMinus = CountSameLineCollisions (inv.existingDims, cl.ux, cl.uy, scNMin - offMinus, scTMin, scTMax, sameLineTol);
					const UInt32 confPlus = (antiOverlap > 1e-4)
						? CountParallelConflicts (inv.existingDims, cl.ux, cl.uy, scNMax + offPlus, scTMin, scTMax, antiOverlap)
						: 0;
					const UInt32 confMinus = (antiOverlap > 1e-4)
						? CountParallelConflicts (inv.existingDims, cl.ux, cl.uy, scNMin - offMinus, scTMin, scTMax, antiOverlap)
						: 0;
					if (plusExterior != minusExterior)
						chosenSign = plusExterior ? -1.0 : 1.0; // stay inside building, never outside
					else if (sameMinus != samePlus)
						chosenSign = (sameMinus < samePlus) ? -1.0 : 1.0;
					else if (confMinus != confPlus)
						chosenSign = (confMinus < confPlus) ? -1.0 : 1.0;
					else if (crossMinus != crossPlus)
						chosenSign = (crossMinus < crossPlus) ? -1.0 : 1.0;
					else
						chosenSign = (gapMinus >= gapPlus) ? -1.0 : 1.0;
				} else {
					GS::UniString msg = Utf8Str ("Внутренний ряд (зазор < ");
					PC_AppendNumber (msg, cfg.minWallGapMm);
					msg.Append (Utf8Str (" мм бум. с обеих сторон, длина "));
					msg.Append (PC_FormatMm ((scTMax - scTMin) * 1000.0));
					msg.Append (Utf8Str (" мм)"));
					stats.skippedDetails.Push (msg);
					continue;
				}
			}

			const double chosenGap = (chosenSign > 0.0) ? gapPlus : gapMinus;
			if (chosenGap < minWallGap) {
				GS::UniString msg = Utf8Str ("Внутренний ряд (зазор ");
				msg.Append (PC_FormatMm (chosenGap * 1000.0));
				msg.Append (Utf8Str (" мм < "));
				PC_AppendNumber (msg, cfg.minWallGapMm);
				msg.Append (Utf8Str (" мм бум.)"));
				stats.skippedDetails.Push (msg);
				continue;
			}
			const double chosenOffset = (chosenGap < doubleIntOff) ? (chosenGap * 0.5) : targetIntOff;
			const double nFace = (chosenSign > 0.0) ? scNMax : scNMin;
			const double baseNLine = nFace + chosenSign * chosenOffset;
			const double minWallClear = inv.PaperMmToModel (1.5);
			const double maxShiftLimit = targetIntOff + inv.PaperMmToModel (5.5);
			const double maxReach = (chosenGap - minWallClear < maxShiftLimit) ? (chosenGap - minWallClear) : maxShiftLimit;
			const double minAllowedN = nFace + chosenSign * minWallClear;
			const double maxAllowedN = nFace + chosenSign * ((maxReach > minWallClear) ? maxReach : minWallClear);
			const double nLine = ResolveNonOverlappingLine (inv, cl.ux, cl.uy, cl.nx, cl.ny, baseNLine, chosenSign,
															minAllowedN, maxAllowedN, scTMin, scTMax, antiOverlap);

			// Gather all witness points and forbidden intervals (R3)
			GS::Array<MasonryDimEndpoint> pts;
			GS::Array<std::pair<double, double>> forbiddenSpans;

			for (const auto& cwi : crossingWalls) {
				pts.Push (cwi.epMin);
				pts.Push (cwi.epMax);
				if (cwi.fMax - cwi.fMin > 0.002 && cwi.fMax - cwi.fMin <= 1.20)
					forbiddenSpans.Push (std::make_pair (cwi.fMin, cwi.fMax));
			}

			for (const auto& m : sc) {
				if (m.isWall) {
					const MasonryWallData& wd = inv.walls[m.index];
					const double nWallMid = 0.5 * (wd.frame.nMin + wd.frame.nMax);
					const API_Coord cBeg = wd.frame.FromLocal (0.0, nWallMid);
					const API_Coord cEnd = wd.frame.FromLocal (wd.frame.L, nWallMid);
					pts.Push ({ cBeg.x * cl.ux + cBeg.y * cl.uy, cBeg, API_ElemType (API_WallID), wd.frame.wall.header.guid, false, 0, 0, false, 0 });
					pts.Push ({ cEnd.x * cl.ux + cEnd.y * cl.uy, cEnd, API_ElemType (API_WallID), wd.frame.wall.header.guid, false, 0, 0, false, 0 });

					for (const auto& op : wd.openings) {
						MasonryDimEndpoint epL = {};
						epL.t = op.coordL.x * cl.ux + op.coordL.y * cl.uy;
						epL.coord = op.coordL;
						epL.elemType = API_ElemType (op.elemType);
						epL.elemGuid = op.guid;
						epL.isLine = false;
						epL.special = op.hasHsL ? 1 : 0;
						epL.inIndex = op.idxL;
						epL.associative = op.hasHsL;
						epL.priority = 3;
						pts.Push (epL);

						MasonryDimEndpoint epR = {};
						epR.t = op.coordR.x * cl.ux + op.coordR.y * cl.uy;
						epR.coord = op.coordR;
						epR.elemType = API_ElemType (op.elemType);
						epR.elemGuid = op.guid;
						epR.isLine = false;
						epR.special = op.hasHsR ? 1 : 0;
						epR.inIndex = op.idxR;
						epR.associative = op.hasHsR;
						epR.priority = 3;
						pts.Push (epR);

						if (op.elemType == API_DoorID || op.elemType == API_OpeningID) {
							const double oMin = (epL.t < epR.t) ? epL.t : epR.t;
							const double oMax = (epL.t > epR.t) ? epL.t : epR.t;
							if (oMax - oMin > 0.002)
								forbiddenSpans.Push (std::make_pair (oMin, oMax));
						}
					}
				} else {
					const MasonryColData& cd = inv.cols[m.index];
					if (cfg.columnMode == ColModeExtremeHotspots || cfg.columnMode == ColModeBoth) {
						double minT = 1e30, maxT = -1e30;
						int minK = 0, maxK = 0;
						for (int k = 0; k < 4; k++) {
							const double t = cd.corners[k].x * cl.ux + cd.corners[k].y * cl.uy;
							if (t < minT) { minT = t; minK = k; }
							if (t > maxT) { maxT = t; maxK = k; }
						}
						const int picks[2] = { minK, maxK };
						for (int pi = 0; pi < 2; pi++) {
							const int k = picks[pi];
							const API_Neig& neig = cd.cornerNeigs[k];
							const bool isAssocCorner = cd.cornerAssoc[k] && neig.inIndex > 0;
							pts.Push ({
								cd.corners[k].x * cl.ux + cd.corners[k].y * cl.uy,
								cd.corners[k],
								API_ElemType (API_ColumnID),
								cd.col.header.guid,
								false,
								1, // special=1 -> column corner hotspot (sp1: in1..in4), NOT center
								neig.inIndex,
								isAssocCorner,
								1
							});
						}
					}
					if (cfg.columnMode == ColModeCenterHotspot || cfg.columnMode == ColModeBoth) {
						pts.Push ({
							cd.center.x * cl.ux + cd.center.y * cl.uy,
							cd.center,
							API_ElemType (API_ColumnID),
							cd.col.header.guid,
							false,
							0, // special=0, inIndex=0 -> column center hotspot
							0,
							true,
							1
						});
					}
				}
			}

			const double minSegM = static_cast<double> (cfg.minDimValueMm) * 0.001;
			SortAndDeduplicateEndpoints (pts, minSegM);
			if (pts.GetSize () < 2)
				continue;

			// Break chain on forbidden spans (doors & perpendicular wall thicknesses) and tiny segments
			auto isForbiddenSegment = [&] (double tA, double tB) -> bool {
				const double segLen = tB - tA;
				if (segLen < ((minSegM > 0.002) ? minSegM : 0.002))
					return true;
				if (!cfg.breakOnDoorsAndWalls)
					return false;
				const double mid = 0.5 * (tA + tB);
				for (const auto& fs : forbiddenSpans) {
					if (mid > fs.first + 0.002 && mid < fs.second - 0.002)
						return true;
					if (fabs (tA - fs.first) < 0.005 && fabs (tB - fs.second) < 0.005)
						return true;
				}
				return false;
			};

			GS::Array<MasonryDimEndpoint> currentRun;
			currentRun.Push (pts[0]);
			for (UInt32 i = 1; i < pts.GetSize (); i++) {
				if (isForbiddenSegment (pts[i - 1].t, pts[i].t)) {
					if (currentRun.GetSize () >= 2)
						CreateMasonryDimensionChain (inv, style, cfg, *layerRefElem, cl.ux, cl.uy, nLine, currentRun, stats, stats.intCreated);
					currentRun.Clear ();
				}
				currentRun.Push (pts[i]);
			}
			if (currentRun.GetSize () >= 2)
				CreateMasonryDimensionChain (inv, style, cfg, *layerRefElem, cl.ux, cl.uy, nLine, currentRun, stats, stats.intCreated);
		}
	}
}

// =============================================================================
// Block C: Room Overall H + V Dimensions (Rule R5)
// =============================================================================

struct BoundFaceMatch {
	bool					found = false;
	double					coord = 0.0;
	const MasonryWallData*	wall = nullptr;
	Int32					inIndex = 11;
	API_Coord				witnessPt = {};
	double					dist = 1e30;
};

static BoundFaceMatch FindEnclosingWallFace (const MasonryInventory& inv,
											  bool horizontalChain, // true = vertical walls (left/right), false = horizontal walls (bottom/top)
											  double targetCoord,
											  double spanMin, double spanMax,
											  double tol)
{
	BoundFaceMatch best;
	double bestOvLen = -1.0;
	const double spanLen = spanMax - spanMin;
	if (spanLen < 1e-3)
		return best;

	for (const auto& wd : inv.walls) {
		const bool wallIsVertical = fabs (wd.frame.ux) <= 0.02;
		const bool wallIsHoriz = fabs (wd.frame.uy) <= 0.02;
		if (horizontalChain && !wallIsVertical)
			continue;
		if (!horizontalChain && !wallIsHoriz)
			continue;

		double wSpanMin = 1e30, wSpanMax = -1e30;
		for (int k = 0; k < 4; k++) {
			const double v = horizontalChain ? wd.corners[k].y : wd.corners[k].x;
			if (v < wSpanMin) wSpanMin = v;
			if (v > wSpanMax) wSpanMax = v;
		}
		const double ovLow = (wSpanMin > spanMin) ? wSpanMin : spanMin;
		const double ovHigh = (wSpanMax < spanMax) ? wSpanMax : spanMax;
		const double ovLen = ovHigh - ovLow;
		if (ovLen < 0.25 * spanLen && ovLen < 0.30)
			continue;

		const double faceN[2] = { wd.frame.nOut, wd.frame.nInBeg };
		const Int32 faceIdx[2] = { wd.idxOut, wd.idxIn };
		for (int fi = 0; fi < 2; fi++) {
			const API_Coord cMid = wd.frame.FromLocal (0.5 * wd.frame.L, faceN[fi]);
			const double fc = horizontalChain ? cMid.x : cMid.y;
			const double d = fabs (fc - targetCoord);
			if (d <= tol && (d < best.dist - 0.005 || (fabs (d - best.dist) <= 0.005 && ovLen > bestOvLen))) {
				best.found = true;
				best.dist = d;
				bestOvLen = ovLen;
				best.coord = fc;
				best.wall = &wd;
				best.inIndex = faceIdx[fi];
				best.witnessPt = horizontalChain
					? API_Coord { fc, 0.5 * (ovLow + ovHigh) }
					: API_Coord { 0.5 * (ovLow + ovHigh), fc };
			}
		}
	}
	return best;
}

static void SortAndMergeCoords (GS::Array<double>& vals, double mergeTol)
{
	const UInt32 n = vals.GetSize ();
	for (UInt32 i = 0; i < n; i++) {
		for (UInt32 j = i + 1; j < n; j++) {
			if (vals[j] < vals[i]) {
				const double tmp = vals[i];
				vals[i] = vals[j];
				vals[j] = tmp;
			}
		}
	}

	GS::Array<double> merged;
	for (UInt32 i = 0; i < n; i++) {
		if (merged.IsEmpty () || fabs (vals[i] - merged[merged.GetSize () - 1]) > mergeTol)
			merged.Push (vals[i]);
	}
	vals = merged;
}

static void BuildRoomOverallDimensions (MasonryInventory& inv, const MasonryDimStyle& style,
										const MasonryDimSettings& cfg, MasonryStats& stats)
{
	if (!inv.hasBBox || inv.walls.GetSize () < 4) {
		stats.skippedDetails.Push (Utf8Str ("Недостаточно стен для определения замкнутых помещений — общие размеры не созданы"));
		return;
	}

	const double minRoomM = static_cast<double> (cfg.minRoomSizeMm) * 0.001;
	const double roomOffM = inv.PaperMmToModel (static_cast<double> (cfg.roomOffsetMm));
	const double antiOverlap = inv.PaperMmToModel (static_cast<double> (cfg.antiOverlapMm));
	const double roomStepM = inv.PaperMmToModel (3.5);
	const double roomMinMargin = inv.PaperMmToModel (1.5);
	const double sameLineTol = inv.PaperMmToModel (2.2);

	// 1. Collect grid lines from vertical & horizontal wall faces + outer margin
	GS::Array<double> xs;
	GS::Array<double> ys;
	xs.Push (inv.bMinX - 2.0);
	xs.Push (inv.bMaxX + 2.0);
	ys.Push (inv.bMinY - 2.0);
	ys.Push (inv.bMaxY + 2.0);

	struct WallAABB {
		double minX, maxX, minY, maxY;
		bool   isAxisAligned;
	};
	GS::Array<WallAABB> wallBoxes;
	wallBoxes.SetCapacity (inv.walls.GetSize ());

	for (const auto& wd : inv.walls) {
		WallAABB wb = { 1e30, -1e30, 1e30, -1e30, false };
		for (int k = 0; k < 4; k++) {
			if (wd.corners[k].x < wb.minX) wb.minX = wd.corners[k].x;
			if (wd.corners[k].x > wb.maxX) wb.maxX = wd.corners[k].x;
			if (wd.corners[k].y < wb.minY) wb.minY = wd.corners[k].y;
			if (wd.corners[k].y > wb.maxY) wb.maxY = wd.corners[k].y;
		}
		const bool isVert = fabs (wd.frame.ux) <= 0.02;
		const bool isHoriz = fabs (wd.frame.uy) <= 0.02;
		wb.isAxisAligned = isVert || isHoriz;
		wallBoxes.Push (wb);

		if (isVert) {
			xs.Push (wb.minX);
			xs.Push (wb.maxX);
		} else if (isHoriz) {
			ys.Push (wb.minY);
			ys.Push (wb.maxY);
		}
	}

	SortAndMergeCoords (xs, 0.02);
	SortAndMergeCoords (ys, 0.02);
	if (xs.GetSize () < 3 || ys.GetSize () < 3)
		return;

	const UInt32 nxCells = xs.GetSize () - 1;
	const UInt32 nyCells = ys.GetSize () - 1;
	const UInt32 totalCells = nxCells * nyCells;

	// Cell states: 0 = open, 1 = solid wall/obstacle, 2 = exterior, >= 3 = room component ID
	GS::Array<Int32> cellState;
	cellState.SetSize (totalCells);
	for (UInt32 i = 0; i < totalCells; i++)
		cellState[i] = 0;

	GS::Array<double> cxArr;
	cxArr.SetSize (nxCells);
	for (UInt32 ix = 0; ix < nxCells; ix++)
		cxArr[ix] = 0.5 * (xs[ix] + xs[ix + 1]);

	GS::Array<double> cyArr;
	cyArr.SetSize (nyCells);
	for (UInt32 iy = 0; iy < nyCells; iy++)
		cyArr[iy] = 0.5 * (ys[iy] + ys[iy + 1]);

	// 2. Mark cells inside walls & obstacles as solid (1) using AABB bounds
	for (UInt32 wi = 0; wi < inv.walls.GetSize (); wi++) {
		const MasonryWallData& wd = inv.walls[wi];
		const WallAABB& wb = wallBoxes[wi];
		for (UInt32 iy = 0; iy < nyCells; iy++) {
			if (cyArr[iy] < wb.minY - 0.01 || cyArr[iy] > wb.maxY + 0.01)
				continue;
			for (UInt32 ix = 0; ix < nxCells; ix++) {
				if (cxArr[ix] < wb.minX - 0.01 || cxArr[ix] > wb.maxX + 0.01)
					continue;
				const UInt32 idx = iy * nxCells + ix;
				if (cellState[idx] == 1)
					continue;
				const PC_LocalPt2D lp = wd.frame.ToLocal ({ cxArr[ix], cyArr[iy] });
				if (lp.s >= -0.005 && lp.s <= wd.frame.L + 0.005 &&
					lp.n >= wd.frame.nMin - 0.005 && lp.n <= wd.frame.nMax + 0.005)
				{
					cellState[idx] = 1;
				}
			}
		}
	}
	for (const auto& ob : inv.obstacles) {
		for (UInt32 iy = 0; iy < nyCells; iy++) {
			if (cyArr[iy] < ob.minY - 0.01 || cyArr[iy] > ob.maxY + 0.01)
				continue;
			for (UInt32 ix = 0; ix < nxCells; ix++) {
				if (cxArr[ix] < ob.minX - 0.01 || cxArr[ix] > ob.maxX + 0.01)
					continue;
				const UInt32 idx = iy * nxCells + ix;
				if (cellState[idx] == 1)
					continue;
				if (PointInWorldPoly (cxArr[ix], cyArr[iy], ob.pts))
					cellState[idx] = 1;
			}
		}
	}

	// Edge barrier test for thin/diagonal walls passing between adjacent cell centers
	auto edgeBlockedByWall = [&] (UInt32 ix0, UInt32 iy0, UInt32 ix1, UInt32 iy1) -> bool {
		const API_Coord pA = { cxArr[ix0], cyArr[iy0] };
		const API_Coord pB = { cxArr[ix1], cyArr[iy1] };
		const double eMinX = (pA.x < pB.x) ? pA.x : pB.x;
		const double eMaxX = (pA.x > pB.x) ? pA.x : pB.x;
		const double eMinY = (pA.y < pB.y) ? pA.y : pB.y;
		const double eMaxY = (pA.y > pB.y) ? pA.y : pB.y;

		for (UInt32 wi = 0; wi < inv.walls.GetSize (); wi++) {
			const WallAABB& wb = wallBoxes[wi];
			if (wb.maxX < eMinX - 0.01 || wb.minX > eMaxX + 0.01 ||
				wb.maxY < eMinY - 0.01 || wb.minY > eMaxY + 0.01)
				continue;
			const MasonryWallData& wd = inv.walls[wi];
			for (int k = 0; k < 4; k++) {
				double t = 0.0;
				if (SegmentsIntersect2D (pA, pB, wd.corners[k], wd.corners[(k + 1) % 4], t))
					return true;
			}
		}
		for (const auto& ob : inv.obstacles) {
			if (ob.maxX < eMinX - 0.01 || ob.minX > eMaxX + 0.01 ||
				ob.maxY < eMinY - 0.01 || ob.minY > eMaxY + 0.01)
				continue;
			if (RayHitsPoly (pA, pB, ob.pts))
				return true;
		}
		return false;
	};

	// 3. BFS flood-fill from outer border cell (0, 0) to mark all exterior cells as 2
	GS::Array<UInt32> queue;
	queue.SetCapacity (totalCells);
	if (cellState[0] == 0) {
		cellState[0] = 2;
		queue.Push (0);
	}
	const int dX[4] = { -1, 1, 0, 0 };
	const int dY[4] = { 0, 0, -1, 1 };

	UInt32 qHead = 0;
	while (qHead < queue.GetSize ()) {
		const UInt32 cur = queue[qHead++];
		const UInt32 ix = cur % nxCells;
		const UInt32 iy = cur / nxCells;
		for (int d = 0; d < 4; d++) {
			const Int32 nix = static_cast<Int32> (ix) + dX[d];
			const Int32 niy = static_cast<Int32> (iy) + dY[d];
			if (nix < 0 || nix >= static_cast<Int32> (nxCells) || niy < 0 || niy >= static_cast<Int32> (nyCells))
				continue;
			const UInt32 nIdx = static_cast<UInt32> (niy) * nxCells + static_cast<UInt32> (nix);
			if (cellState[nIdx] != 0)
				continue;
			if (edgeBlockedByWall (ix, iy, static_cast<UInt32> (nix), static_cast<UInt32> (niy)))
				continue;
			cellState[nIdx] = 2;
			queue.Push (nIdx);
		}
	}

	// 4. Collect interior rooms (connected components of remaining state-0 cells)
	struct RoomRect {
		double xMin, xMax, yMin, yMax;
		Int32  compId;
	};
	GS::Array<RoomRect> roomRects;

	Int32 nextCompId = 3;
	for (UInt32 startIdx = 0; startIdx < totalCells; startIdx++) {
		if (cellState[startIdx] != 0)
			continue;

		const Int32 compId = nextCompId++;
		queue.Clear ();
		cellState[startIdx] = compId;
		queue.Push (startIdx);

		UInt32 minIX = nxCells, maxIX = 0, minIY = nyCells, maxIY = 0;
		double compArea = 0.0;

		UInt32 head = 0;
		while (head < queue.GetSize ()) {
			const UInt32 cur = queue[head++];
			const UInt32 ix = cur % nxCells;
			const UInt32 iy = cur / nxCells;
			if (ix < minIX) minIX = ix;
			if (ix > maxIX) maxIX = ix;
			if (iy < minIY) minIY = iy;
			if (iy > maxIY) maxIY = iy;
			compArea += (xs[ix + 1] - xs[ix]) * (ys[iy + 1] - ys[iy]);

			for (int d = 0; d < 4; d++) {
				const Int32 nix = static_cast<Int32> (ix) + dX[d];
				const Int32 niy = static_cast<Int32> (iy) + dY[d];
				if (nix < 0 || nix >= static_cast<Int32> (nxCells) || niy < 0 || niy >= static_cast<Int32> (nyCells))
					continue;
				const UInt32 nIdx = static_cast<UInt32> (niy) * nxCells + static_cast<UInt32> (nix);
				if (cellState[nIdx] != 0)
					continue;
				if (edgeBlockedByWall (ix, iy, static_cast<UInt32> (nix), static_cast<UInt32> (niy)))
					continue;
				cellState[nIdx] = compId;
				queue.Push (nIdx);
			}
		}

		const double rXMin = xs[minIX];
		const double rXMax = xs[maxIX + 1];
		const double rYMin = ys[minIY];
		const double rYMax = ys[maxIY + 1];
		const double rW = rXMax - rXMin;
		const double rH = rYMax - rYMin;
		const double bboxArea = rW * rH;

		if (rW < minRoomM || rH < minRoomM || compArea < minRoomM * minRoomM * 0.5)
			continue;

		if (bboxArea > 1e-6 && (compArea / bboxArea) >= 0.85) {
			// Essentially rectangular room: use full enclosing bounds
			roomRects.Push ({ rXMin, rXMax, rYMin, rYMax, compId });
		} else {
			// L-shaped / T-shaped / open-passage space: decompose into maximal rectangles
			const UInt32 subNX = maxIX - minIX + 1;
			const UInt32 subNY = maxIY - minIY + 1;
			GS::Array<bool> avail;
			avail.SetSize (subNX * subNY);
			for (UInt32 sy = 0; sy < subNY; sy++) {
				for (UInt32 sx = 0; sx < subNX; sx++) {
					avail[sy * subNX + sx] = (cellState[(minIY + sy) * nxCells + (minIX + sx)] == compId);
				}
			}

			GS::Array<double> colH;
			GS::Array<Int32> startRow;
			GS::Array<UInt32> stk;
			colH.SetSize (subNX);
			startRow.SetSize (subNX);

			for (int iter = 0; iter < 16; iter++) {
				for (UInt32 sx = 0; sx < subNX; sx++) {
					colH[sx] = 0.0;
					startRow[sx] = -1;
				}
				double bestArea = 0.0;
				UInt32 bestCL = 0, bestCR = 0, bestR0 = 0, bestR1 = 0;

				for (UInt32 sy = 0; sy < subNY; sy++) {
					const double dy = ys[minIY + sy + 1] - ys[minIY + sy];
					for (UInt32 sx = 0; sx < subNX; sx++) {
						if (avail[sy * subNX + sx]) {
							if (colH[sx] <= 0.0)
								startRow[sx] = static_cast<Int32> (sy);
							colH[sx] += dy;
						} else {
							colH[sx] = 0.0;
							startRow[sx] = -1;
						}
					}

					stk.Clear ();
					for (UInt32 sx = 0; sx <= subNX; sx++) {
						const double curH = (sx < subNX) ? colH[sx] : 0.0;
						while (!stk.IsEmpty () && colH[stk[stk.GetSize () - 1]] > curH + 1e-6) {
							const UInt32 top = stk[stk.GetSize () - 1];
							stk.Pop ();
							const double h = colH[top];
							const UInt32 cL = stk.IsEmpty () ? 0 : (stk[stk.GetSize () - 1] + 1);
							const UInt32 cR = sx - 1;
							const double w = xs[minIX + cR + 1] - xs[minIX + cL];
							const double area = w * h;
							if (w >= minRoomM - 1e-3 && h >= minRoomM - 1e-3 && area > bestArea) {
								bestArea = area;
								bestCL = cL;
								bestCR = cR;
								bestR0 = static_cast<UInt32> (startRow[top]);
								bestR1 = sy;
							}
						}
						stk.Push (sx);
					}
				}

				if (bestArea <= 0.0)
					break;

				roomRects.Push ({
					xs[minIX + bestCL], xs[minIX + bestCR + 1],
					ys[minIY + bestR0], ys[minIY + bestR1 + 1],
					compId
				});

				for (UInt32 sy = bestR0; sy <= bestR1; sy++) {
					for (UInt32 sx = bestCL; sx <= bestCR; sx++)
						avail[sy * subNX + sx] = false;
				}
			}
		}
	}

	if (roomRects.IsEmpty ()) {
		stats.skippedDetails.Push (Utf8Str ("Замкнутые помещения по стенам не найдены — общие размеры помещений не созданы"));
		return;
	}

	// Helper: check if world point (x, y) lies inside a cell belonging to compId
	auto pointInComp = [&] (double x, double y, Int32 compId) -> bool {
		if (x < xs[0] || x > xs[nxCells] || y < ys[0] || y > ys[nyCells])
			return false;
		UInt32 ix = 0;
		while (ix + 1 < nxCells && xs[ix + 1] < x) ix++;
		UInt32 iy = 0;
		while (iy + 1 < nyCells && ys[iy + 1] < y) iy++;
		return cellState[iy * nxCells + ix] == compId;
	};

	// 5. Place H + V overall dimensions for each detected room rectangle
	for (const auto& rm : roomRects) {
		auto findPair = [&] (bool horiz, double cMin, double cMax, double sMin, double sMax,
							 BoundFaceMatch& outA, BoundFaceMatch& outB) -> bool
		{
			outA = FindEnclosingWallFace (inv, horiz, cMin, sMin, sMax, 0.15);
			outB = FindEnclosingWallFace (inv, horiz, cMax, sMin, sMax, 0.15);
			if (!outA.found)
				outA = FindEnclosingWallFace (inv, horiz, cMin, sMin, sMax, 0.45);
			if (!outB.found)
				outB = FindEnclosingWallFace (inv, horiz, cMax, sMin, sMax, 0.45);
			return outA.found && outB.found && fabs (outB.coord - outA.coord) >= minRoomM;
		};

		BoundFaceMatch leftW, rightW, botW, topW;
		const bool hasH = findPair (true, rm.xMin, rm.xMax, rm.yMin, rm.yMax, leftW, rightW);
		const bool hasV = findPair (false, rm.yMin, rm.yMax, rm.xMin, rm.xMax, botW, topW);

		if (!hasH && !hasV)
			continue;

		// In selection mode, only dimension rooms bounded by at least one selected wall
		if (inv.hasSelectionScope) {
			const bool anyInScope = (hasH && (leftW.wall->inScope || rightW.wall->inScope)) ||
									(hasV && (botW.wall->inScope || topW.wall->inScope));
			if (!anyInScope)
				continue;
		}

		if (hasH) {
			const double clearH = rm.yMax - rm.yMin;
			const double off = (clearH >= 2.0 * roomOffM + inv.PaperMmToModel (1.0)) ? roomOffM : (0.5 * clearH);
			const double midX = 0.5 * (leftW.coord + rightW.coord);
			const double yCands[7] = {
				rm.yMin + off,
				rm.yMax - off,
				0.5 * (rm.yMin + rm.yMax),
				rm.yMin + off + roomStepM,
				rm.yMax - off - roomStepM,
				rm.yMin + roomStepM,
				rm.yMax - roomStepM
			};

			bool foundLine = false;
			double yLine = yCands[0];
			double bestScore = 1e30;
			for (int ci = 0; ci < 7; ci++) {
				const double yc = yCands[ci];
				if (yc < rm.yMin + roomMinMargin || yc > rm.yMax - roomMinMargin)
					continue;
				if (!pointInComp (midX, yc, rm.compId) || PointInsideAnyWall (midX, yc, inv))
					continue;
				if (rightW.coord - leftW.coord > 0.20 &&
					SegmentCrossesAnyWall ({ leftW.coord + 0.05, yc }, { rightW.coord - 0.05, yc }, inv))
					continue;
				const UInt32 sameHits = CountSameLineCollisions (inv.existingDims, 1.0, 0.0, yc, leftW.coord, rightW.coord, sameLineTol);
				const UInt32 antiHits = (antiOverlap > 1e-4)
					? CountParallelConflicts (inv.existingDims, 1.0, 0.0, yc, leftW.coord, rightW.coord, antiOverlap)
					: 0;
				const double score = static_cast<double> (sameHits) * 1000.0
								   + static_cast<double> (antiHits) * 10.0
								   + static_cast<double> (ci) * 0.1;
				if (score < bestScore) {
					bestScore = score;
					yLine = yc;
					foundLine = true;
					if (sameHits == 0 && antiHits == 0)
						break;
				}
			}

			if (foundLine) {
				GS::Array<MasonryDimEndpoint> pts;
				pts.Push ({ leftW.coord,  leftW.witnessPt,  API_ElemType (API_WallID), leftW.wall->frame.wall.header.guid,  true, 0, leftW.inIndex,  leftW.wall->idxVerified,  1 });
				pts.Push ({ rightW.coord, rightW.witnessPt, API_ElemType (API_WallID), rightW.wall->frame.wall.header.guid, true, 0, rightW.inIndex, rightW.wall->idxVerified, 1 });
				CreateMasonryDimensionChain (inv, style, cfg, leftW.wall->frame.wall, 1.0, 0.0, yLine, pts, stats, stats.roomCreated);
			}
		}

		if (hasV) {
			const double clearW = rm.xMax - rm.xMin;
			const double off = (clearW >= 2.0 * roomOffM + inv.PaperMmToModel (1.0)) ? roomOffM : (0.5 * clearW);
			const double midY = 0.5 * (botW.coord + topW.coord);
			const double xCands[7] = {
				rm.xMin + off,
				rm.xMax - off,
				0.5 * (rm.xMin + rm.xMax),
				rm.xMin + off + roomStepM,
				rm.xMax - off - roomStepM,
				rm.xMin + roomStepM,
				rm.xMax - roomStepM
			};

			// Note: for direction (0, 1), canonical normal is (-1, 0), so nLine = -xLine!
			bool foundLine = false;
			double xLine = xCands[0];
			double bestScore = 1e30;
			for (int ci = 0; ci < 7; ci++) {
				const double xc = xCands[ci];
				if (xc < rm.xMin + roomMinMargin || xc > rm.xMax - roomMinMargin)
					continue;
				if (!pointInComp (xc, midY, rm.compId) || PointInsideAnyWall (xc, midY, inv))
					continue;
				if (topW.coord - botW.coord > 0.20 &&
					SegmentCrossesAnyWall ({ xc, botW.coord + 0.05 }, { xc, topW.coord - 0.05 }, inv))
					continue;
				const UInt32 sameHits = CountSameLineCollisions (inv.existingDims, 0.0, 1.0, -xc, botW.coord, topW.coord, sameLineTol);
				const UInt32 antiHits = (antiOverlap > 1e-4)
					? CountParallelConflicts (inv.existingDims, 0.0, 1.0, -xc, botW.coord, topW.coord, antiOverlap)
					: 0;
				const double score = static_cast<double> (sameHits) * 1000.0
								   + static_cast<double> (antiHits) * 10.0
								   + static_cast<double> (ci) * 0.1;
				if (score < bestScore) {
					bestScore = score;
					xLine = xc;
					foundLine = true;
					if (sameHits == 0 && antiHits == 0)
						break;
				}
			}

			if (foundLine) {
				GS::Array<MasonryDimEndpoint> pts;
				pts.Push ({ botW.coord, botW.witnessPt, API_ElemType (API_WallID), botW.wall->frame.wall.header.guid, true, 0, botW.inIndex, botW.wall->idxVerified, 1 });
				pts.Push ({ topW.coord, topW.witnessPt, API_ElemType (API_WallID), topW.wall->frame.wall.header.guid, true, 0, topW.inIndex, topW.wall->idxVerified, 1 });
				CreateMasonryDimensionChain (inv, style, cfg, botW.wall->frame.wall, 0.0, 1.0, -xLine, pts, stats, stats.roomCreated);
			}
		}
	}
}

// =============================================================================
// Block D: Grid Axis Chains (All Axes + Extreme Axes)
// =============================================================================

static void BuildGridAxisChains (MasonryInventory& inv, const MasonryDimStyle& style,
								 const MasonryDimSettings& cfg, MasonryStats& stats)
{
	if (!cfg.doGridAll && !cfg.doGridOuter)
		return;

	if (inv.grids.GetSize () < 2) {
		stats.skippedDetails.Push (Utf8Str ("Оси сетки (Grid Element) на текущем этаже не найдены — цепочки по осям не созданы"));
		return;
	}

	struct GridFamily {
		double				axisUx, axisUy;
		GS::Array<UInt32>	indices;
	};

	GS::Array<GridFamily> families;
	for (UInt32 gi = 0; gi < inv.grids.GetSize (); gi++) {
		const MasonryGridAxis& ga = inv.grids[gi];
		Int32 foundFam = -1;
		for (UInt32 fi = 0; fi < families.GetSize (); fi++) {
			const double cross = fabs (families[fi].axisUx * ga.uy - families[fi].axisUy * ga.ux);
			if (cross <= 0.02) { // ~1.1 deg
				foundFam = (Int32) fi;
				break;
			}
		}
		if (foundFam >= 0) {
			families[(UInt32) foundFam].indices.Push (gi);
		} else {
			GridFamily gf = {};
			gf.axisUx = ga.ux;
			gf.axisUy = ga.uy;
			gf.indices.Push (gi);
			families.Push (gf);
		}
	}

	API_Element fallbackRef = {};
	if (!inv.walls.IsEmpty ()) {
		fallbackRef = inv.walls[0].frame.wall;
	} else {
		fallbackRef.header.guid = inv.grids[0].guid;
		ACAPI_Element_Get (&fallbackRef);
	}

	const double antiOverlap = inv.PaperMmToModel (static_cast<double> (cfg.antiOverlapMm));
	const double markerGapM = inv.PaperMmToModel (2.5); // 2-3 mm on paper from marker circle edge
	const double minTierStep = inv.PaperMmToModel (6.0);
	const double tierStep = (antiOverlap >= minTierStep) ? antiOverlap : minTierStep;

	for (const auto& fam : families) {
		if (fam.indices.GetSize () < 2)
			continue;

		// Dimension runs perpendicular to the grid axes
		double dimUx = 1.0, dimUy = 0.0;
		CanonicalDir (-fam.axisUy, fam.axisUx, dimUx, dimUy);
		const double dimNx = -dimUy;
		const double dimNy = dimUx;

		// Building wall envelope along (dimNx, dimNy)
		double bNMin = 1e30, bNMax = -1e30;
		for (const auto& w : inv.walls) {
			for (int k = 0; k < 4; k++) {
				const double n = w.corners[k].x * dimNx + w.corners[k].y * dimNy;
				if (n < bNMin) bNMin = n;
				if (n > bNMax) bNMax = n;
			}
		}

		// Determine which end(s) of this grid family have markers
		double gNMin = 1e30, gNMax = -1e30;
		UInt32 markersAtMin = 0, markersAtMax = 0;
		for (UInt32 gi : fam.indices) {
			const MasonryGridAxis& ga = inv.grids[gi];
			const double n0 = ga.p0.x * dimNx + ga.p0.y * dimNy;
			const double n1 = ga.p1.x * dimNx + ga.p1.y * dimNy;
			const double minN = (n0 < n1) ? n0 : n1;
			const double maxN = (n0 > n1) ? n0 : n1;
			if (minN < gNMin) gNMin = minN;
			if (maxN > gNMax) gNMax = maxN;

			if (ga.markerInfoKnown) {
				const bool minHasM = (n0 <= n1) ? ga.hasMarker0 : ga.hasMarker1;
				const bool maxHasM = (n0 <= n1) ? ga.hasMarker1 : ga.hasMarker0;
				if (minHasM) markersAtMin++;
				if (maxHasM) markersAtMax++;
			}
		}

		GS::Array<double> activeSides;
		if (markersAtMin > 0 || markersAtMax > 0) {
			if (markersAtMin > 0) activeSides.Push (-1.0);
			if (markersAtMax > 0) activeSides.Push (1.0);
		} else {
			// Fallback if neither GDL params nor hotspot density revealed markers:
			// pick the side protruding further from the building envelope
			if (bNMin <= bNMax) {
				const double extMin = bNMin - gNMin;
				const double extMax = gNMax - bNMax;
				if (extMin >= extMax && extMin > inv.PaperMmToModel (3.0))
					activeSides.Push (-1.0);
				else if (extMax > inv.PaperMmToModel (3.0))
					activeSides.Push (1.0);
			}
			if (activeSides.IsEmpty ())
				activeSides.Push (-1.0);
		}

		for (double sideSign : activeSides) {
			// Collect endpoints at the marker side & find marker bubble anchor closest to building
			double markerAnchorN = (sideSign < 0.0) ? -1e30 : 1e30;
			double markerRadSum = 0.0;
			UInt32 markerRadCnt = 0;

			GS::Array<MasonryDimEndpoint> allPts;
			for (UInt32 gi : fam.indices) {
				const MasonryGridAxis& ga = inv.grids[gi];
				const double n0 = ga.p0.x * dimNx + ga.p0.y * dimNy;
				const double n1 = ga.p1.x * dimNx + ga.p1.y * dimNy;
				const bool useP0 = (sideSign < 0.0) ? (n0 <= n1) : (n0 >= n1);
				const double endN = useP0 ? n0 : n1;
				const API_Coord& gc = useP0 ? ga.p0 : ga.p1;
				const API_Neig& gneig = useP0 ? ga.neig0 : ga.neig1;
				const bool gAssoc = useP0 ? ga.hasAssoc0 : ga.hasAssoc1;

				// Anchor to the marker closest to the building so dimension line clears all bubbles
				if (sideSign < 0.0) {
					if (endN > markerAnchorN) markerAnchorN = endN;
				} else {
					if (endN < markerAnchorN) markerAnchorN = endN;
				}
				markerRadSum += ga.markerRadiusPaperMm;
				markerRadCnt++;

				MasonryDimEndpoint ep = {};
				ep.t = gc.x * dimUx + gc.y * dimUy;
				ep.coord = gc;
				ep.elemType = ga.elemType;
				ep.elemGuid = ga.guid;
				ep.isLine = false;
				ep.special = 0;
				ep.inIndex = gneig.inIndex;
				ep.associative = gAssoc;
				ep.priority = 2;
				allPts.Push (ep);
			}

			SortAndDeduplicateEndpoints (allPts, 0.002);
			if (allPts.GetSize () < 2)
				continue;

			const double avgMarkerRadM = inv.PaperMmToModel ((markerRadCnt > 0) ? (markerRadSum / static_cast<double> (markerRadCnt)) : 4.0);
			// Step INWARD from the marker bubble inner edge toward the building
			const double inwardSign = -sideSign;
			const double markerInnerEdgeN = markerAnchorN + inwardSign * avgMarkerRadM;

			const double tMin = allPts[0].t;
			const double tMax = allPts[allPts.GetSize () - 1].t;
			const double minAllowed = markerInnerEdgeN + inwardSign * inv.PaperMmToModel (1.5);
			const double maxAllowed = markerInnerEdgeN + inwardSign * (markerGapM + tierStep * 5.0 + inv.PaperMmToModel (20.0));

			double lastTierN = markerInnerEdgeN;
			bool placedFirst = false;

			// Chain 1 (FIRST, closest to markers — 2-3 mm paper from marker): Extreme (overall) axes
			if (cfg.doGridOuter) {
				const double baseOuterN = markerInnerEdgeN + inwardSign * markerGapM;
				const double nOuterLine = ResolveNonOverlappingLine (inv, dimUx, dimUy, dimNx, dimNy,
																	 baseOuterN, inwardSign, minAllowed, maxAllowed,
																	 tMin, tMax, antiOverlap);
				GS::Array<MasonryDimEndpoint> outerPts;
				outerPts.Push (allPts[0]);
				outerPts.Push (allPts[allPts.GetSize () - 1]);
				if (CreateMasonryDimensionChain (inv, style, cfg, fallbackRef, dimUx, dimUy, nOuterLine, outerPts, stats, stats.gridOuterCreated))
					lastTierN = nOuterLine;
				else
					lastTierN = baseOuterN;
				placedFirst = true;
			}

			// Chain 2 (SECOND, inward from overall): All axes (skip if only 2 axes and overall already placed)
			const bool shouldCreateAll = cfg.doGridAll && (allPts.GetSize () >= 3 || !cfg.doGridOuter);
			if (shouldCreateAll) {
				const double baseAllN = placedFirst
					? (lastTierN + inwardSign * tierStep)
					: (markerInnerEdgeN + inwardSign * markerGapM);
				const double nAllLine = ResolveNonOverlappingLine (inv, dimUx, dimUy, dimNx, dimNy,
																   baseAllN, inwardSign, minAllowed, maxAllowed,
																   tMin, tMax, antiOverlap);
				GS::Array<MasonryDimEndpoint> ptsCopy = allPts;
				CreateMasonryDimensionChain (inv, style, cfg, fallbackRef, dimUx, dimUy, nAllLine, ptsCopy, stats, stats.gridAllCreated);
			}
		}
	}
}

// =============================================================================
// Settings Modal Dialog (GDLG 32610)
// =============================================================================

class MasonrySettingsDialog : public DG::ModalDialog,
							  public DG::PanelObserver,
							  public DG::ButtonItemObserver,
							  public DG::PopUpObserver,
							  public DG::CheckItemObserver,
							  public DG::PosIntEditObserver,
							  public DG::CompoundItemObserver
{
private:
	enum {
		BtnOkId            = 1,
		BtnCancelId        = 2,
		BtnResetId         = 3,
		PopPresetId        = 5,
		PopColumnModeId    = 7,
		RadAllStoryId      = 10,
		RadOnlySelectedId  = 11,
		ChkExteriorId      = 14,
		ChkInteriorId      = 15,
		ChkRoomsId         = 16,
		ChkGridAllId       = 17,
		ChkGridOuterId     = 18,
		EditExtOffsetId    = 22,
		EditAntiOverlapId  = 24,
		EditIntOffsetId    = 26,
		EditMinWallGapId   = 28,
		EditRoomOffsetId   = 30,
		EditMinRoomSizeId  = 32,
		EditMinDimValueId  = 34,
		ChkBreakDoorsId    = 37,
		ChkSkipDupId       = 38,
		ChkExtGridAxesId   = 39
	};

	DG::Button		btnOk;
	DG::Button		btnCancel;
	DG::Button		btnReset;
	DG::PopUp		popPreset;
	DG::PopUp		popColumnMode;
	DG::RadioButton	radAllStory;
	DG::RadioButton	radOnlySelected;
	DG::CheckBox	chkExterior;
	DG::CheckBox	chkInterior;
	DG::CheckBox	chkRooms;
	DG::CheckBox	chkGridAll;
	DG::CheckBox	chkGridOuter;
	DG::PosIntEdit	editExtOffset;
	DG::PosIntEdit	editAntiOverlap;
	DG::PosIntEdit	editIntOffset;
	DG::PosIntEdit	editMinWallGap;
	DG::PosIntEdit	editRoomOffset;
	DG::PosIntEdit	editMinRoomSize;
	DG::PosIntEdit	editMinDimValue;
	DG::CheckBox	chkBreakDoors;
	DG::CheckBox	chkSkipDup;
	DG::CheckBox	chkExtGridAxes;

	MasonryDimSettings&	cfg;
	bool				hasSelection;
	bool				updatingControls;

	void SyncControlsFromSettings ()
	{
		updatingControls = true;

		popPreset.SelectItem (cfg.presetId);
		popColumnMode.SelectItem (cfg.columnMode);

		if (hasSelection) {
			radOnlySelected.Enable ();
			if (cfg.onlySelected)
				radOnlySelected.Select ();
			else
				radAllStory.Select ();
		} else {
			radAllStory.Select ();
			radOnlySelected.Disable ();
		}

		chkExterior.SetState (cfg.doExterior);
		chkInterior.SetState (cfg.doInterior);
		chkRooms.SetState (cfg.doRooms);
		chkGridAll.SetState (cfg.doGridAll);
		chkGridOuter.SetState (cfg.doGridOuter);

		editExtOffset.SetValue (cfg.extOffsetMm);
		editAntiOverlap.SetValue (cfg.antiOverlapMm);
		editIntOffset.SetValue (cfg.intOffsetMm);
		editMinWallGap.SetValue (cfg.minWallGapMm);
		editRoomOffset.SetValue (cfg.roomOffsetMm);
		editMinRoomSize.SetValue (cfg.minRoomSizeMm);
		editMinDimValue.SetValue (cfg.minDimValueMm);

		chkBreakDoors.SetState (cfg.breakOnDoorsAndWalls);
		chkSkipDup.SetState (cfg.skipDuplicates);
		chkExtGridAxes.SetState (cfg.extUseGridAxes);

		UpdateEnabledStates ();
		updatingControls = false;
	}

	void UpdateEnabledStates ()
	{
		const bool ext = chkExterior.IsChecked ();
		const bool intr = chkInterior.IsChecked ();
		const bool rooms = chkRooms.IsChecked ();
		const bool grids = chkGridAll.IsChecked () || chkGridOuter.IsChecked ();

		editExtOffset.SetStatus (ext);
		chkExtGridAxes.SetStatus (ext);

		popColumnMode.SetStatus (intr);
		editIntOffset.SetStatus (intr);
		editMinWallGap.SetStatus (intr);
		chkBreakDoors.SetStatus (intr);

		editRoomOffset.SetStatus (rooms);
		editMinRoomSize.SetStatus (rooms);

		btnOk.SetStatus (ext || intr || rooms || grids);
	}

	void ReadSettingsFromControls ()
	{
		cfg.presetId             = popPreset.GetSelectedItem ();
		cfg.columnMode           = popColumnMode.GetSelectedItem ();
		cfg.onlySelected         = hasSelection && radOnlySelected.IsSelected ();
		cfg.doExterior           = chkExterior.IsChecked ();
		cfg.doInterior           = chkInterior.IsChecked ();
		cfg.doRooms              = chkRooms.IsChecked ();
		cfg.doGridAll            = chkGridAll.IsChecked ();
		cfg.doGridOuter          = chkGridOuter.IsChecked ();
		cfg.extOffsetMm          = editExtOffset.GetValue ();
		cfg.antiOverlapMm        = editAntiOverlap.GetValue ();
		cfg.intOffsetMm          = editIntOffset.GetValue ();
		cfg.minWallGapMm         = editMinWallGap.GetValue ();
		cfg.roomOffsetMm         = editRoomOffset.GetValue ();
		cfg.minRoomSizeMm        = editMinRoomSize.GetValue ();
		cfg.minDimValueMm        = editMinDimValue.GetValue ();
		cfg.breakOnDoorsAndWalls = chkBreakDoors.IsChecked ();
		cfg.skipDuplicates       = chkSkipDup.IsChecked ();
		cfg.extUseGridAxes       = chkExtGridAxes.IsChecked ();
	}

	void MarkCustomPreset ()
	{
		if (updatingControls)
			return;
		if (popPreset.GetSelectedItem () != PresetCustom) {
			updatingControls = true;
			popPreset.SelectItem (PresetCustom);
			cfg.presetId = PresetCustom;
			updatingControls = false;
		}
	}

public:
	MasonrySettingsDialog (MasonryDimSettings& settings, bool hasSel) :
		DG::ModalDialog (ACAPI_GetOwnResModule (), DLG_RES_MASONRY_OPTS, ACAPI_GetOwnResModule ()),
		btnOk            (GetReference (), BtnOkId),
		btnCancel        (GetReference (), BtnCancelId),
		btnReset         (GetReference (), BtnResetId),
		popPreset        (GetReference (), PopPresetId),
		popColumnMode    (GetReference (), PopColumnModeId),
		radAllStory      (GetReference (), RadAllStoryId),
		radOnlySelected  (GetReference (), RadOnlySelectedId),
		chkExterior      (GetReference (), ChkExteriorId),
		chkInterior      (GetReference (), ChkInteriorId),
		chkRooms         (GetReference (), ChkRoomsId),
		chkGridAll       (GetReference (), ChkGridAllId),
		chkGridOuter     (GetReference (), ChkGridOuterId),
		editExtOffset    (GetReference (), EditExtOffsetId),
		editAntiOverlap  (GetReference (), EditAntiOverlapId),
		editIntOffset    (GetReference (), EditIntOffsetId),
		editMinWallGap   (GetReference (), EditMinWallGapId),
		editRoomOffset   (GetReference (), EditRoomOffsetId),
		editMinRoomSize  (GetReference (), EditMinRoomSizeId),
		editMinDimValue  (GetReference (), EditMinDimValueId),
		chkBreakDoors    (GetReference (), ChkBreakDoorsId),
		chkSkipDup       (GetReference (), ChkSkipDupId),
		chkExtGridAxes   (GetReference (), ChkExtGridAxesId),
		cfg              (settings),
		hasSelection     (hasSel),
		updatingControls (false)
	{
		const char* presetLabels[6] = {
			"Кладочный план",
			"Обмерочный план (сплошные + комнаты)",
			"Только наружные стены",
			"Только общие размеры помещений (H+V)",
			"Только оси",
			"Пользовательский"
		};
		for (short i = 1; i <= 6; i++) {
			popPreset.AppendItem ();
			popPreset.SetItemText (i, Utf8Str (presetLabels[i - 1]));
		}

		const char* colLabels[4] = {
			"По крайним хотспотам (граням)",
			"По центральному хотспоту (оси)",
			"Крайние + центральный хотспоты",
			"Не образмеривать колонны"
		};
		for (short i = 1; i <= 4; i++) {
			popColumnMode.AppendItem ();
			popColumnMode.SetItemText (i, Utf8Str (colLabels[i - 1]));
		}

		Attach (*this);
		AttachToAllItems (*this);
		SyncControlsFromSettings ();
	}

	virtual ~MasonrySettingsDialog ()
	{
		DetachFromAllItems (*this);
		Detach (*this);
	}

protected:
	virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
	{
		if (ev.GetSource () == &btnOk) {
			ReadSettingsFromControls ();
			PostCloseRequest (DG::ModalDialog::Accept);
		} else if (ev.GetSource () == &btnCancel) {
			PostCloseRequest (DG::ModalDialog::Cancel);
		} else if (ev.GetSource () == &btnReset) {
			const bool keepSel = hasSelection && radOnlySelected.IsSelected ();
			ApplyMasonryPreset (cfg, PresetMasonry);
			cfg.onlySelected = keepSel;
			SyncControlsFromSettings ();
		}
	}

	virtual void PopUpChanged (const DG::PopUpChangeEvent& ev) override
	{
		if (updatingControls)
			return;
		if (ev.GetSource () == &popPreset) {
			const short chosen = popPreset.GetSelectedItem ();
			if (chosen >= PresetMasonry && chosen <= PresetGridsOnly) {
				const bool keepSel = hasSelection && radOnlySelected.IsSelected ();
				ApplyMasonryPreset (cfg, chosen);
				cfg.onlySelected = keepSel;
				SyncControlsFromSettings ();
			}
		} else if (ev.GetSource () == &popColumnMode) {
			MarkCustomPreset ();
		}
	}

	virtual void CheckItemChanged (const DG::CheckItemChangeEvent& /*ev*/) override
	{
		if (updatingControls)
			return;
		UpdateEnabledStates ();
		MarkCustomPreset ();
	}

	virtual void PosIntEditChanged (const DG::PosIntEditChangeEvent& /*ev*/) override
	{
		MarkCustomPreset ();
	}
};

} // namespace

// =============================================================================
// Public Entry Point
// =============================================================================

GSErrCode Do_MasonryDimensionsCurrentStory (void)
{
	const GS::UniString title = PC_GetResString (STR_RES_REPORT, RS_MASONRY_TITLE);

	const bool hasSel = HasMasonrySelection ();
	MasonryDimSettings cfg = s_lastMasonrySettings;
	cfg.onlySelected = hasSel;

	MasonrySettingsDialog dlg (cfg, hasSel);
	if (dlg.Invoke () != DG::ModalDialog::Accept)
		return NoError;

	s_lastMasonrySettings = cfg;

	MasonryStats stats;
	MasonryInventory inv;
	CollectMasonryInventory (inv, cfg, stats);

	if (inv.walls.IsEmpty () && inv.cols.IsEmpty () && inv.grids.IsEmpty ()) {
		PC_ShowInfoAlert (PC_FormatSafe (title + "\n" + PC_GetResString (STR_RES_REPORT, RS_MASONRY_NO_ELEMS)));
		return NoError;
	}

	const MasonryDimStyle style = LoadMasonryDimStyle ();
	ClassifyExteriorWalls (inv);

	ACAPI_CallUndoableCommand ("Кладочные размеры (текущий этаж)", [&] () -> GSErrCode {
		if (cfg.doExterior)
			BuildExteriorFacadeChains (inv, style, cfg, stats);
		if (cfg.doGridAll || cfg.doGridOuter)
			BuildGridAxisChains (inv, style, cfg, stats);
		if (cfg.doInterior)
			BuildInteriorPierChains (inv, style, cfg, stats);
		if (cfg.doRooms)
			BuildRoomOverallDimensions (inv, style, cfg, stats);
		return NoError;
	});

	const UInt32 totalCreated = stats.extCreated + stats.intCreated + stats.roomCreated
							  + stats.gridAllCreated + stats.gridOuterCreated;

	GS::UniString report;
	report.Append (title);
	report.Append (inv.hasSelectionScope
				   ? Utf8Str ("\nРежим: по выделенным элементам (с контекстом этажа)")
				   : Utf8Str ("\nРежим: весь текущий этаж"));
	report.Append (Utf8Str ("\nМасштаб: 1:"));
	PC_AppendNumber (report, static_cast<UInt32> (inv.drawingScale + 0.5));
	report.Append (Utf8Str ("\nСтиль: "));
	report.Append (style.styleName);

	report.Append (Utf8Str ("\n\nСоздано цепочек всего: "));
	PC_AppendNumber (report, totalCreated);
	if (cfg.doExterior) {
		report.Append (Utf8Str ("\n• Наружные стены ("));
		PC_AppendNumber (report, cfg.extOffsetMm);
		report.Append (Utf8Str (" мм бум.): "));
		PC_AppendNumber (report, stats.extCreated);
	}
	if (cfg.doGridOuter) {
		report.Append (Utf8Str ("\n• Оси сетки — общий размер (крайние): "));
		PC_AppendNumber (report, stats.gridOuterCreated);
	}
	if (cfg.doGridAll) {
		report.Append (Utf8Str ("\n• Оси сетки — между всеми осями: "));
		PC_AppendNumber (report, stats.gridAllCreated);
	}
	if (cfg.doInterior) {
		report.Append (Utf8Str ("\n• Внутренние простенки ("));
		PC_AppendNumber (report, cfg.intOffsetMm);
		report.Append (Utf8Str (" мм бум.): "));
		PC_AppendNumber (report, stats.intCreated);
	}
	if (cfg.doRooms) {
		report.Append (Utf8Str ("\n• Общие размеры помещений ("));
		PC_AppendNumber (report, cfg.roomOffsetMm);
		report.Append (Utf8Str (" мм бум.): "));
		PC_AppendNumber (report, stats.roomCreated);
	}

	if (stats.skippedDuplicates > 0) {
		report.Append (Utf8Str ("\n\nПропущено дублей/существующих линий: "));
		PC_AppendNumber (report, stats.skippedDuplicates);
	}
	if (stats.staticFallbacks > 0) {
		report.Append (Utf8Str ("\nStatic-цепочек (без ассоциативной привязки): "));
		PC_AppendNumber (report, stats.staticFallbacks);
	}
	if (stats.failedCreates > 0) {
		report.Append (Utf8Str ("\nОшибок создания размеров: "));
		PC_AppendNumber (report, stats.failedCreates);
	}

	if (!stats.skippedDetails.IsEmpty ()) {
		report.Append (Utf8Str ("\n\nПропуски и предупреждения:"));
		const UInt32 previewLimit = (stats.skippedDetails.GetSize () < 10) ? stats.skippedDetails.GetSize () : 10;
		for (UInt32 i = 0; i < previewLimit; i++) {
			report.Append ("\n- ");
			report.Append (stats.skippedDetails[i]);
		}
		if (stats.skippedDetails.GetSize () > 10) {
			report.Append (Utf8Str ("\n... и ещё "));
			PC_AppendNumber (report, stats.skippedDetails.GetSize () - 10);
			report.Append (Utf8Str (" (полный список в буфере обмена)"));
		}

		GS::UniString clip;
		for (UInt32 i = 0; i < stats.skippedDetails.GetSize (); i++) {
			if (i > 0) clip.Append ("\r\n");
			clip.Append (stats.skippedDetails[i]);
		}
		PC_CopyTextToClipboard (clip);
	}

	PC_ShowInfoAlert (PC_FormatSafe (report));
	return NoError;
}
