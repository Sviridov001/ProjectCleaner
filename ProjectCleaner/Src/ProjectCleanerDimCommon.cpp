#include "ProjectCleanerDimCommon.hpp"
#include "DGModule.hpp"

#include <Windows.h>
#include <cmath>

GS::UniString PC_GetResString (Int32 resId, Int32 stringIndex)
{
	GS::UniString result;
	RSGetIndString (&result, resId, stringIndex, ACAPI_GetOwnResModule ());
	return result;
}

void PC_AppendNumber (GS::UniString& target, UIndex number)
{
	target.Append (GS::UniString::Printf ("%lu", (unsigned long) number));
}

GS::UniString PC_FormatSafe (const GS::UniString& text)
{
	GS::UniString result = text;
	result.ReplaceAll ("%", "%%");
	return result;
}

GS::UniString PC_SanitizeTsvCell (const GS::UniString& value)
{
	GS::UniString result = value;
	result.ReplaceAll ("\t", " ");
	result.ReplaceAll ("\r", " ");
	result.ReplaceAll ("\n", " ");
	return result;
}

void PC_AppendTsvRow (GS::UniString& target, const GS::Array<GS::UniString>& cells)
{
	if (!target.IsEmpty ())
		target.Append ("\r\n");

	for (UIndex i = 0; i < cells.GetSize (); i++) {
		if (i > 0)
			target.Append ("\t");
		target.Append (PC_SanitizeTsvCell (cells[i]));
	}
}

GS::UniString PC_FormatMm (double val)
{
	const double rounded = floor (val + 0.5);
	if (fabs (val - rounded) < 0.05)
		return GS::UniString::Printf ("%.0f", rounded);
	return GS::UniString::Printf ("%.1f", val);
}

bool PC_CopyTextToClipboard (const GS::UniString& text)
{
	const USize len = text.GetLength ();
	HGLOBAL hMem = GlobalAlloc (GMEM_MOVEABLE, (len + 1) * sizeof (wchar_t));
	if (hMem == nullptr)
		return false;
	wchar_t* pMem = static_cast<wchar_t*> (GlobalLock (hMem));
	if (pMem == nullptr) {
		GlobalFree (hMem);
		return false;
	}
	for (UIndex i = 0; i < len; ++i)
		pMem[i] = text[i];
	pMem[len] = 0;
	GlobalUnlock (hMem);
	if (!OpenClipboard (GetActiveWindow ())) {
		GlobalFree (hMem);
		return false;
	}
	const bool copied = EmptyClipboard () && SetClipboardData (CF_UNICODETEXT, hMem) != nullptr;
	CloseClipboard ();
	if (!copied) GlobalFree (hMem);
	return copied;
}

void PC_ShowInfoAlert (const GS::UniString& text)
{
	DG::CustomAlert (0, ACAPI_GetOwnResModule (), "Информация о Элементе", text, GS::UniString (), "OK");
}

PC_CurrentStoryContext PC_GetCurrentStoryContext (void)
{
	PC_CurrentStoryContext ctx;
	API_StoryInfo storyInfo = {};
	if (PC_GetStorySettings (&storyInfo) != NoError)
		return ctx;

	ctx.hasContext = true;
	ctx.actStory = storyInfo.actStory;

	if (storyInfo.data != nullptr) {
		const USize storyCount = static_cast<USize> (BMGetHandleSize (reinterpret_cast<GSConstHandle> (storyInfo.data)) / sizeof (API_StoryType));
		for (USize i = 0; i < storyCount; i++) {
			if ((*storyInfo.data)[i].index == storyInfo.actStory) {
				if (i + 1 < storyCount && (*storyInfo.data)[i + 1].level > (*storyInfo.data)[i].level + 1e-6) {
					ctx.hasStoryRange = true;
					ctx.storyBottom = (*storyInfo.data)[i].level;
					ctx.storyTop = (*storyInfo.data)[i + 1].level;
				}
				break;
			}
		}
		BMKillHandle (reinterpret_cast<GSHandle*> (&storyInfo.data));
	}

	return ctx;
}

bool PC_IsOpeningOnCurrentStory (const API_Element& op, const PC_CurrentStoryContext& ctx)
{
	if (!ctx.hasContext)
		return true;
	if (!ctx.hasStoryRange)
		return op.header.floorInd == ctx.actStory;

	API_Box3D box = {};
	if (PC_CalcBounds (&op.header, &box) != NoError)
		return op.header.floorInd == ctx.actStory;

	const double spanZ = box.zMax - box.zMin;
	if (spanZ <= 1e-4)
		return op.header.floorInd == ctx.actStory;

	const double low = (box.zMin > ctx.storyBottom) ? box.zMin : ctx.storyBottom;
	const double high = (box.zMax < ctx.storyTop) ? box.zMax : ctx.storyTop;
	const double overlap = high - low;

	if (op.header.floorInd == ctx.actStory) {
		const double halfSpan = spanZ * 0.5;
		const double minOverlap = (halfSpan < 0.10) ? halfSpan : 0.10;
		return overlap > minOverlap;
	}

	// Cross-story openings or openings anchored to wall bottom while shifted to another story
	return (overlap >= spanZ * 0.5 - 1e-6) || (overlap > 0.40);
}

GSErrCode PC_InitWallDimChainElement (const API_Element& refElem, short targetFloorInd,
									  const API_Coord& refC, double dx, double dy,
									  Int32 nDimElem, bool isStatic,
									  API_Element& element, API_ElementMemo& memo)
{
	element = {};
	memo = {};
	element.header.type = API_DimensionID;
	element.header.floorInd = targetFloorInd;
	element.header.layer = refElem.header.layer;
	GSErrCode err = ACAPI_Element_GetDefaults (&element, &memo);
	if (err != NoError)
		return err;

	element.header.floorInd = targetFloorInd;
	element.dimension.dimAppear = APIApp_Normal;
	element.dimension.textPos = APIPos_Above;
	element.dimension.textWay = APIDir_Parallel;
	element.dimension.defStaticDim = isStatic;
	element.dimension.usedIn3D = false;
	element.dimension.horizontalText = false;
	element.dimension.refC = refC;
	element.dimension.direction.x = dx;
	element.dimension.direction.y = dy;
	element.dimension.nDimElem = nDimElem;

	memo.dimElems = reinterpret_cast<API_DimElem**> (BMAllocateHandle (nDimElem * sizeof (API_DimElem), ALLOCATE_CLEAR, 0));
	if (memo.dimElems == nullptr) {
		ACAPI_DisposeElemMemoHdls (&memo);
		return APIERR_MEMFULL;
	}
	return NoError;
}

bool PC_FindHoleHotspot (const API_Guid& openGuid, API_ElemTypeID elemType, double jambDist,
						 const API_Coord& wallBeg, double ux, double uy,
						 Int32& outInIndex, API_Coord& outCoord,
						 const API_Coord* preferNear)
{
	GS::Array<API_ElementHotspot> hotspots;
	if (ACAPI_Element_GetHotspots (openGuid, &hotspots) != NoError)
		return false;

	API_NeigID holeID = (elemType == API_DoorID) ? APINeig_DoorHole : APINeig_WindHole;
	bool found = false;
	double bestDistSq = 1e30;
	for (const auto& hs : hotspots) {
		const API_Neig& neig = hs.first;
		if (neig.neigID != holeID)
			continue;
		double proj = (hs.second.x - wallBeg.x) * ux + (hs.second.y - wallBeg.y) * uy;
		if (fabs (proj - jambDist) > 0.01) // 1 cm tolerance
			continue;
		if (preferNear == nullptr) {
			outInIndex = neig.inIndex;
			outCoord.x = hs.second.x;
			outCoord.y = hs.second.y;
			return true;
		}
		const double dx = hs.second.x - preferNear->x;
		const double dy = hs.second.y - preferNear->y;
		const double dSq = dx * dx + dy * dy;
		if (!found || dSq < bestDistSq) {
			found = true;
			bestDistSq = dSq;
			outInIndex = neig.inIndex;
			outCoord.x = hs.second.x;
			outCoord.y = hs.second.y;
		}
	}
	return found;
}

bool PC_GetNeigCoord (const API_Guid& guid, API_NeigID neigID, Int32 inIndex, API_Coord* outCoord)
{
	API_Neig neig = {};
	BNZeroMemory (&neig, sizeof (neig));
	neig.neigID = neigID;
	neig.guid = guid;
	neig.inIndex = inIndex;

	API_Coord3D coord3D = {};
	if (PC_NeigToCoord (&neig, &coord3D) != NoError)
		return false;

	outCoord->x = coord3D.x;
	outCoord->y = coord3D.y;
	return true;
}

double PC_DistToLine (const API_Coord& coord, const API_Coord& pt, double ux, double uy)
{
	return fabs ((coord.x - pt.x) * (-uy) + (coord.y - pt.y) * ux);
}

bool PC_ResolveWallFaceNeigIndices (const API_Element& wall, const API_Coord& pOut, const API_Coord& pIn,
									double ux, double uy, Int32& outIdxOut, Int32& outIdxIn)
{
	outIdxOut = 11;
	outIdxIn = 21;
	double bestOut = 1e9, bestIn = 1e9;
	const Int32 indices[2] = { 11, 21 };
	const API_NeigID neigIDs[2] = { APINeig_WallOn, APINeig_WallPlOn };
	bool foundOut = false, foundIn = false;
	for (Int32 ii = 0; ii < 2; ii++) {
		for (Int32 ni = 0; ni < 2; ni++) {
			API_Coord nc = {};
			if (!PC_GetNeigCoord (wall.header.guid, neigIDs[ni], indices[ii], &nc))
				continue;
			double distOut = PC_DistToLine (nc, pOut, ux, uy);
			double distIn  = PC_DistToLine (nc, pIn, ux, uy);
			const double tol = 1e-3; // 1 mm
			if (distOut < tol && distOut < bestOut) { bestOut = distOut; outIdxOut = indices[ii]; foundOut = true; }
			if (distIn  < tol && distIn  < bestIn)  { bestIn  = distIn;  outIdxIn  = indices[ii]; foundIn  = true; }
		}
	}
	if (!foundOut || !foundIn || outIdxOut == outIdxIn) {
		outIdxOut = 11;
		outIdxIn = 21;
		return false;
	}
	return true;
}

bool PC_HostWallFrame::Init (const API_Element& w)
{
	if (w.header.type != API_WallID || w.wall.type != APIWtyp_Normal || fabs (w.wall.angle) > 1e-9)
		return false;
	const double dx = w.wall.endC.x - w.wall.begC.x;
	const double dy = w.wall.endC.y - w.wall.begC.y;
	L = sqrt (dx * dx + dy * dy);
	if (L < 1e-6)
		return false;

	wall = w;
	beg = w.wall.begC;
	ux = dx / L;
	uy = dy / L;
	nx = -uy;
	ny = ux;

	const double sFlip = w.wall.flipped ? -1.0 : 1.0;
	nOut = sFlip * w.wall.offsetFromOutside;
	nInBeg = -sFlip * (w.wall.thickness - w.wall.offsetFromOutside);
	nInEnd = -sFlip * (w.wall.thickness1 - w.wall.offsetFromOutside);

	nMin = nOut;
	if (nInBeg < nMin) nMin = nInBeg;
	if (nInEnd < nMin) nMin = nInEnd;

	nMax = nOut;
	if (nInBeg > nMax) nMax = nInBeg;
	if (nInEnd > nMax) nMax = nInEnd;
	return true;
}

PC_LocalPt2D PC_HostWallFrame::ToLocal (const API_Coord& p) const
{
	return {
		(p.x - beg.x) * ux + (p.y - beg.y) * uy,
		(p.x - beg.x) * nx + (p.y - beg.y) * ny
	};
}

API_Coord PC_HostWallFrame::FromLocal (double s, double n) const
{
	return {
		beg.x + ux * s + nx * n,
		beg.y + uy * s + ny * n
	};
}

bool PC_SegmentIntersectsRect2D (double s0, double n0, double s1, double n1,
								 double sMin, double sMax, double nMin, double nMax)
{
	const double ds = s1 - s0;
	const double dn = n1 - n0;
	double t0 = 0.0;
	double t1 = 1.0;

	const double p[4] = { -ds, ds, -dn, dn };
	const double q[4] = { s0 - sMin, sMax - s0, n0 - nMin, nMax - n0 };
	for (int i = 0; i < 4; i++) {
		if (fabs (p[i]) < 1e-12) {
			if (q[i] < 0.0)
				return false;
		} else {
			const double r = q[i] / p[i];
			if (p[i] < 0.0) {
				if (r > t1) return false;
				if (r > t0) t0 = r;
			} else {
				if (r < t0) return false;
				if (r < t1) t1 = r;
			}
		}
	}
	return t0 <= t1;
}

bool PC_PointInPoly2D (double s, double n, const PC_LocalPt2D* pts, UInt32 count)
{
	bool inside = false;
	for (UInt32 i = 0, j = count - 1; i < count; j = i++) {
		const bool yi = (pts[i].n > n);
		const bool yj = (pts[j].n > n);
		if (yi != yj) {
			const double sInt = (pts[j].s - pts[i].s) * (n - pts[i].n) / (pts[j].n - pts[i].n) + pts[i].s;
			if (s < sInt)
				inside = !inside;
		}
	}
	return inside;
}

bool PC_BuildStraightWallQuad (const API_Element& w, API_Coord outCorners[4], double& outUx, double& outUy)
{
	if (w.header.type != API_WallID || w.wall.type != APIWtyp_Normal || fabs (w.wall.angle) > 1e-9)
		return false;

	const double dx = w.wall.endC.x - w.wall.begC.x;
	const double dy = w.wall.endC.y - w.wall.begC.y;
	const double wL = sqrt (dx * dx + dy * dy);
	if (wL < 1e-6)
		return false;

	outUx = dx / wL;
	outUy = dy / wL;
	const double wNx = -outUy;
	const double wNy = outUx;
	const double sFlip = w.wall.flipped ? -1.0 : 1.0;
	const double dOut = w.wall.offsetFromOutside;
	const double dInBeg = w.wall.thickness - dOut;
	const double dInEnd = w.wall.thickness1 - dOut;

	outCorners[0] = { w.wall.begC.x + wNx * sFlip * dOut,   w.wall.begC.y + wNy * sFlip * dOut };
	outCorners[1] = { w.wall.endC.x + wNx * sFlip * dOut,   w.wall.endC.y + wNy * sFlip * dOut };
	outCorners[2] = { w.wall.endC.x - wNx * sFlip * dInEnd, w.wall.endC.y - wNy * sFlip * dInEnd };
	outCorners[3] = { w.wall.begC.x - wNx * sFlip * dInBeg, w.wall.begC.y - wNy * sFlip * dInBeg };
	return true;
}

static bool ClipEdgeToNSpanAndEval (const PC_LocalPt2D& a, const PC_LocalPt2D& b,
									double nClipMin, double nClipMax,
									double nWallFace, double& outS)
{
	const double dn = b.n - a.n;
	double t0 = 0.0;
	double t1 = 1.0;
	if (fabs (dn) < 1e-12) {
		if (a.n < nClipMin || a.n > nClipMax)
			return false;
	} else {
		double rMin = (nClipMin - a.n) / dn;
		double rMax = (nClipMax - a.n) / dn;
		if (rMin > rMax) {
			const double tmp = rMin; rMin = rMax; rMax = tmp;
		}
		if (rMin > t0) t0 = rMin;
		if (rMax < t1) t1 = rMax;
		if (t0 > t1)
			return false;
	}

	const double n0 = a.n + dn * t0;
	const double s0 = a.s + (b.s - a.s) * t0;
	const double n1 = a.n + dn * t1;
	const double s1 = a.s + (b.s - a.s) * t1;

	const double lowN = (n0 < n1) ? n0 : n1;
	const double highN = (n0 > n1) ? n0 : n1;
	if (fabs (n1 - n0) > 1e-9 && nWallFace >= lowN - 1e-9 && nWallFace <= highN + 1e-9) {
		const double ratio = (nWallFace - n0) / (n1 - n0);
		outS = s0 + (s1 - s0) * ratio;
	} else {
		outS = (fabs (n0 - nWallFace) <= fabs (n1 - nWallFace)) ? s0 : s1;
	}
	return true;
}

namespace {

struct IntersectingStraightWall {
	API_Element		wall;
	API_Coord		corners[4]; // 0:OutBeg, 1:OutEnd, 2:InEnd, 3:InBeg
	PC_LocalPt2D	local[4];
	double			wUx, wUy;
};

struct IntersectingPolyEdge {
	API_Guid		wallGuid;
	PC_LocalPt2D	a;
	PC_LocalPt2D	b;
};

} // namespace

void PC_AnalyzeHostWallAbutments (const PC_HostWallFrame& hf, const GS::Array<API_Element>& allWalls,
								  GS::Array<PC_AbutWallFace>& outFaces, double& outSideSign, double& outNWallFace)
{
	outFaces.Clear ();
	const double kContactTol = 0.015; // 1.5 cm tolerance for wall joints
	const double sBoxMin = -kContactTol;
	const double sBoxMax = hf.L + kContactTol;
	const double nBoxMin = hf.nMin - kContactTol;
	const double nBoxMax = hf.nMax + kContactTol;
	const double nMid = 0.5 * (hf.nMin + hf.nMax);

	UInt32 minusSideWalls = 0;
	UInt32 plusSideWalls = 0;
	GS::Array<IntersectingStraightWall> hitStraight;
	GS::Array<IntersectingPolyEdge> hitPolyEdges;

	for (const auto& w : allWalls) {
		if (w.header.guid == hf.wall.header.guid)
			continue;

		if (w.wall.type == APIWtyp_Normal && fabs (w.wall.angle) <= 1e-9) {
			IntersectingStraightWall isw = {};
			isw.wall = w;
			if (!PC_BuildStraightWallQuad (w, isw.corners, isw.wUx, isw.wUy))
				continue;

			const double cross = fabs (isw.wUx * hf.uy - isw.wUy * hf.ux);
			if (cross < 0.05) // skip parallel walls (< ~2.9 deg)
				continue;

			double wSMin = 1e30, wSMax = -1e30, wNMin = 1e30, wNMax = -1e30;
			for (int k = 0; k < 4; k++) {
				isw.local[k] = hf.ToLocal (isw.corners[k]);
				if (isw.local[k].s < wSMin) wSMin = isw.local[k].s;
				if (isw.local[k].s > wSMax) wSMax = isw.local[k].s;
				if (isw.local[k].n < wNMin) wNMin = isw.local[k].n;
				if (isw.local[k].n > wNMax) wNMax = isw.local[k].n;
			}
			if (wSMax < sBoxMin || wSMin > sBoxMax || wNMax < nBoxMin || wNMin > nBoxMax)
				continue;

			bool intersects = false;
			for (int k = 0; k < 4; k++) {
				const PC_LocalPt2D& a = isw.local[k];
				const PC_LocalPt2D& b = isw.local[(k + 1) % 4];
				if (PC_SegmentIntersectsRect2D (a.s, a.n, b.s, b.n, sBoxMin, sBoxMax, nBoxMin, nBoxMax)) {
					intersects = true;
					break;
				}
			}
			if (!intersects) {
				if (PC_PointInPoly2D (0.0, nMid, isw.local, 4) || PC_PointInPoly2D (hf.L, nMid, isw.local, 4))
					intersects = true;
			}
			if (!intersects)
				continue;

			if (wNMin < hf.nMin - 0.05) minusSideWalls++;
			if (wNMax > hf.nMax + 0.05) plusSideWalls++;
			hitStraight.Push (isw);
		} else if (w.wall.type == APIWtyp_Poly) {
			API_ElementMemo wMemo = {};
			if (ACAPI_Element_GetMemo (w.header.guid, &wMemo, APIMemoMask_Polygon) != NoError)
				continue;
			if (wMemo.coords != nullptr && wMemo.pends != nullptr && w.wall.poly.nSubPolys >= 1) {
				const Int32 nVerts = (*wMemo.pends)[w.wall.poly.nSubPolys];
				GS::Array<PC_LocalPt2D> outerPts;
				GS::Array<IntersectingPolyEdge> candidateEdges;
				double wNMin = 1e30, wNMax = -1e30;
				bool intersects = false;

				Int32 begInd = 1;
				for (Int32 sp = 1; sp <= w.wall.poly.nSubPolys; sp++) {
					const Int32 endInd = (*wMemo.pends)[sp];
					if (endInd > begInd && endInd <= nVerts) {
						if (sp == 1) {
							for (Int32 vi = begInd; vi <= endInd; vi++) {
								const PC_LocalPt2D lp = hf.ToLocal ((*wMemo.coords)[vi]);
								outerPts.Push (lp);
								if (lp.n < wNMin) wNMin = lp.n;
								if (lp.n > wNMax) wNMax = lp.n;
							}
						}
						for (Int32 vi = begInd; vi < endInd; vi++) {
							const PC_LocalPt2D a = hf.ToLocal ((*wMemo.coords)[vi]);
							const PC_LocalPt2D b = hf.ToLocal ((*wMemo.coords)[vi + 1]);
							if (PC_SegmentIntersectsRect2D (a.s, a.n, b.s, b.n, sBoxMin, sBoxMax, nBoxMin, nBoxMax))
								intersects = true;
							const double es = b.s - a.s;
							const double en = b.n - a.n;
							const double eLen = sqrt (es * es + en * en);
							if (eLen > 1e-6 && fabs (en / eLen) >= 0.05)
								candidateEdges.Push ({ w.header.guid, a, b });
						}
					}
					begInd = endInd + 1;
				}
				if (!intersects && !outerPts.IsEmpty ()) {
					if (PC_PointInPoly2D (0.0, nMid, &outerPts[0], outerPts.GetSize ()) ||
						PC_PointInPoly2D (hf.L, nMid, &outerPts[0], outerPts.GetSize ()))
						intersects = true;
				}
				if (intersects) {
					if (wNMin < hf.nMin - 0.05) minusSideWalls++;
					if (wNMax > hf.nMax + 0.05) plusSideWalls++;
					for (const auto& ce : candidateEdges)
						hitPolyEdges.Push (ce);
				}
			}
			ACAPI_DisposeElemMemoHdls (&wMemo);
		}
	}

	if (minusSideWalls != plusSideWalls)
		outSideSign = (minusSideWalls > plusSideWalls) ? -1.0 : 1.0;
	else
		outSideSign = -1.0;

	outNWallFace = (outSideSign > 0.0) ? hf.nMax : hf.nMin;

	for (const auto& isw : hitStraight) {
		const bool isUniform = fabs (isw.wall.wall.thickness - isw.wall.wall.thickness1) <= 1e-6;
		const bool isPerp = (fabs (isw.wUx * hf.ux + isw.wUy * hf.uy) <= 0.0087); // within ~0.5 deg of 90 deg
		Int32 idxOut = 11, idxIn = 21;
		bool assoc = false;
		if (isUniform && isPerp)
			assoc = PC_ResolveWallFaceNeigIndices (isw.wall, isw.corners[0], isw.corners[3], isw.wUx, isw.wUy, idxOut, idxIn);

		const PC_LocalPt2D faceA[2] = { isw.local[0], isw.local[3] };
		const PC_LocalPt2D faceB[2] = { isw.local[1], isw.local[2] };
		const Int32 faceIdx[2]     = { idxOut, idxIn };
		for (int fi = 0; fi < 2; fi++) {
			double sFace = 0.0;
			if (!ClipEdgeToNSpanAndEval (faceA[fi], faceB[fi], nBoxMin, nBoxMax, outNWallFace, sFace))
				continue;
			if (sFace < sBoxMin || sFace > sBoxMax)
				continue;

			PC_AbutWallFace af = {};
			af.s = sFace;
			af.coord = hf.FromLocal (sFace, outNWallFace);
			af.wallGuid = isw.wall.header.guid;
			af.inIndex = faceIdx[fi];
			af.associative = assoc;
			outFaces.Push (af);
		}
	}

	for (const auto& pe : hitPolyEdges) {
		double sFace = 0.0;
		if (!ClipEdgeToNSpanAndEval (pe.a, pe.b, nBoxMin, nBoxMax, outNWallFace, sFace))
			continue;
		if (sFace < sBoxMin || sFace > sBoxMax)
			continue;

		PC_AbutWallFace af = {};
		af.s = sFace;
		af.coord = hf.FromLocal (sFace, outNWallFace);
		af.wallGuid = pe.wallGuid;
		af.inIndex = 0;
		af.associative = false;
		outFaces.Push (af);
	}
}

bool PC_CollectHostWallOpenings (const PC_HostWallFrame& hf, const PC_CurrentStoryContext& storyCtx,
								 GS::Array<PC_WallOpeningInterval>& outIntervals)
{
	outIntervals.Clear ();
	bool complete = true;
	const API_ElemTypeID opTypes[3] = { API_DoorID, API_WindowID, API_OpeningID };
	for (int ti = 0; ti < 3; ti++) {
		GS::Array<API_Guid> guids;
		if (PC_GetConnectedElements (hf.wall.header.guid, opTypes[ti], &guids) != NoError) {
			complete = false;
			continue;
		}
		for (const API_Guid& og : guids) {
			API_Element op = {};
			op.header.guid = og;
			if (ACAPI_Element_Get (&op) != NoError) {
				complete = false;
				continue;
			}
			if (!PC_IsOpeningOnCurrentStory (op, storyCtx))
				continue;

			double sMin = 0.0, sMax = 0.0;
			if (op.header.type == API_DoorID || op.header.type == API_WindowID) {
				const double loc = (op.header.type == API_DoorID) ? op.door.objLoc : op.window.objLoc;
				const double w = (op.header.type == API_DoorID) ? op.door.openingBase.width : op.window.openingBase.width;
				if (w < 1e-6) {
					complete = false;
					continue;
				}
				sMin = loc - w * 0.5;
				sMax = loc + w * 0.5;
			} else if (op.header.type == API_OpeningID) {
				const double w = op.opening.extrusionGeometryData.parameters.width;
				if (w < 1e-6 || op.opening.extrusionGeometryData.parameters.basePolygonType == API_OpeningBasePolygonCustom) {
					complete = false;
					continue;
				}
				const API_Coord3D bp = op.opening.extrusionGeometryData.frame.basePoint;
				const double proj = (bp.x - hf.beg.x) * hf.ux + (bp.y - hf.beg.y) * hf.uy;
				sMin = proj - w * 0.5;
				sMax = proj + w * 0.5;
			} else {
				continue;
			}
			if (!std::isfinite (sMin) || !std::isfinite (sMax)) {
				complete = false;
				continue;
			}
			outIntervals.Push ({ og, sMin, sMax });
		}
	}
	return complete;
}
