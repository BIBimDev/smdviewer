// Standalone investigation probe, based on the GEO-05-INV01-ADD01 diagnostic.
// The S6 branch applies the owner's approval for that fixture only.
// See ../GEO-05-INVESTIGATION.md for evidence, limits and reproduction.

#include "smd/parser.hpp"
#include "smd_parametric/classification.hpp"
#include "smd_parametric/occt_adapter.hpp"

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_BooleanOperation.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepGProp.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <NCollection_IndexedMap.hxx>
#include <NCollection_List.hxx>
#include <TopExp.hxx>
#include <TopTools_ShapeMapHasher.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Iterator.hxx>
#include <gp_Ax2.hxx>
#include <gp_Vec.hxx>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <numeric>
#include <set>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace g = smd_geometry;
namespace p = smd_parametric;
using Map = NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher>;
using Triple = std::array<double, 3>;
struct Bounds { Triple lo{}, hi{}; };
constexpr auto tol = g::distanceToleranceMm;

Map subshapes(const TopoDS_Shape& shape, TopAbs_ShapeEnum kind) {
    Map result;
    TopExp::MapShapes(shape, kind, result);
    return result;
}

std::ostream& operator<<(std::ostream& out, const Triple& xyz) {
    return out << '(' << xyz[0] << ',' << xyz[1] << ',' << xyz[2] << ')';
}

Triple minus(const Triple& a, const Triple& b) {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
}

Triple xyz(const p::SourceLocalTranslation& position) {
    return {position.xMm, position.yMm, position.zMm};
}

Bounds bounds(const TopoDS_Shape& shape) {
    Bnd_Box box;
    BRepBndLib::AddOptimal(shape, box, false, false);
    if (box.IsVoid() || box.IsOpen()) throw std::runtime_error("void/open bounds");
    Bounds result;
    box.Get(result.lo[0], result.lo[1], result.lo[2], result.hi[0], result.hi[1], result.hi[2]);
    for (int i=0; i<3; ++i) {
        if (!std::isfinite(result.lo[i]) || !std::isfinite(result.hi[i])) {
            throw std::runtime_error("nonfinite bounds");
        }
    }
    return result;
}

TopoDS_Solid box(const Triple& lo, const Triple& dims) {
    BRepPrimAPI_MakeBox maker(gp_Pnt(lo[0],lo[1],lo[2]), dims[0], dims[1], dims[2]);
    const auto result = maker.Solid();
    if (!maker.IsDone() || result.IsNull()) throw std::runtime_error("box construction");
    return result;
}

TopoDS_Solid featureBox(int axis, const Triple& relativeStart, const Triple& bOrigin,
                       const Triple& dimensions) {
    const gp_Dir n(axis==0 ? 1 : 0, axis==1 ? 1 : 0, 0);
    const gp_Dir u(axis==1 ? 1 : 0, axis==0 ? 1 : 0, 0);
    const gp_Dir v=n.Crossed(u);
    const double bu=dimensions[1-axis];
    const double bv=dimensions[2];
    const double length=dimensions[axis];
    gp_Pnt corner(relativeStart[0]+bOrigin[0], relativeStart[1]+bOrigin[1],
                  relativeStart[2]+bOrigin[2]);
    corner.Translate(gp_Vec(u)*(-bu/2) + gp_Vec(v)*(-bv/2));
    BRepPrimAPI_MakeBox maker(gp_Ax2(corner,n,u),bu,bv,length);
    const auto result=maker.Solid();
    if (!maker.IsDone() || result.IsNull()) throw std::runtime_error("oriented feature box construction");
    return result;
}

Triple startSection(const Bounds& bounds, int axis) {
    Triple start{std::midpoint(bounds.lo[0],bounds.hi[0]),
                 std::midpoint(bounds.lo[1],bounds.hi[1]),
                 std::midpoint(bounds.lo[2],bounds.hi[2])};
    start[axis]=bounds.lo[axis];
    return start;
}

std::string snapshot(const TopoDS_Shape& body) {
    std::ostringstream out;
    BRepTools::Write(body, out, true, true, TopTools_FormatVersion_VERSION_3);
    for (auto kind : {TopAbs_SOLID, TopAbs_SHELL, TopAbs_FACE, TopAbs_WIRE, TopAbs_EDGE, TopAbs_VERTEX}) {
        const auto shapes = subshapes(body, kind);
        for (int i=1; i<=shapes.Extent(); ++i) {
            const auto& s = shapes(i);
            out << s.Free() << s.Modified() << s.Checked() << s.Orientable() << s.Closed()
                << s.Infinite() << s.Convex() << ';';
        }
    }
    return out.str();
}

double area(const TopoDS_Shape& shape) {
    GProp_GProps props;
    BRepGProp::SurfaceProperties(shape, props);
    const auto a = props.Mass();
    if (!(std::isfinite(a) && a>0)) throw std::runtime_error("nonpositive or nonfinite face area");
    return a;
}

TopoDS_Shape booleanPair(const TopoDS_Shape& left, const TopoDS_Shape& right,
                         BOPAlgo_Operation operation) {
    BRepBuilderAPI_Copy l(left, true, false), r(right, true, false);
    if (!l.IsDone() || !r.IsDone() || l.Shape().IsNull() || r.Shape().IsNull()) {
        throw std::runtime_error("diagnostic Boolean operand copy failed");
    }
    NCollection_List<TopoDS_Shape> args, tools;
    args.Append(l.Shape());
    tools.Append(r.Shape());
    BRepAlgoAPI_BooleanOperation op;
    op.SetArguments(args);
    op.SetTools(tools);
    op.SetOperation(operation);
    op.SetNonDestructive(true);
    op.SetRunParallel(false);
    op.SetFuzzyValue(g::booleanToleranceMm);
    op.Build();
    if (!op.IsDone() || op.HasErrors() || op.HasWarnings() || op.Shape().IsNull() ||
        op.FuzzyValue() != g::booleanToleranceMm) {
        std::ostringstream out;
        op.DumpErrors(out);
        op.DumpWarnings(out);
        throw std::runtime_error("diagnostic Boolean failed: "+out.str());
    }
    return op.Shape();
}

double commonArea(const TopoDS_Shape& left, const TopoDS_Shape& right) {
    const auto common = booleanPair(left,right,BOPAlgo_COMMON);
    const auto pieces = subshapes(common,TopAbs_FACE);
    double sum = 0;
    for (int i=1; i<=pieces.Extent(); ++i) sum += area(pieces(i));
    return sum;
}

bool onSlab(const Bounds& extent, int axis, double plane) {
    return std::abs(extent.lo[axis]-plane)<=tol && std::abs(extent.hi[axis]-plane)<=tol;
}

struct DirectedResidual {
    std::vector<TopoDS_Solid> solids;
    double volume = 0;
};

void collectResidual(const TopoDS_Shape& shape, DirectedResidual& result) {
    if (shape.ShapeType() == TopAbs_SOLID) {
        const auto solid = TopoDS::Solid(shape);
        result.volume += g::validatedSolidVolumeMm3(solid);
        result.solids.push_back(solid);
    } else if (shape.ShapeType() == TopAbs_COMPOUND) {
        for (TopoDS_Iterator it(shape); it.More(); it.Next()) collectResidual(it.Value(), result);
    } else {
        throw std::runtime_error("unexpected nonsolid directed residual");
    }
}

DirectedResidual difference(const TopoDS_Shape& left, const TopoDS_Shape& right) {
    DirectedResidual result;
    collectResidual(booleanPair(left,right,BOPAlgo_CUT),result);
    return result;
}

bool isEmpty(const DirectedResidual& result) {
    return result.solids.empty();
}

void printDifference(const char* label, const DirectedResidual& result) {
    std::cout << " D12 " << label << " solids=" << result.solids.size()
              << " volume=" << result.volume << '\n';
    for (std::size_t i=0; i<result.solids.size(); ++i) {
        const auto& solid = result.solids[i];
        const auto ext = bounds(solid);
        std::cout << "  RESIDUAL " << i << " bounds=" << ext.lo << ".." << ext.hi
                  << " V/E/F=" << subshapes(solid,TopAbs_VERTEX).Extent() << '/'
                  << subshapes(solid,TopAbs_EDGE).Extent() << '/'
                  << subshapes(solid,TopAbs_FACE).Extent()
                  << " volume=" << g::validatedSolidVolumeMm3(solid) << '\n';
        const auto vertices = subshapes(solid,TopAbs_VERTEX);
        for (int j=1; j<=vertices.Extent(); ++j) {
            const auto point = BRep_Tool::Pnt(TopoDS::Vertex(vertices(j)));
            std::cout << "   VERTEX " << Triple{point.X(),point.Y(),point.Z()} << '\n';
        }
    }
}

TopoDS_Solid triangularPrism(double outer, double innerBottom, const Bounds& ext) {
    BRepBuilderAPI_MakePolygon triangle;
    triangle.Add(gp_Pnt(outer,ext.lo[1],ext.lo[2]));
    triangle.Add(gp_Pnt(innerBottom,ext.lo[1],ext.lo[2]));
    triangle.Add(gp_Pnt(outer,ext.lo[1],ext.hi[2]));
    triangle.Close();
    if (!triangle.IsDone()) throw std::runtime_error("wedge section wire failed");
    BRepBuilderAPI_MakeFace face(triangle.Wire(),true);
    if (!face.IsDone()) throw std::runtime_error("wedge section face failed");
    BRepPrimAPI_MakePrism prism(face.Face(),gp_Vec(0,ext.hi[1]-ext.lo[1],0),true,true);
    if (!prism.IsDone() || prism.Shape().ShapeType()!=TopAbs_SOLID) {
        throw std::runtime_error("independent wedge prism failed");
    }
    return TopoDS::Solid(prism.Shape());
}

Bounds horizontalCap(const TopoDS_Solid& body, double z) {
    const auto faces=subshapes(body,TopAbs_FACE);
    int count=0;
    Bounds result;
    for (int i=1; i<=faces.Extent(); ++i) {
        const auto face=TopoDS::Face(faces(i));
        if (BRepAdaptor_Surface(face).GetType()!=GeomAbs_Plane) continue;
        const auto bb=bounds(face);
        if (onSlab(bb,2,z)) {
            ++count;
            result=bb;
        }
    }
    if (count!=1) throw std::runtime_error("S6 expected one face per horizontal cap");
    return result;
}

void checkS6(const TopoDS_Solid& reference, const TopoDS_Solid& envelope,
              const TopoDS_Solid& b, const Triple& bOrigin, const std::set<int>& openings,
              const DirectedResidual& addedVoid) {
    if (openings!=std::set<int>{1}) throw std::runtime_error("S6 expected sole Y sweep opening");
    const auto ext=bounds(reference);
    const auto dim=minus(ext.hi,ext.lo);
    const auto lower=horizontalCap(reference,ext.lo[2]);
    const auto upper=horizontalCap(reference,ext.hi[2]);
    const auto start=startSection(ext,1);
    const auto shift=minus(start,bOrigin);
    const auto regenerated=featureBox(1,shift,bOrigin,dim);
    const auto q=g::verifySolidEquivalence(envelope,regenerated);
    const auto miss=g::validatedSolidVolumeMm3(reference);
    const auto envelopeVol=g::validatedSolidVolumeMm3(envelope);
    const auto fromRef=difference(reference,regenerated);
    const auto toB=difference(regenerated,b);
    printDifference("R-minus-regenerated",fromRef);
    printDifference("regenerated-minus-B",toB);
    if (!isEmpty(fromRef) || !isEmpty(toB)) throw std::runtime_error("regenerated envelope containment failed");
    const auto left=lower.lo[0]-ext.lo[0];
    const auto right=ext.hi[0]-lower.hi[0];
    const auto upperLeft=upper.lo[0]-ext.lo[0];
    const auto upperRight=ext.hi[0]-upper.hi[0];
    std::cout << " D12 S6 caps lower-width=" << lower.hi[0]-lower.lo[0]
              << " upper-width=" << upper.hi[0]-upper.lo[0]
              << " height=" << dim[2] << " Y-length=" << dim[1]
              << " lateral lower L/R=" << left << '/' << right
              << " upper L/R=" << upperLeft << '/' << upperRight << '\n';
    std::cout << " D12 S6 params axis=+Y profile=(" << dim[0] << ',' << dim[2]
              << ") length=" << dim[1] << " start-source=" << start << " start-B=" << shift
              << " exact-to-envelope coverage=" << q.sourceFacesCovered << '/' << q.reconstructedFacesCovered
              << " directed-residuals=" << q.sourceMinusReconstructedSolids << '/'
              << q.reconstructedMinusSourceSolids << " dV=" << q.volumeDifferenceMm3 << '\n';
    if (addedVoid.solids.size()!=2) throw std::runtime_error("S6 expected two wedge solids");
    std::set<bool> found;
    for (const auto& wedge : addedVoid.solids) {
        const bool negative=bounds(wedge).hi[0]<start[0];
        found.insert(negative);
        const auto expected=negative ? triangularPrism(ext.lo[0],lower.lo[0],ext)
                                     : triangularPrism(ext.hi[0],lower.hi[0],ext);
        const auto w=g::verifySolidEquivalence(wedge,expected);
        const double analytical=0.5*(negative ? left : right)*dim[2]*dim[1];
        if (std::abs(g::validatedSolidVolumeMm3(wedge)-analytical)>g::reconstructionVolumeToleranceMm3) {
            throw std::runtime_error("S6 lateral wedge volume differs from analytical geometry");
        }
        std::cout << " D12 S6 " << (negative?"negative-X":"positive-X")
                  << " triangular-prism check PASS coverage=" << w.sourceFacesCovered << '/'
                  << w.reconstructedFacesCovered << " analytical-volume=" << analytical << '\n';
    }
    if (found.size()!=2 || std::abs(miss-51300000)>g::reconstructionVolumeToleranceMm3 ||
        std::abs(envelopeVol-56430000)>g::reconstructionVolumeToleranceMm3 ||
        std::abs(addedVoid.volume-5130000)>g::reconstructionVolumeToleranceMm3 ||
        std::abs(envelopeVol-miss-addedVoid.volume)>g::reconstructionVolumeToleranceMm3 ||
        std::abs(left-20)>tol || std::abs(right-20)>tol || std::abs(upperLeft)>tol ||
        std::abs(upperRight)>tol) throw std::runtime_error("S6 analytical control mismatch");

    auto smallerDims=dim;
    smallerDims[0]-=1;
    const auto smaller=box(ext.lo,smallerDims);
    const auto undersize=difference(reference,smaller);
    printDifference("negative-control R-minus-undersized",undersize);
    if (isEmpty(undersize) || !isEmpty(difference(smaller,b))) {
        throw std::runtime_error("nonconservative undersized envelope control failed");
    }

    auto outsideDims=dim;
    outsideDims[2]+=1;
    const auto outside=box(ext.lo,outsideDims);
    const auto outsideB=difference(outside,b);
    printDifference("negative-control oversized-minus-B",outsideB);
    if (isEmpty(outsideB) || !isEmpty(difference(reference,outside))) {
        throw std::runtime_error("outside-B envelope control failed");
    }
}

void assessEnvelope(const TopoDS_Solid& reference, const TopoDS_Solid& envelope,
                    const TopoDS_Solid& b, const Triple& bOrigin, const std::set<int>& openings,
                    bool s6) {
    const double referenceVol=g::validatedSolidVolumeMm3(reference);
    const double envelopeVol=g::validatedSolidVolumeMm3(envelope);
    const auto missed=difference(reference,envelope);
    const auto outside=difference(envelope,b);
    const auto excess=difference(envelope,reference);
    std::cout << " D12 valid R/Rh volume=" << referenceVol << '/' << envelopeVol << '\n';
    printDifference("R-minus-Rh",missed);
    printDifference("Rh-minus-B",outside);
    printDifference("Rh-minus-R",excess);
    if (!isEmpty(missed) || !isEmpty(outside)) {
        std::cout << " D12 STATUS UNSUPPORTED-ENVELOPE\n";
        if (s6) throw std::runtime_error("S6 directed containment check failed");
        return;
    }
    if (s6) {
        checkS6(reference,envelope,b,bOrigin,openings,excess);
        std::cout << " D12 STATUS AUTHORIZED-CONSERVATIVE-PASS\n";
    } else {
        std::cout << " D12 STATUS GEOMETRICALLY-CONSERVATIVE-ONLY (authorization and engineering suitability open)\n";
    }
}


void feature(const std::string& label, char role, const TopoDS_Solid& body,
             const double geo03Volume, const TopoDS_Solid& principal, const Triple& bOrigin, bool s6 = false) {
    const auto before = snapshot(body);
    const auto bBefore = snapshot(principal);
    const auto bBounds = bounds(principal);
    const auto ext = bounds(body);
    const auto dim = minus(ext.hi,ext.lo);
    const auto analytic = dim[0]*dim[1]*dim[2];
    const auto vol = g::validatedSolidVolumeMm3(body);
    const auto faces = subshapes(body,TopAbs_FACE);
    const auto edges = subshapes(body,TopAbs_EDGE);
    const auto vertices = subshapes(body,TopAbs_VERTEX);
    bool straight = true;
    for (int i=1; i<=edges.Extent(); ++i) {
        straight = straight && (BRepAdaptor_Curve(TopoDS::Edge(edges(i))).GetType()==GeomAbs_Line);
    }
    std::cout << "FEATURE " << role << ' ' << label
              << " source=" << ext.lo << ".." << ext.hi
              << " relative=" << minus(ext.lo,bOrigin) << ".." << minus(ext.hi,bOrigin)
              << " xyz=" << dim << " V/E/F=" << vertices.Extent() << '/' << edges.Extent() << '/' << faces.Extent()
              << " measured=" << vol << " box=" << analytic << " geo03=" << geo03Volume
              << " all_linear=" << straight << '\n';
    std::array<int,6> exteriorCounts{};
    bool allExterior = true;
    for (int i=1; i<=faces.Extent(); ++i) {
        const auto face = TopoDS::Face(faces(i));
        const auto fBounds = bounds(face);
        const BRepAdaptor_Surface surface(face);
        if (surface.GetType()!=GeomAbs_Plane) {
            allExterior = false;
            std::cout << " FACE " << i-1 << " nonplanar-type=" << surface.GetType() << '\n';
            continue;
        }
        const auto plane = surface.Plane();
        auto n = plane.Axis().Direction();
        if (face.Orientation()==TopAbs_REVERSED) n.Reverse();
        double a=0,b=0,c=0,d=0;
        plane.Coefficients(a,b,c,d);
        const Triple norm{n.X(),n.Y(),n.Z()};
        int axis = 0;
        for (int j=1; j<3; ++j) if (std::abs(norm[j])>std::abs(norm[axis])) axis=j;
        const auto side = norm[axis]>0 ? 1 : 0;
        const auto boundary = side ? ext.hi[axis] : ext.lo[axis];
        const bool exterior = onSlab(fBounds,axis,boundary);
        allExterior = allExterior && exterior;
        if (exterior) ++exteriorCounts[2*axis+side];
        std::cout << " FACE " << i-1 << " outward=" << norm << " plane="
                  << '(' << a << ',' << b << ',' << c << ',' << d << ')'
                  << " area=" << area(face) << " projected-side=" << (side?'+':'-') << "XYZ"[axis]
                  << " body_extreme=" << exterior << '\n';
    }
    const bool allSix = std::ranges::all_of(exteriorCounts,[](int c){return c>0;});
    const auto independent = box(ext.lo,dim);
    bool equivalent = false;
    try {
        const auto q = g::verifySolidEquivalence(body,independent);
        equivalent = true;
        std::cout << " BOX-QUAL PASS residual=" << q.sourceMinusReconstructedSolids << '/'
                  << q.reconstructedMinusSourceSolids << " coverage=" << q.sourceFacesCovered << '/'
                  << faces.Extent() << ',' << q.reconstructedFacesCovered << "/6"
                  << " dV=" << q.volumeDifferenceMm3 << '\n';
    } catch (const std::exception& e) {
        // The investigated nonrectangular bodies have actual solid residuals.
        // Surface inconclusive verifier failures as probe failures.
        if (std::string_view(e.what()).find("[verify-residuals]") == std::string_view::npos) {
            throw;
        }
        std::cout << " BOX-QUAL FAIL " << e.what() << '\n';
    }
    const bool rectangular = straight && allExterior && allSix && equivalent &&
                             std::abs(vol-analytic)<=g::reconstructionVolumeToleranceMm3;
    std::cout << " FAMILY " << (rectangular ? "RECTANGULAR" :
        (straight && allExterior && allSix ? "QUALIFICATION-FAILED" : "UNSUPPORTED-BOUNDARY")) << '\n';

    std::set<int> axes;
    int sweepSides=0;
    int caps=0;
    const auto pFaces=subshapes(principal,TopAbs_FACE);
    for (int j=1; j<=pFaces.Extent(); ++j) {
        const auto baseFace=TopoDS::Face(pFaces(j));
        const auto bb=bounds(baseFace);
        int axis=0;
        while (axis<3 && bb.lo[axis]!=bb.hi[axis]) ++axis;
        if (axis==3) throw std::runtime_error("unexpected principal face geometry");
        const double plane=bb.lo[axis];
        const bool plus=plane==bBounds.hi[axis];
        double common=0;
        for (int i=1; i<=faces.Extent(); ++i) {
            if (onSlab(bounds(faces(i)),axis,plane)) common+=commonArea(faces(i),baseFace);
        }
        if (common>0) {
            if (axis<2) {
                axes.insert(axis);
                ++sweepSides;
            } else {
                ++caps;
            }
            std::cout << " CONTACT " << (axis<2 ? "sweep " : "cap ") << (plus?'+':'-') << "XYZ"[axis]
                      << '=' << plane << " relative-plane=" << plane-bOrigin[axis] << " area=" << common << '\n';
        }
    }
    std::cout << " CONTACT-COUNTS sweep=" << sweepSides << " caps=" << caps << '\n';
    if (rectangular && (role=='R' || sweepSides==1)) {
        const int axis=axes.empty() ? 0 : *axes.begin();
        const auto origin=startSection(ext,axis);
        const auto placed=featureBox(axis,minus(origin,bOrigin),bOrigin,dim);
        const auto placementCheck=g::verifySolidEquivalence(body,placed);
        std::cout << " PLACED-BOX PASS residual=" << placementCheck.sourceMinusReconstructedSolids
                  << '/' << placementCheck.reconstructedMinusSourceSolids << " coverage="
                  << placementCheck.sourceFacesCovered << '/' << faces.Extent() << ','
                  << placementCheck.reconstructedFacesCovered << "/6"
                  << " dV=" << placementCheck.volumeDifferenceMm3 << '\n';
        if (role=='R' && axes.size()!=1) {
            const auto alternative=featureBox(1,minus(startSection(ext,1),bOrigin),bOrigin,dim);
            (void)g::verifySolidEquivalence(body,alternative);
            std::cout << " ALTERNATIVE +Y geometrically equivalent; canonical metadata is +X under proposed policy\n";
        }
        std::cout << " AXIS box_geometry=XY sweep_opening_or_attachment_axes=";
        if (axes.empty()) std::cout << "none";
        for (int ax : axes) std::cout << "XY"[ax];
        std::cout << " selected=+" << "XY"[axis] << " profile=(" << dim[1-axis] << ',' << dim[2]
                  << ") L=" << dim[axis] << " start-source=" << origin
                  << " start-relative=" << minus(origin,bOrigin) << '\n';
    } else {
        std::cout << " AXIS not-assigned\n";
    }
    if (role=='R' && !rectangular) assessEnvelope(body,independent,principal,bOrigin,axes,s6);
    if (s6 && rectangular) throw std::runtime_error("S6 tapered reduction was expected");
    if (snapshot(body)!=before || snapshot(principal)!=bBefore) {
        throw std::runtime_error("diagnostic changed input body or B");
    }
    std::cout << " INPUT-PRESERVATION PASS\n";
}

bool specimen(const std::filesystem::path& file, int expectA, int expectR) {
    const bool accepted=expectA>=0;
    std::cout << "\nSPECIMEN " << file.filename().string() << (accepted?" accepted":" exploratory") << '\n';
    std::string stage="GEO-00";
    try {
        std::ifstream in(file,std::ios::binary);
        if (!in) throw std::runtime_error("cannot open specimen");
        const std::string text((std::istreambuf_iterator<char>(in)), {});
        const auto parsed=smd::parseSmd10125(text);
        const auto& source=parsed.geometry.brep;
        stage="GEO-01 faces";
        const auto faces=g::convertFaces(source);
        stage="GEO-02 shell";
        const auto shell=g::assembleShell(source,faces);
        stage="GEO-02 solid";
        const auto s=g::buildSolid(shell);
        const auto sBefore=snapshot(s.solid);
        stage="GEO-03A";
        const auto b=g::buildPrincipalPrismCandidate(s,source);
        const auto before=snapshot(b.solid);
        std::cout << " GEO-03A candidate source-face=" << b.supportingFaceOrdinal
                  << " bounds=" << Triple{b.minimumLocalMm.x,b.minimumLocalMm.y,b.minimumLocalMm.z}
                  << ".." << Triple{b.maximumLocalMm.x,b.maximumLocalMm.y,b.maximumLocalMm.z}
                  << " dimensions=" << Triple{b.dimensionsMm.x,b.dimensionsMm.y,b.dimensionsMm.z} << '\n';
        stage="GEO-03B/C";
        const auto decomp=g::decomposeBoolean(s,b);
        const auto& v=decomp.verification;
        std::cout << " DECOMPOSITION A=" << decomp.extensions.size() << " R=" << decomp.reductions.size()
                  << " residual=" << v.sourceMinusReconstructedSolids << '/' << v.reconstructedMinusSourceSolids
                  << " coverage=" << v.sourceFacesCovered << '/' << subshapes(s.solid,TopAbs_FACE).Extent()
                  << ',' << v.reconstructedFacesCovered << '/' << subshapes(decomp.reconstructed.solid,TopAbs_FACE).Extent()
                  << " dV=" << v.volumeDifferenceMm3 << '\n';
        if (accepted && (static_cast<int>(decomp.extensions.size())!=expectA ||
                         static_cast<int>(decomp.reductions.size())!=expectR)) {
            throw std::runtime_error("accepted specimen count mismatch");
        }
        stage="GEO-04";
        const auto model=p::recoverRectangularPrism(b);
        const auto generated=p::regenerateRectangularPrism(model);
        const auto q=p::qualifyRectangularPrism(model,b.solid,generated);
        const auto measured=bounds(b.solid);
        const auto origin=xyz(model.origin);
        std::cout << " PRINCIPAL source=" << measured.lo << ".." << measured.hi
                  << " xyz=" << minus(measured.hi,measured.lo) << " canonical-origin=" << origin
                  << " bx/by/L=" << model.type.bxMm << '/' << model.type.byMm << '/' << model.lengthMm
                  << " volume=" << q.reference.volumeMm3
                  << " residual=" << q.equivalence.sourceMinusReconstructedSolids << '/'
                  << q.equivalence.reconstructedMinusSourceSolids
                  << " coverage=" << q.equivalence.sourceFacesCovered << '/' << q.reference.boundedFaces
                  << ',' << q.equivalence.reconstructedFacesCovered << '/' << q.regenerated.boundedFaces
                  << " class=" << (p::classifyFilename(file.filename().string())==p::EngineeringClassification::Column)
                  << '\n';
        const auto report=[&](char role,const auto& parts) {
            for (std::size_t i=0; i<parts.size(); ++i) {
                stage=std::string("inventory ")+role+'['+std::to_string(i)+']';
                const auto& part=parts[i];
                feature(std::to_string(i),role,part.solid,part.volumeMm3,b.solid,origin,
                        role=='R' && i==0 && file.filename()=="COL_SINGLE-POCKET_DOUBLE-CORBEL.smd");
            }
        };
        report('A',decomp.extensions);
        report('R',decomp.reductions);
        if (snapshot(b.solid)!=before || snapshot(s.solid)!=sBefore) {
            throw std::runtime_error("pipeline changed B or S");
        }
        std::cout << " SPECIMEN-PROBE COMPLETE inputs S/B preserved\n";
        return true;
    } catch (const std::exception& e) {
        std::cout << " SPECIMEN-FAIL " << stage << ": " << e.what() << '\n';
    }
    return false;
}

void synthetic() {
    std::cout << "\nSYNTHETIC (independently constructed OCCT constituents)\n";
    const auto b=box({-10,-20,0},{20,40,100});
    const auto run=[&](const std::string& name,char role,const Triple& start,const Triple& dimensions) {
        const auto solid=box(start,dimensions);
        feature(name,role,solid,g::validatedSolidVolumeMm3(solid),b,{0,0,0});
    };
    run("attach-positive-X",'A',{10,-3,13},{3,8,7});
    run("attach-negative-X",'A',{-13,-3,13},{3,8,7});
    run("attach-positive-Y",'A',{-4,20,13},{8,3,7});
    run("attach-negative-Y",'A',{-4,-23,13},{8,3,7});
    run("positive-X-partial-attachment",'A',{10,18,13},{3,8,7});
    run("edge-only-contact",'A',{10,20,13},{3,8,7});
    run("cap-only-contact",'A',{-4,-3,100},{8,6,7});
    run("one-X-opening",'R',{5,-3,13},{5,8,7});
    run("one-Y-opening",'R',{-4,16,13},{8,4,7});
    run("opposite-X-openings",'R',{-10,-3,13},{20,8,7});
    run("square-corner",'R',{5,15,13},{5,5,7});
    run("nonsquare-corner",'R',{5,12,13},{5,8,7});
    run("cap-only-opening",'R',{-4,-3,93},{8,6,7});
    run("enclosed-reduction",'R',{-4,-3,30},{8,6,7});

    const auto base=box({-2,-4,1},{8,7,6});
    const auto tool=box({5.875,-1,3},{1,2,2});
    const auto cut=booleanPair(base,tool,BOPAlgo_CUT);
    const auto solids=subshapes(cut,TopAbs_SOLID);
    if (solids.Extent()!=1) throw std::runtime_error("synthetic notch did not yield one solid");
    const auto notched=TopoDS::Solid(solids(1));
    const auto loss=g::validatedSolidVolumeMm3(base)-g::validatedSolidVolumeMm3(notched);
    if (!(loss>0 && loss<g::reconstructionVolumeToleranceMm3)) throw std::runtime_error("bad notch volume");
    const auto pairCheck=g::verifySolidEquivalence(notched,notched);
    std::cout << " SYNTH-NOTCH matching-notches equivalence=yes residual=" << pairCheck.sourceMinusReconstructedSolids
              << '/' << pairCheck.reconstructedMinusSourceSolids << " volume-loss=" << loss << '\n';
    bool rejected=false;
    try {
        (void)g::verifySolidEquivalence(notched,base);
    } catch (const std::runtime_error& e) {
        if (std::string(e.what()).find("[verify-residuals]")==std::string::npos) throw;
        rejected=true;
        std::cout << " SYNTH-NOTCH independent box rejected: " << e.what() << '\n';
    }
    if (!rejected) throw std::runtime_error("sub-1 mm^3 residual unexpectedly passed");
}

struct Specimen {
    const char* filename;
    int additions;
    int reductions;
};

constexpr Specimen originalSpecimens[] = {
    {"COL_PLAIN.smd", 0, 0},
    {"COL_SINGLE-POCKET.smd", 0, 1},
    {"COL_PLAIN_SINGLE-CORBEL.smd", 1, 0},
    {"COL_PLAIN_HALF-CORBEL.smd", 1, 0},
    {"COL_SINGLE-POCKET_SINGLE-CORBEL_02.smd", 1, 1},
    {"COL_SINGLE-POCKET_DOUBLE-CORBEL.smd", 2, 1},
};

constexpr Specimen additionalSpecimens[] = {
    {"COL_1-POCKET_1-SIDECUT-HEAD_2-SIDES-VARIABLECORBEL.smd", -1, -1},
    {"COL_4-SIDES_VARIABLECORBEL.smd", -1, -1},
    {"COL_SINGLEPOCKET_2-SIDES-VARIABLECORBEL.smd", -1, -1},
    {"COL_SINGLESIDE-CUT-HEAD_2-SIDES-CRANECORBEL.smd", -1, -1},
    {"COL_SINGLESIDE-CUT-HEAD_3-SIDES-VARIABLECORBEL.smd", -1, -1},
    {"COL_STEPPED-HEAD_3-SIDES_DOUBLE-CORBEL.smd", -1, -1},
};

int inspect(const std::filesystem::path& root, std::span<const Specimen> inputs) {
    bool complete = true;
    for (const auto& input : inputs) {
        if (!specimen(root / input.filename, input.additions, input.reductions)) complete = false;
    }
    return complete ? 0 : 1;
}

int usage() {
    std::cerr << "Usage: geo05-inventory <Columns-directory> "
                 "<original|s6|additional|wide-head|synthetic>\n";
    return 2;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return usage();
    std::cout << std::setprecision(std::numeric_limits<double>::max_digits10) << std::boolalpha;
    const std::filesystem::path root = argv[1];
    const std::string_view mode = argv[2];
    if (mode == "original") return inspect(root, originalSpecimens);
    if (mode == "s6") return inspect(root, std::span(originalSpecimens).last(1));
    if (mode == "additional") return inspect(root, additionalSpecimens);
    if (mode == "wide-head") return specimen(root / "COL_PLAIN_WIDE-HEAD.smd", -1, -1) ? 0 : 1;
    if (mode != "synthetic") return usage();
    try {
        synthetic();
    } catch (const std::exception& error) {
        std::cout << " SYNTH-FAIL " << error.what() << '\n';
        return 1;
    }
    return 0;
}
