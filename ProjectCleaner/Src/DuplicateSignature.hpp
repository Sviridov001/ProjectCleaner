#pragma once

#include "APIEnvir.h"
#include "ACAPinc.h"
#include "ProjectCleanerCompat.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <type_traits>
#include <vector>

namespace PC { namespace Duplicates {

// Local, exact equality key. Never serialize pointer values, padding, generated
// vertex IDs, element GUIDs or modification stamps. Keep referenced GUIDs.
class Signature {
	std::string data;
	bool valid = true;

	template<class T>
	typename std::enable_if<std::is_arithmetic<T>::value || std::is_enum<T>::value>::type
	Add (T v) { data.append (reinterpret_cast<const char*> (&v), sizeof v); }

	void Add (double v)
	{
		if (!std::isfinite (v)) valid = false;
		if (v == 0) v = 0.0; // canonicalize signed zero
		data.append (reinterpret_cast<const char*> (&v), sizeof v);
	}
#if defined (ServerMainVers_2800)
	void Add (API_AttributeIndex index) { Add (PC_AttrToInt (index)); }
#endif
	void Add (const API_Guid& g)
	{
		static_assert (sizeof (API_Guid) == 16, "GUID layout changed");
		data.append (reinterpret_cast<const char*> (&g), 16);
	}
	void Add (const API_ElemType& t) { Fields (t.typeID, t.variationID, t.classID); }
	void Add (const API_Coord& p) { Fields (p.x, p.y); }
	void Add (const API_Coord3D& p) { Fields (p.x, p.y, p.z); }
	void Add (const API_RGBColor& c) { Fields (c.f_red, c.f_green, c.f_blue); }
	void Add (const API_ExtendedPenType& p) { Fields (p.penIndex, p.colorOverridePenIndex); }
	void Add (const API_MarkerData& m) { Fields (m.markerType, m.markerPen, m.markerSize); }
	void Add (const API_ArrowData& a) { Fields (a.arrowType, a.begArrow, a.endArrow, a.arrowPen, a.arrowSize); }
	void Add (const API_DimBase& b)
	{
		const auto& v = b.base;
		Fields (v.type, v.guid, v.line, v.special, v.inIndex, v.node_id, v.node_status, v.node_typ, b.loc, b.loc3D);
	}
	template<class... Args> void Fields (const Args&... args)
	{
		const int unused[] = { 0, (Add (args), 0)... };
		(void) unused;
	}
	template<class T, size_t N> void Fixed (const T (&v)[N])
	{
		size_t n = 0;
		while (n < N && v[n] != 0) ++n;
		Add (n);
		data.append (reinterpret_cast<const char*> (v), n * sizeof (T));
	}
	void Unicode (const GS::UniString* text)
	{
		Add (text != nullptr);
		if (text == nullptr) return;
		Add (text->GetLength ());
		data.append (reinterpret_cast<const char*> (text->ToUStr ().Get ()), text->GetLength () * sizeof (GS::uchar_t));
	}
	void Blob (GSHandle h)
	{
		const auto bytes = h != nullptr ? BMGetHandleSize (h) : 0;
		Add (bytes);
		if (bytes != 0) {
			if (*h == nullptr) valid = false;
			else data.append (*h, bytes);
		}
	}
	template<class T> size_t Count (T** h)
	{
		const auto bytes = h != nullptr ? BMGetHandleSize (reinterpret_cast<GSConstHandle> (h)) : 0;
		if (bytes % sizeof (T) != 0 || (bytes && *h == nullptr)) { valid = false; return 0; }
		return bytes / sizeof (T);
	}
	template<class T> size_t ArrayCount (T* p)
	{
		const auto bytes = p != nullptr ? BMGetPtrSize (reinterpret_cast<GSConstPtr> (p)) : 0;
		if (bytes % sizeof (T) != 0) valid = false;
		Add (bytes);
		return bytes / sizeof (T);
	}
	void Note (const API_NoteType& n)
	{
		Fields (n.notePen, n.noteFont, n.noteLayer, n.noteSize, n.noteAngle, n.pos, n.contentType, n.fixPos,
			n.faceBits, n.opaque, n.frame, n.backgroundPen, n.framePen, n.useLeaderLine, n.anchorAtTextEnd,
			n.begC, n.midC, n.endC, n.leaderPen, n.leaderLineType, n.leaderShape, n.arrowData, n.anchorPoint,
			n.just, n.widthFactor, n.spacingFactor, n.rowAnchor, n.effectBits);
		Unicode (n.contentUStr);
		if (n.contentUStr == nullptr) Fixed (n.content);
	}
	template<class T> void Stroke (const T& v, bool reverse = false)
	{
		auto a = v.arrowData;
		if (reverse) std::swap (a.begArrow, a.endArrow);
		Fields (v.linePen, v.ltypeInd, v.roomSeparator, v.determination, a, v.penWeight);
	}
	void Polygon (const API_Polygon& p, const API_ElementMemo& m)
	{
		if (p.nCoords < 2 || p.nArcs < 0 || p.nSubPolys < 1 ||
			Count (m.coords) != size_t (p.nCoords) + 1 || Count (m.pends) != size_t (p.nSubPolys) + 1 ||
			Count (m.parcs) != size_t (p.nArcs) || (*m.pends)[p.nSubPolys] != p.nCoords) {
			valid = false; return;
		}
		Fields (p.nCoords, p.nSubPolys, p.nArcs);
		for (Int32 i = 1; i <= p.nCoords; ++i) Add ((*m.coords)[i]);
		for (Int32 i = 1; i <= p.nSubPolys; ++i) Add ((*m.pends)[i]);
		for (Int32 i = 0; i < p.nArcs; ++i) {
			const auto& arc = (*m.parcs)[i];
			Fields (arc.begIndex, arc.endIndex, arc.arcAngle);
		}
	}
	void Text (const API_TextType& t, const API_ElementMemo& m)
	{
		Fields (t.pen, t.faceBits, t.font, t.fixedAngle, t.anchor, t.just, t.size, t.spacing, t.angle,
			t.effectsBits, t.widthFactor, t.charSpaceFactor, t.fixedSize, t.usedContour,
			t.usedFill, t.contourPen, t.fillPen, t.loc, t.width, t.height, t.nonBreaking, t.multiStyle,
			t.useEolPos, t.nLine, t.contourOffset, t.flipEnabled);
#if defined (ServerMainVers_2800)
		if (!m.textContent) { valid = false; return; }
		Unicode (m.textContent);
#else
		Add (t.charCode);
		if (Count (m.textContent) < 2) { valid = false; return; }
		Blob (m.textContent);
#endif
		Blob (reinterpret_cast<GSHandle> (m.textLineStarts));
		const size_t count = Count (m.paragraphs);
		if (t.multiStyle && count == 0) valid = false;
		Add (count);
		for (size_t i = 0; i < count; ++i) {
			const auto& p = (*m.paragraphs)[i];
			Fields (p.from, p.range, p.just, p.firstIndent, p.indent, p.rightIndent, p.spacing, p.width, p.height);
			const auto tabs = ArrayCount (p.tab);
			for (size_t j = 0; j < tabs; ++j) Fields (p.tab[j].type, p.tab[j].pos);
			const auto runs = ArrayCount (p.run);
			for (size_t j = 0; j < runs; ++j) {
				const auto& r = p.run[j];
				Fields (r.from, r.range, r.pen, r.faceBits, r.font, r.effectBits, r.size);
			}
			const auto ends = ArrayCount (p.eolPos);
			for (size_t j = 0; j < ends; ++j) Add (p.eolPos[j]);
		}
	}
	void Symbol (const API_ObjectType& s, const API_ElementMemo& m)
	{
		Fields (s.libInd, s.pos, s.pen, s.ltypeInd, s.mat, s.sectFill, s.sectFillPen, s.sectBGPen,
			s.sectContPen, s.useObjPens, s.useObjLtypes, s.useObjMaterials, s.reflected, s.useXYFixSize,
			s.useObjSectAttrs, s.fixPoint, s.angle, s.level, s.xRatio, s.yRatio, s.offset, s.fixedAngle,
			s.visibility.showOnHome, s.visibility.showAllAbove, s.visibility.showAllBelow,
			s.visibility.showRelAbove, s.visibility.showRelBelow, s.isAutoOnStoryVisibility);
		const auto count = Count (m.params);
		if (!count || s.libInd <= 0) valid = false;
		Add (count);
		for (size_t i = 0; i < count; ++i) {
			const auto& v = (*m.params)[i];
			Fields (v.index, v.typeID, v.typeMod, v.dim1, v.dim2, v.flags);
			Fixed (v.name);
			Fixed (v.valueDescription);
			Blob (v.arrayDescriptions);
			if (v.typeID == APIParT_Dictionary) { valid = false; return; }
			if (v.typeMod == API_ParArray) {
				if (!v.value.array) valid = false;
				Blob (v.value.array);
			} else if (v.typeMod != API_ParSimple) valid = false;
			else if (v.typeID == APIParT_CString) Fixed (v.value.uStr);
			else if (v.typeID != APIParT_Title && v.typeID != APIParT_Separator) Add (v.value.real);
		}
	}
	void Dimension (const API_DimensionType& d, const API_ElementMemo& m)
	{
		if (d.nDimElem < 2 || Count (m.dimElems) != size_t (d.nDimElem)) { valid = false; return; }
		Fields (d.linPen, d.textPos, d.textWay, d.dimAppear, d.detailedHoleDim, d.nominalHoleDim,
			d.compAutoThick, d.defStaticDim, d.defWitnessForm, d.defWitnessVal, d.markerData,
			d.ed_dimForm, d.ed_arrowAng, d.ed_arrowFill, d.ed_arrowUp, d.ed_needPlus, d.usedIn3D,
			d.horizontalText, d.onlyDimensionText, d.ed_origin, d.ed_circleLevelDimensionFill,
			d.refC, d.direction, d.arcBase, d.nDimElem, d.refC3D, d.direction3D, d.normVect3D,
			d.dimLayout, d.pushNeighborEnabled, d.placeUnderEnabled, d.advanced, d.clipOtherSide);
		Note (d.defNote);
		for (Int32 i = 0; i < d.nDimElem; ++i) {
			const auto& v = (*m.dimElems)[i];
			Fields (v.base, v.witnessVal, v.witnessForm, v.fixedPos, v.pos, v.dimVal, v.pos3D);
			Note (v.note);
		}
	}

public:
	std::string Build (const API_Element& e, const API_ElementMemo& m, bool across, bool solidLine = false)
	{
		valid = true;
		data.clear ();
		const auto& h = e.header;
		Fields (h.type, h.floorInd, h.renovationStatus, h.renovationFilterGuid, h.drwIndex);
		if (!across) Add (h.layer);
		Unicode (m.elemInfoString);
		switch (h.type.typeID) {
			case API_LineID: {
				const auto& v = e.line;
				// Reversing a symbol line can flip its graphics. A pattern can also change phase.
				const bool rev = solidLine && (v.begC.x > v.endC.x || (v.begC.x == v.endC.x && v.begC.y > v.endC.y));
				Stroke (v, rev);
				Fields (rev ? v.endC : v.begC, rev ? v.begC : v.endC);
				break;
			}
			case API_PolyLineID:
				Stroke (e.polyLine);
				Add (e.polyLine.drawSegmentMode);
				Polygon (e.polyLine.poly, m);
				break;
			case API_ArcID:
			case API_CircleID: {
				const auto& a = h.type.typeID == API_CircleID ? e.circle : e.arc;
				Stroke (a);
				Fields (a.origC, a.r, a.angle, a.ratio, a.begAng, a.endAng, a.reflected, a.whole);
				break;
			}
			case API_HotspotID:
				Fields (e.hotspot.pos, e.hotspot.height, e.hotspot.pen);
				break;
			case API_SplineID: {
				Stroke (e.spline);
				Fields (e.spline.autoSmooth, e.spline.closed);
				const auto count = Count (m.coords);
				const auto dirs = Count (m.bezierDirs);
				if (count < 2 || (count != dirs && !(e.spline.autoSmooth && dirs == 0))) return {};
				Fields (count, dirs);
				for (size_t i = 0; i < count; ++i) Add ((*m.coords)[i]);
				for (size_t i = 0; i < dirs; ++i) {
					const auto& v = (*m.bezierDirs)[i];
					Fields (v.lenPrev, v.lenNext, v.dirAng);
				}
				break;
			}
			case API_HatchID: {
				const auto& v = e.hatch;
				Fields (v.contPen, v.hatchType, v.hatchFlags, v.fillPen, v.fillBGPen, v.fillInd,
					v.buildingMaterial, v.ltypeInd, v.roomSpecial, v.showArea, v.determination, v.penWeight,
					v.backgroundRGB, v.foregroundRGB);
				const auto& o = v.hatchOrientation;
				Fields (o.type, o.version, o.flags, o.origo, o.matrix00, o.matrix01, o.matrix10, o.matrix11, o.innerRadius);
				Note (v.note);
				Polygon (v.poly, m);
				break;
			}
			case API_TextID:
				Add (e.text.owner);
				Text (e.text, m);
				break;
			case API_LabelID: {
				const auto& v = e.label;
				Fields (v.labelClass, v.textWay, v.font, v.faceBits, v.flipEnabled, v.nonBreaking, v.textSize,
					v.useBgFill, v.fillBgPen, v.effectsBits, v.pen, v.ltypeInd, v.contourOffset, v.framed,
					v.hasLeaderLine, v.arrowData, v.anchorPoint, v.leaderShape, v.squareRootAngle,
					v.parentType, v.parent, v.begC, v.midC, v.endC, v.hideWithBaseElem);
				if (v.labelClass == APILblClass_Text) Text (v.u.text, m);
				else if (v.labelClass == APILblClass_Symbol) Symbol (v.u.symbol, m);
				else return {};
				break;
			}
			case API_DimensionID: Dimension (e.dimension, m); break;
			case API_RadialDimensionID: {
				const auto& d = e.radialDimension;
				Fields (d.linPen, d.textPos, d.textWay, d.showOrigo, d.onlyDimensionText, d.markerData,
					d.base, d.endC, d.dimVal);
				Unicode (d.prefixUStr);
				if (!d.prefixUStr) Fixed (d.prefix);
				Note (d.note);
				break;
			}
			case API_LevelDimensionID: {
				const auto& d = e.levelDimension;
				Fields (d.pen, d.dimForm, d.needPlus, d.staticLevel, d.markerSize, d.angle, d.loc, d.level,
					d.parentType, d.parentGuid, d.origin);
				Note (d.note1);
				Note (d.note2);
				break;
			}
			case API_AngleDimensionID: {
				const auto& d = e.angleDimension;
				Fields (d.linPen, d.smallArc, d.onlyDimensionText, d.textPos, d.textWay, d.witnessForm,
					d.witnessVal, d.markerData, d.pos, d.origo, d.dimVal, d.radius);
				for (const auto& b : d.base) Add (b);
				Note (d.note);
				break;
			}
			default: return {};
		}
		return valid ? std::move (data) : std::string ();
	}
};

} }
