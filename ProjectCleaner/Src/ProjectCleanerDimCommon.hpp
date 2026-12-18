#pragma once

#include "APIEnvir.h"
#include "ACAPinc.h"
#include "ProjectCleanerCompat.hpp"

#include <cmath>

struct PC_DimOpenInfo {
	API_Guid		guid;
	API_ElemTypeID	elemType; // API_WindowID or API_DoorID
	double			loc;      // center along wall
	double			w;        // clear width
};

struct PC_CurrentStoryContext {
	bool	hasContext = false;
	short	actStory = 0;
	bool	hasStoryRange = false;
	double	storyBottom = 0.0;
	double	storyTop = 0.0;
};

struct PC_LocalPt2D {
	double s;
	double n;
};

struct PC_HostWallFrame {
	API_Element	wall;
	API_Coord	beg;
	double		L;
	double		ux, uy;
	double		nx, ny;
	double		nOut;
	double		nInBeg;
	double		nInEnd;
	double		nMin;
	double		nMax;

	bool		Init (const API_Element& w);
	PC_LocalPt2D ToLocal (const API_Coord& p) const;
	API_Coord	FromLocal (double s, double n) const;
};

struct PC_AbutWallFace {
	double		s;
	API_Coord	coord;
	API_Guid	wallGuid;
	Int32		inIndex;
	bool		associative;
};

struct PC_WallOpeningInterval {
	API_Guid	guid;
	double		sMin;
	double		sMax;
};

GS::UniString	PC_GetResString (Int32 resId, Int32 stringIndex);
void			PC_AppendNumber (GS::UniString& target, UIndex number);
GS::UniString	PC_FormatSafe (const GS::UniString& text);
GS::UniString	PC_SanitizeTsvCell (const GS::UniString& value);
void			PC_AppendTsvRow (GS::UniString& target, const GS::Array<GS::UniString>& cells);
GS::UniString	PC_FormatMm (double val);
bool			PC_CopyTextToClipboard (const GS::UniString& text);
void			PC_ShowInfoAlert (const GS::UniString& text);

PC_CurrentStoryContext PC_GetCurrentStoryContext (void);
bool			PC_IsOpeningOnCurrentStory (const API_Element& op, const PC_CurrentStoryContext& ctx);

GSErrCode		PC_InitWallDimChainElement (const API_Element& refElem, short targetFloorInd,
											const API_Coord& refC, double dx, double dy,
											Int32 nDimElem, bool isStatic,
											API_Element& element, API_ElementMemo& memo);

bool			PC_FindHoleHotspot (const API_Guid& openGuid, API_ElemTypeID elemType, double jambDist,
									const API_Coord& wallBeg, double ux, double uy,
									Int32& outInIndex, API_Coord& outCoord,
									const API_Coord* preferNear = nullptr);

bool			PC_GetNeigCoord (const API_Guid& guid, API_NeigID neigID, Int32 inIndex, API_Coord* outCoord);
double			PC_DistToLine (const API_Coord& coord, const API_Coord& pt, double ux, double uy);
bool			PC_ResolveWallFaceNeigIndices (const API_Element& wall, const API_Coord& pOut, const API_Coord& pIn,
											   double ux, double uy, Int32& outIdxOut, Int32& outIdxIn);

bool			PC_SegmentIntersectsRect2D (double s0, double n0, double s1, double n1,
											double sMin, double sMax, double nMin, double nMax);
bool			PC_PointInPoly2D (double s, double n, const PC_LocalPt2D* pts, UInt32 count);
bool			PC_BuildStraightWallQuad (const API_Element& w, API_Coord outCorners[4], double& outUx, double& outUy);

void			PC_AnalyzeHostWallAbutments (const PC_HostWallFrame& hf, const GS::Array<API_Element>& allWalls,
											 GS::Array<PC_AbutWallFace>& outFaces, double& outSideSign, double& outNWallFace);
// False indicates incomplete geometry. Dimension previews may still use the collected intervals.
bool			PC_CollectHostWallOpenings (const PC_HostWallFrame& hf, const PC_CurrentStoryContext& storyCtx,
											GS::Array<PC_WallOpeningInterval>& outIntervals);
