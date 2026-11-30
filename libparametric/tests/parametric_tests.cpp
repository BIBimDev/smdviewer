#include "smd_parametric/classification.hpp"
#include "smd_parametric/rectangular_prism.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace {
using namespace smd_parametric;
static_assert(!std::is_same_v<GeometricFamily, ConstructiveRole>);
static_assert(!std::is_same_v<GeometricFamily, EngineeringClassification>);
static_assert(!std::is_same_v<ConstructiveRole, EngineeringClassification>);

void require(bool condition, const std::string& reason) {
    if (!condition) throw std::runtime_error(reason);
}

template<class Parameters>
void rejects(const Parameters& parameters, std::string_view diagnostic) {
    try {
        validate(parameters);
    } catch (const std::runtime_error& error) {
        const std::string_view message(error.what());
        require(message.starts_with("GEO-04 [parameters]") && message.find(diagnostic) != message.npos,
                std::string("unexpected diagnostic: ") + error.what());
        return;
    }
    throw std::runtime_error("expected parameter rejection: " + std::string(diagnostic));
}

void quantitiesAndValues() {
    RectangularPrismType section{3.13, 2.7};
    const RectangularPrismInstance original{section, 5.1, {-4.1, 3.2, -7.8}};
    validate(section);
    validate(original);
    require(std::abs(crossSectionAreaMm2(section) - 8.451) < 1e-12, "analytical area");
    require(std::abs(volumeMm3(original) - 43.1001) < 1e-12, "analytical volume");
    auto copy = original;
    section.bxMm = 99;
    copy.type.byMm = 42;
    require(section.bxMm == 99 && copy.type.bxMm == 3.13 && copy.type.byMm == 42 &&
            original.type.bxMm == 3.13 && original.type.byMm == 2.7, "type value semantics");
}

void invalidParameters() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    for (const double invalid : {0.0, -0.0, -1.0, nan, infinity, -infinity}) {
        rejects(RectangularPrismType{invalid, 1}, "bx and by");
        rejects(RectangularPrismType{1, invalid}, "bx and by");
        rejects(RectangularPrismInstance{{1, 1}, invalid, {0, 0, 0}}, "length");
    }
    for (const double invalid : {nan, infinity, -infinity}) {
        rejects(RectangularPrismInstance{{1, 1}, 1, {invalid, 0, 0}}, "origin");
        rejects(RectangularPrismInstance{{1, 1}, 1, {0, invalid, 0}}, "origin");
        rejects(RectangularPrismInstance{{1, 1}, 1, {0, 0, invalid}}, "origin");
    }

    const double largest = std::numeric_limits<double>::max();
    const double smallest = std::numeric_limits<double>::min();
    rejects(RectangularPrismType{largest, 2}, "area");
    rejects(RectangularPrismType{smallest, smallest}, "area");
    rejects(RectangularPrismInstance{{largest, 1}, 2, {0, 0, 0}}, "volume");
    rejects(RectangularPrismInstance{{smallest, 1}, smallest, {0, 0, 0}}, "volume");
    rejects(RectangularPrismInstance{{largest, 1}, 1, {largest, 0, 0}}, "extents");
    rejects(RectangularPrismInstance{{1, 1}, largest, {0, 0, largest}}, "extents");
    rejects(RectangularPrismInstance{{1, 1}, 1, {1e20, 0, 0}}, "extents");
    rejects(RectangularPrismInstance{{1, 1}, 1, {0, -1e20, 0}}, "extents");
    rejects(RectangularPrismInstance{{1, 1}, 1, {0, 0, 1e20}}, "extents");
}

void filenames() {
    using enum EngineeringClassification;
    for (const auto filename : {"COL_PLAIN.smd", "ST_PLAIN.smd", "col_plain.smd",
                               "ST-001.smd", "COL.smd", "st.SMD", "cOl-ä.SmD"}) {
        require(classifyFilename(filename) == Column, std::string("expected column: ") + filename);
    }
    for (const auto filename : {"COLUMN.smd", "STAIR.smd", "STORAGE.smd", "BEAM_COL.smd",
                               "COL_PLAIN.txt", "COL", "", ".smd", "COL.P1.smd",
                               "COL .smd", "COL.smd ", "COL_?.smd", "COL_\n.smd",
                               "samples/COL.smd", "samples\\COL.smd", "C:ST.smd",
                               "COL_a/b.smd", "COL_a\\b.smd"}) {
        require(classifyFilename(filename) == Unclassified, std::string("expected unclassified: ") + filename);
    }
    require(classifyFilename(std::string_view("COL_a\0b.smd", 11)) == Unclassified, "embedded NUL");
}
} // namespace

int main() {
    try {
        quantitiesAndValues();
        std::cout << "PASS analytical quantities, validation and value semantics\n";
        invalidParameters();
        std::cout << "PASS invalid parameters, overflow, underflow and collapsed extents\n";
        filenames();
        std::cout << "PASS ASCII filename classification and malformed basename rejection\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
