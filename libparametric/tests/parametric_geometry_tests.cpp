#include "smd_parametric/classification.hpp"
#include "smd_parametric/occt_adapter.hpp"
#include "smd/json.hpp"
#include "smd/parser.hpp"

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepGProp.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <Geom_Curve.hxx>
#include <Geom_Surface.hxx>
#include <NCollection_IndexedMap.hxx>
#include <Poly_Triangulation.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_ShapeMapHasher.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Iterator.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace smd_parametric;
using namespace smd_geometry;
using ShapeMap = NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher>;

void require(bool condition, const std::string& reason) {
    if (!condition) throw std::runtime_error(reason);
}

template<class Action>
void rejects(std::string_view label, std::string_view diagnostic, Action action) {
    try {
        action();
    } catch (const std::runtime_error& error) {
        require(std::string_view(error.what()).find(diagnostic) != std::string_view::npos,
                std::string(label) + ": unexpected diagnostic: " + error.what());
        std::cout << "PASS rejection of " << label << " (" << error.what() << ")\n";
        return;
    }
    throw std::runtime_error("expected rejection of " + std::string(label));
}

void near(double actual, double expected, const char* label, double tolerance = 1e-8) {
    if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance) {
        std::ostringstream message;
        message << std::setprecision(17) << label << ": " << actual << " versus " << expected;
        throw std::runtime_error(message.str());
    }
}

void nearPoint(const SourceLocalTranslation& actual, const SourceLocalTranslation& expected,
               const char* label) {
    near(actual.xMm, expected.xMm, label);
    near(actual.yMm, expected.yMm, label);
    near(actual.zMm, expected.zMm, label);
}

void nearBounds(const PrismBoundsMm& actual, const PrismBoundsMm& expected) {
    nearPoint(actual.minimum, expected.minimum, "minimum bounds");
    nearPoint(actual.maximum, expected.maximum, "maximum bounds");
}

PrismBoundsMm boundsOf(const TopoDS_Shape& shape) {
    Bnd_Box box;
    BRepBndLib::AddOptimal(shape, box, false, false);
    require(!box.IsVoid() && !box.IsOpen(), "expected finite shape bounds");
    PrismBoundsMm bounds;
    auto& [lo, hi] = bounds;
    box.Get(lo.xMm, lo.yMm, lo.zMm, hi.xMm, hi.yMm, hi.zMm);
    return bounds;
}

double volumeOf(const TopoDS_Shape& shape) {
    GProp_GProps properties;
    BRepGProp::VolumeProperties(shape, properties, true, false, false);
    return properties.Mass();
}

void appendOccurrence(std::ostream& out, const TopoDS_Shape& shape) {
    if (shape.IsNull()) {
        out << "null ";
        return;
    }
    out << shape.TShape().get() << ' ' << shape.Orientation() << ' ' << shape.Free() << shape.Locked()
        << shape.Modified() << shape.Checked() << shape.Orientable() << shape.Closed()
        << shape.Infinite() << shape.Convex() << ' ' << shape.Location().IsIdentity() << ' ';
    const auto transform = shape.Location().Transformation();
    for (int row = 1; row <= 3; ++row) {
        for (int column = 1; column <= 4; ++column) out << transform.Value(row, column) << ' ';
    }
}

const Geom_Surface* surfaceOf(const TopoDS_Shape& shape) {
    TopLoc_Location location;
    return BRep_Tool::Surface(TopoDS::Face(shape), location).get();
}

const Geom_Curve* curveOf(const TopoDS_Shape& shape) {
    TopLoc_Location location;
    double first, last;
    return BRep_Tool::Curve(TopoDS::Edge(shape), location, first, last).get();
}

void appendTopology(std::ostream& out, const TopoDS_Shape& shape) {
    appendOccurrence(out, shape);
    if (shape.ShapeType() == TopAbs_FACE) {
        const auto& face = TopoDS::Face(shape);
        TopLoc_Location location;
        out << surfaceOf(shape) << ' ' << BRep_Tool::Tolerance(face) << ' '
            << BRep_Tool::Triangulation(face, location).get() << ' ';
    } else if (shape.ShapeType() == TopAbs_EDGE) {
        out << curveOf(shape) << ' ' << BRep_Tool::Tolerance(TopoDS::Edge(shape)) << ' ';
    } else if (shape.ShapeType() == TopAbs_VERTEX) {
        out << BRep_Tool::Tolerance(TopoDS::Vertex(shape)) << ' ';
    }
    for (TopoDS_Iterator it(shape); it.More(); it.Next()) appendTopology(out, it.Value());
}

std::string shapeSnapshot(const TopoDS_Shape& shape) {
    std::ostringstream out;
    BRepTools::Write(shape, out, true, true, TopTools_FormatVersion_VERSION_3);
    out << std::hexfloat;
    appendTopology(out, shape);
    return out.str();
}

std::string correspondenceSnapshot(const SolidAssembly& assembly) {
    const auto& boundary = assembly.boundary;
    std::ostringstream out;
    out << std::hexfloat << assembly.volumeMm3 << ' ' << assembly.globallyReversed << ' ';
    appendOccurrence(out, boundary.shell);
    for (const auto& vertex : boundary.vertices) appendOccurrence(out, vertex);
    for (const auto& face : boundary.faces) appendOccurrence(out, face);
    for (const auto& edge : boundary.edges) {
        appendOccurrence(out, edge.edge);
        out << edge.firstVertex << ' ' << edge.secondVertex << ' ';
        for (const auto& use : edge.uses) {
            out << use.faceOrdinal << ' ' << use.loopPosition << ' ' << use.forward << ' ';
        }
    }
    for (const auto& loop : boundary.loopEdges) {
        out << loop.size() << ' ';
        for (const auto& edge : loop) appendOccurrence(out, edge);
    }
    for (const auto ordinal : boundary.reversedFaceOrdinals) out << ordinal << ' ';
    return out.str();
}

std::string sourceSnapshot(const smd::ParsedSmd& parsed) {
    // JSON records source order, strings, flags, planes, placement and block
    // text. Hexfloat separately retains signed zeros in numerical B-rep data.
    std::ostringstream out;
    out << smd::toJsonV1(parsed) << '\n' << std::hexfloat;
    const auto& source = parsed.geometry.brep;
    for (const auto* vertices : {&source.verticesLocal, &source.verticesWorld}) {
        for (const auto& v : *vertices) out << v.x << ' ' << v.y << ' ' << v.z << ' ';
    }
    const auto plane = [&](const smd::Plane& p) {
        out << p.a << ' ' << p.b << ' ' << p.c << ' ' << p.d << ' ';
    };
    for (const auto& face : source.faces) {
        out << face.flag << ' ';
        if (face.plane) plane(*face.plane);
    }
    for (const auto& p : source.planes) plane(p);
    if (source.transform) for (double value : source.transform->values) out << value << ' ';
    return out.str();
}

std::string candidateSnapshot(const PrincipalPrismCandidate& candidate) {
    std::ostringstream out;
    out << shapeSnapshot(candidate.solid) << candidate.supportingFaceOrdinal << ' ' << std::hexfloat;
    for (const auto& v : {candidate.minimumLocalMm, candidate.maximumLocalMm, candidate.dimensionsMm}) {
        out << v.x << ' ' << v.y << ' ' << v.z << ' ';
    }
    return out.str();
}

auto parameterValues(const RectangularPrismInstance& p) {
    return std::array{p.type.bxMm, p.type.byMm, p.lengthMm, p.origin.xMm, p.origin.yMm, p.origin.zMm};
}

void checkOwnership(const TopoDS_Solid& a, const TopoDS_Solid& b) {
    ShapeMap left, right;
    TopExp::MapShapes(a, left);
    TopExp::MapShapes(b, right);
    for (const auto& x : left) {
        for (const auto& y : right) {
            require(!x.IsPartner(y), "shared topology, ignoring placement");
            if (x.ShapeType() == TopAbs_FACE && y.ShapeType() == TopAbs_FACE) {
                require(surfaceOf(x) != surfaceOf(y), "shared geometric surface");
            }
            if (x.ShapeType() == TopAbs_EDGE && y.ShapeType() == TopAbs_EDGE) {
                require(curveOf(x) != curveOf(y), "shared geometric curve");
            }
        }
    }
}

void checkCoverage(const RectangularPrismQualification& q, std::size_t expectedB, std::size_t expectedBp) {
    const auto& v = q.equivalence;
    require(v.sourceMinusReconstructedSolids == 0 && v.reconstructedMinusSourceSolids == 0,
            "nonempty directed solid residual");
    require(q.reference.boundedFaces == expectedB && q.regenerated.boundedFaces == expectedBp &&
            v.sourceFacesCovered == expectedB && v.reconstructedFacesCovered == expectedBp,
            "incomplete bidirectional bounded-face coverage");
    near(v.volumeDifferenceMm3, q.regenerated.volumeMm3 - q.reference.volumeMm3, "signed volume difference");
}

TopoDS_Solid box(const gp_Pnt& minimum, double x, double y, double z) {
    return BRepPrimAPI_MakeBox(minimum, x, y, z).Solid();
}

TopoDS_Solid cut(const TopoDS_Solid& base, const TopoDS_Solid& tool) {
    BRepAlgoAPI_Cut operation;
    NCollection_List<TopoDS_Shape> tools;
    tools.Append(tool);
    NCollection_List<TopoDS_Shape> arguments;
    arguments.Append(base);
    operation.SetArguments(arguments);
    operation.SetTools(tools);
    operation.SetNonDestructive(true);
    operation.SetFuzzyValue(booleanToleranceMm);
    operation.Build();
    require(operation.IsDone() && !operation.HasErrors() && !operation.HasWarnings(), "test cut failed");
    TopExp_Explorer solids(operation.Shape(), TopAbs_SOLID);
    require(solids.More(), "test cut must produce a solid");
    const TopoDS_Solid result = TopoDS::Solid(solids.Current());
    solids.Next();
    require(!solids.More(), "test cut must produce exactly one solid");
    return result;
}

void addTriangulation(const TopoDS_Solid& solid) {
    const auto face = TopoDS::Face(TopExp_Explorer(solid, TopAbs_FACE).Current());
    double u0, u1, v0, v1;
    BRepTools::UVBounds(face, u0, u1, v0, v1);
    TopLoc_Location surfaceLocation;
    const auto& surface = BRep_Tool::Surface(face, surfaceLocation);
    occ::handle<Poly_Triangulation> mesh = new Poly_Triangulation(4, 2, true, true);
    const gp_Dir normal(gp_Vec(surface->Value(u0, v0), surface->Value(u1, v0))
        .Crossed(gp_Vec(surface->Value(u0, v0), surface->Value(u0, v1))));
    const std::array coordinates{gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)};
    for (int i = 1; i <= 4; ++i) {
        const auto& uv = coordinates.at(static_cast<std::size_t>(i - 1));
        mesh->SetNode(i, surface->Value(uv.X(), uv.Y()));
        mesh->SetUVNode(i, uv);
        mesh->SetNormal(i, normal);
    }
    mesh->SetTriangle(1, Poly_Triangle(1, 2, 3));
    mesh->SetTriangle(2, Poly_Triangle(1, 3, 4));
    mesh->Deflection(0.001);
    BRep_Builder().UpdateFace(face, mesh);
    TopLoc_Location meshLocation;
    const auto& attached = BRep_Tool::Triangulation(face, meshLocation);
    require(attached == mesh && attached->HasNormals() && attached->NbTriangles() == 2, "failed to attach mesh");
}

void splitBoundary() {
    smd::ParsedBrep source{};
    source.verticesLocal = {{0,0,0}, {80,0,0}, {80,10,0}, {0,10,0},
                            {0,0,5}, {80,0,5}, {80,10,5}, {0,10,5}};
    source.faces = {
        {0, {0,3,2}, {smd::Plane{0,0,-1,0}}, {}},
        {0, {0,2,1}, {smd::Plane{0,0,-1,0}}, {}},
        {0, {4,5,6,7}, {smd::Plane{0,0,1,-5}}, {}},
        {0, {0,1,5,4}, {smd::Plane{0,-1,0,0}}, {}},
        {0, {1,2,6,5}, {smd::Plane{1,0,0,-80}}, {}},
        {0, {2,3,7,6}, {smd::Plane{0,1,0,-10}}, {}},
        {0, {3,0,4,7}, {smd::Plane{-1,0,0,0}}, {}},
    };
    const auto reference = buildSolid(assembleShell(source, convertFaces(source)));
    const RectangularPrismInstance parameters{{80, 10}, 5, {40, 5, 0}};
    const auto generated = regenerateRectangularPrism(parameters);
    checkCoverage(qualifyRectangularPrism(parameters, reference.solid, generated), 7, 6);
    checkCoverage(qualifyRectangularPrism(parameters, generated, reference.solid), 6, 7);
    std::cout << "PASS full bidirectional bounded-face coverage across a split cap (7/7 and 6/6)\n";
}

void independence() {
    const auto original = [] {
        const PrincipalPrismCandidate candidate{box({-12.85, 1.875, -7.25}, 7.3, 4.75, 13.625),
            {-12.85, 1.875, -7.25}, {-5.55, 6.625, 6.375}, {7.3, 4.75, 13.625}, 12};
        addTriangulation(candidate.solid);
        const auto saved = candidateSnapshot(candidate);
        const auto parameters = recoverRectangularPrism(candidate);
        require(candidateSnapshot(candidate) == saved, "recovery changed candidate or its triangulation");
        return parameters;
    }(); // All original candidate topology and handles are out of scope.
    require(original.type.bxMm == 7.3 && original.type.byMm == 4.75 && original.lengthMm == 13.625,
            "recovery changed dimension values");
    nearPoint(original.origin, {-9.2, 4.25, -7.25}, "canonical origin");
    const auto originalValues = parameterValues(original);
    const auto standard = regenerateRectangularPrism(original);
    const auto repeated = regenerateRectangularPrism(original);
    checkOwnership(standard, repeated);
    const PrismBoundsMm originalBounds{{-12.85, 1.875, -7.25}, {-5.55, 6.625, 6.375}};
    nearBounds(boundsOf(standard), originalBounds);
    near(volumeOf(standard), 472.446875, "original OCCT volume");

    gp_Trsf translation;
    translation.SetTranslation(gp_Vec(-12.85, 1.875, -7.25));
    const auto located = TopoDS::Solid(box({0, 0, 0}, 7.3, 4.75, 13.625).Moved(TopLoc_Location(translation)));
    require(!located.Location().IsIdentity(), "expected stored reference location");
    addTriangulation(located);
    addTriangulation(standard);
    const auto referenceBefore = shapeSnapshot(located);
    const auto standardBefore = shapeSnapshot(standard);
    checkCoverage(qualifyRectangularPrism(original, located, standard), 6, 6);
    checkOwnership(standard, located);

    struct Mutation {
        const char* label;
        std::array<double, 3> dimensions;
        SourceLocalTranslation origin;
        PrismBoundsMm expectedBounds;
        double expectedArea, expectedVolume;
    };
    const Mutation cases[] = {
        {"bx", {9.5, 4.75, 13.625}, {-9.2, 4.25, -7.25},
            {{-13.95, 1.875, -7.25}, {-4.45, 6.625, 6.375}}, 45.125, 614.828125},
        {"by", {7.3, 6.25, 13.625}, {-9.2, 4.25, -7.25},
            {{-12.85, 1.125, -7.25}, {-5.55, 7.375, 6.375}}, 45.625, 621.640625},
        {"L", {7.3, 4.75, 17.625}, {-9.2, 4.25, -7.25},
            {{-12.85, 1.875, -7.25}, {-5.55, 6.625, 10.375}}, 34.675, 611.146875},
        {"origin.x", {7.3, 4.75, 13.625}, {-6.45, 4.25, -7.25},
            {{-10.1, 1.875, -7.25}, {-2.8, 6.625, 6.375}}, 34.675, 472.446875},
        {"origin.y", {7.3, 4.75, 13.625}, {-9.2, 1.25, -7.25},
            {{-12.85, -1.125, -7.25}, {-5.55, 3.625, 6.375}}, 34.675, 472.446875},
        {"origin.z", {7.3, 4.75, 13.625}, {-9.2, 4.25, 1.75},
            {{-12.85, 1.875, 1.75}, {-5.55, 6.625, 15.375}}, 34.675, 472.446875},
    };
    const std::array fields{&RectangularPrismType::bxMm, &RectangularPrismType::byMm};
    const std::array coordinates{&SourceLocalTranslation::xMm, &SourceLocalTranslation::yMm,
                                 &SourceLocalTranslation::zMm};
    for (std::size_t i = 0; i < std::size(cases); ++i) {
        const auto& test = cases[i];
        auto mutated = original;
        if (i < 2) mutated.type.*fields[i] = test.dimensions[i];
        else if (i == 2) mutated.lengthMm = test.dimensions[2];
        else mutated.origin.*coordinates[i - 3] = test.origin.*coordinates[i - 3];
        const auto values = parameterValues(mutated);
        for (std::size_t j = 0; j < values.size(); ++j) {
            require((values[j] != originalValues[j]) == (i == j), "expected exactly one parameter change");
        }
        const auto generated = regenerateRectangularPrism(mutated);
        const auto bounds = boundsOf(generated);
        nearBounds(bounds, test.expectedBounds);
        near(bounds.maximum.xMm - bounds.minimum.xMm, test.dimensions[0], "measured bx");
        near(bounds.maximum.yMm - bounds.minimum.yMm, test.dimensions[1], "measured by");
        near(bounds.maximum.zMm - bounds.minimum.zMm, test.dimensions[2], "measured L");
        near(crossSectionAreaMm2(mutated.type), test.expectedArea, "mutated analytical area");
        near(volumeMm3(mutated), test.expectedVolume, "mutated analytical volume");
        near(volumeOf(generated), test.expectedVolume, "mutated measured volume");
        checkOwnership(generated, standard);
        const auto generatedBefore = shapeSnapshot(generated);
        rejects(test.label, "verify-residuals", [&] { qualifyRectangularPrism(mutated, located, generated); });
        require(shapeSnapshot(generated) == generatedBefore && parameterValues(mutated) == values,
                "failed qualification modified generated solid or parameter values");
    }
    require(shapeSnapshot(located) == referenceBefore && shapeSnapshot(standard) == standardBefore &&
            parameterValues(original) == originalValues, "original solids, meshes or parameters changed");
    std::cout << "PASS six parameter mutations, candidate-free regeneration, independent topology and mesh preservation\n";
    splitBoundary();
}

void matchedNotches() {
    const RectangularPrismInstance parameters{{20, 10}, 5, {10, 5, 0}};
    const PrismBoundsMm expectedBounds{{0, 0, 0}, {20, 10, 5}};
    const auto makeNotchedPrism = [] {
        // The tool crosses the Y and Z maximum faces, removing a 0.5 mm cube.
        return cut(box({0, 0, 0}, 20, 10, 5), box({4, 9.5, 4.5}, 0.5, 1, 1));
    };
    const auto reference = makeNotchedPrism();
    const auto regenerated = makeNotchedPrism();
    const auto fullPrism = box({0, 0, 0}, 20, 10, 5);
    const auto referenceBefore = shapeSnapshot(reference);
    const auto regeneratedBefore = shapeSnapshot(regenerated);
    const auto parametersBefore = parameterValues(parameters);

    checkOwnership(reference, regenerated);
    near(volumeMm3(parameters), 1000, "analytical prism volume");
    near(volumeOf(fullPrism), 1000, "unnotched prism volume");
    for (const auto* notched : {&reference, &regenerated}) {
        nearBounds(boundsOf(*notched), expectedBounds);
        near(validatedSolidVolumeMm3(*notched), 999.875, "valid connected notched prism volume");
        near(volumeOf(cut(fullPrism, *notched)), 0.125, "independently measured notch volume");
        rejects("notched solid versus full prism", "verify-residuals",
                [&] { verifySolidEquivalence(fullPrism, *notched); });
    }
    verifySolidEquivalence(reference, regenerated);
    std::cout << "PASS two independently owned, mutually equivalent notched prisms at 999.875 mm^3 each\n";

    rejects("matching 0.125 mm^3 notches in B and Bp", "[parameter-qualification]: GEO-03B [verify-residuals]",
            [&] { qualifyRectangularPrism(parameters, reference, regenerated); });
    require(shapeSnapshot(reference) == referenceBefore && shapeSnapshot(regenerated) == regeneratedBefore &&
            parameterValues(parameters) == parametersBefore,
            "parameter-defined qualification changed its inputs on rejection");
}

void negativeControls() {
    const RectangularPrismInstance parameters{{20, 10}, 5, {10, 5, 0}};
    const PrincipalPrismCandidate candidate{box({0, 0, 0}, 20, 10, 5),
        {0, 0, 0}, {20, 10, 5}, {20, 10, 5}, 0};
    auto broken = candidate;
    broken.solid.Nullify();
    rejects("null candidate", "[reference-validation]", [&] { recoverRectangularPrism(broken); });

    TopoDS_Solid invalid;
    BRep_Builder().MakeSolid(invalid);
    broken.solid = invalid;
    rejects("empty invalid candidate solid", "[reference-validation]", [&] { recoverRectangularPrism(broken); });

    const auto separate = box({25, 0, 0}, 20, 10, 5);
    const auto disconnected = BRepBuilderAPI_MakeSolid(
        TopoDS::Shell(TopoDS_Iterator(candidate.solid).Value()), TopoDS::Shell(TopoDS_Iterator(separate).Value())).Solid();
    broken.solid = disconnected;
    rejects("disconnected candidate material", "[reference-validation]", [&] { recoverRectangularPrism(broken); });
    rejects("disconnected qualification reference", "verify-source",
            [&] { qualifyRectangularPrism(parameters, disconnected, candidate.solid); });
    rejects("null supplied result", "verify-reconstructed",
            [&] { qualifyRectangularPrism(parameters, candidate.solid, {}); });
    rejects("invalid supplied result", "verify-reconstructed",
            [&] { qualifyRectangularPrism(parameters, candidate.solid, invalid); });

    broken = candidate;
    broken.dimensionsMm.x = 21;
    rejects("inconsistent candidate dimensions", "[candidate-metadata]", [&] { recoverRectangularPrism(broken); });
    broken = candidate;
    broken.minimumLocalMm.z = -1;
    broken.maximumLocalMm.z = 4;
    rejects("recorded bounds displaced from actual solid", "[candidate-metadata]", [&] { recoverRectangularPrism(broken); });
    broken = candidate;
    broken.maximumLocalMm.x = broken.minimumLocalMm.x;
    rejects("non-increasing candidate bounds", "[candidate-metadata]", [&] { recoverRectangularPrism(broken); });
    broken.maximumLocalMm.x = std::numeric_limits<double>::infinity();
    rejects("nonfinite candidate bounds", "[candidate-metadata]", [&] { recoverRectangularPrism(broken); });
    broken = candidate;
    broken.minimumLocalMm.x = 0x1p52;
    broken.maximumLocalMm.x = 0x1p52 + 1;
    broken.dimensionsMm.x = 1;
    rejects("unrepresentable section centre", "reconstructed and recorded", [&] { recoverRectangularPrism(broken); });
    const RectangularPrismInstance tiny{{1e-9, 1}, 1, {0, 0, 0}};
    validate(tiny);
    rejects("kernel-unsupported positive width", "[regeneration]", [&] { regenerateRectangularPrism(tiny); });

    const auto notchAt = [&](double x) { return cut(candidate.solid, box({x, 8, 3}, 2, 4, 4)); };
    const auto left = notchAt(4);
    const auto right = notchAt(12);
    broken = candidate;
    broken.solid = left;
    rejects("same-bounds reference with wrong volume", "[volume]", [&] { recoverRectangularPrism(broken); });
    near(validatedSolidVolumeMm3(left), 992, "left notched volume");
    near(validatedSolidVolumeMm3(right), 992, "right notched volume");
    nearBounds(boundsOf(left), {{0, 0, 0}, {20, 10, 5}});
    nearBounds(boundsOf(right), {{0, 0, 0}, {20, 10, 5}});
    const auto leftBefore = shapeSnapshot(left);
    const auto rightBefore = shapeSnapshot(right);
    rejects("valid equal-volume, equal-bounds notched solids", "verify-residuals",
            [&] { verifySolidEquivalence(left, right); });
    require(shapeSnapshot(left) == leftBefore && shapeSnapshot(right) == rightBefore,
            "failed general qualification modified notched operands");

    const auto displaced = box({0.001, 0, 0}, 20, 10, 5);
    const auto missing = volumeOf(cut(candidate.solid, displaced));
    const auto extra = volumeOf(cut(displaced, candidate.solid));
    near(missing, 0.05, "independently measured missing material");
    near(extra, 0.05, "independently measured extra material");
    require(0.001 > booleanToleranceMm && missing > 0 && extra > 0 &&
            missing < 1 && extra < 1, "sub-threshold residual precondition");
    rejects("positive 0.05 mm^3 residuals in each direction", "verify-residuals",
            [&] { verifySolidEquivalence(candidate.solid, displaced); });
    rejects("displaced regenerated geometry", "verify-residuals",
            [&] { qualifyRectangularPrism(parameters, candidate.solid, displaced); });
    rejects("geometrically wrong reference", "verify-residuals",
            [&] { qualifyRectangularPrism(parameters, left, candidate.solid); });

    auto wrongParameters = parameters;
    wrongParameters.origin.xMm += 2e-7;
    const auto independentlyGenerated = regenerateRectangularPrism(parameters);
    rejects("equivalent solids with inconsistent parametric placement", "[placement]",
            [&] { qualifyRectangularPrism(wrongParameters, candidate.solid, independentlyGenerated); });
    wrongParameters = parameters;
    wrongParameters.type.bxMm += 1.5e-7;
    rejects("equivalent solids with inconsistent parametric width", "[dimensions]",
            [&] { qualifyRectangularPrism(wrongParameters, candidate.solid, independentlyGenerated); });

    matchedNotches();
}

void printPoint(std::ostream& out, const SourceLocalTranslation& p) {
    out << '(' << p.xMm << ',' << p.yMm << ',' << p.zMm << ')';
}

void printBounds(std::ostream& out, const PrismBoundsMm& b) {
    printPoint(out, b.minimum);
    out << " to ";
    printPoint(out, b.maximum);
}

void specimen(const std::filesystem::path& path, std::size_t additions, std::size_t reductions) {
    const auto filename = path.filename().string();
    std::ifstream input(path, std::ios::binary);
    require(input.good(), "unable to read " + filename);
    const std::string text{std::istreambuf_iterator<char>(input), {}};
    const auto parsed = smd::parseSmd10125(text);
    const auto& source = parsed.geometry.brep;
    const auto sourceBefore = sourceSnapshot(parsed);
    const auto assembly = buildSolid(assembleShell(source, convertFaces(source)));
    const auto assemblyBefore = shapeSnapshot(assembly.solid);
    const auto correspondenceBefore = correspondenceSnapshot(assembly);

    const auto candidate = buildPrincipalPrismCandidate(assembly, source);
    const auto candidateBefore = candidateSnapshot(candidate);
    const auto parameters = recoverRectangularPrism(candidate);
    const auto parametersBefore = parameterValues(parameters);
    require(parameters.type.bxMm == candidate.dimensionsMm.x &&
            parameters.type.byMm == candidate.dimensionsMm.y &&
            parameters.lengthMm == candidate.dimensionsMm.z, "recovered dimensions changed");
    const auto regenerated = regenerateRectangularPrism(parameters);
    const auto regeneratedBefore = shapeSnapshot(regenerated);
    const auto result = qualifyRectangularPrism(parameters, candidate.solid, regenerated);
    checkCoverage(result, 6, 6);
    checkOwnership(candidate.solid, regenerated);

    const auto parts = decomposeBoolean(assembly, candidate);
    require(parts.extensions.size() == additions && parts.reductions.size() == reductions, "unexpected GEO-03 A/R counts");
    require(sourceSnapshot(parsed) == sourceBefore && shapeSnapshot(assembly.solid) == assemblyBefore &&
            correspondenceSnapshot(assembly) == correspondenceBefore &&
            candidateSnapshot(candidate) == candidateBefore && shapeSnapshot(regenerated) == regeneratedBefore &&
            parameterValues(parameters) == parametersBefore, "source, correspondence, geometry or parameters changed");
    require(classifyFilename(filename) == EngineeringClassification::Column, "wrong engineering classification");

    auto& out = std::cout;
    out << std::setprecision(std::numeric_limits<double>::max_digits10)
        << filename << " | Column | RectangularPrism | bx,by,L="
        << parameters.type.bxMm << ',' << parameters.type.byMm << ',' << parameters.lengthMm << " | origin=";
    printPoint(out, parameters.origin);
    out << " | B bounds=";
    printBounds(out, result.reference.bounds);
    out << " | Bp bounds=";
    printBounds(out, result.regenerated.bounds);
    const auto& v = result.equivalence;
    out << " | volumes analytical,B,Bp=" << result.analyticalVolumeMm3 << ','
        << result.reference.volumeMm3 << ',' << result.regenerated.volumeMm3
        << " | Bp-B volume=" << v.volumeDifferenceMm3
        << " | residuals B-Bp,Bp-B=" << v.sourceMinusReconstructedSolids << ',' << v.reconstructedMinusSourceSolids
        << " | coverage B,Bp=" << v.sourceFacesCovered << '/' << result.reference.boundedFaces << ','
        << v.reconstructedFacesCovered << '/' << result.regenerated.boundedFaces
        << " | A/R=" << additions << '/' << reductions << " | inputs preserved | PASS\n";
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "independence") independence();
        else if (argc == 2 && std::string_view(argv[1]) == "negative-controls") negativeControls();
        else if (argc == 4) specimen(argv[1], std::stoul(argv[2]), std::stoul(argv[3]));
        else throw std::runtime_error("expected independence, negative-controls, or specimen path and A/R counts");
        return 0;
    } catch (const Standard_Failure& error) {
        std::cerr << "FAIL OCCT exception: " << error.what() << '\n';
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
    }
    return 1;
}
