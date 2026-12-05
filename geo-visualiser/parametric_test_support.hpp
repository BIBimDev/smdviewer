#pragma once
#include "parametric_model.hpp"
#include <BRepTools.hxx>
#include <chrono>
#include <fstream>
#include <sstream>

namespace inspector::parametric_test {
namespace fs = std::filesystem;

inline void require(bool condition,const std::string& reason) {
    if(!condition) throw std::runtime_error(reason);
}
inline void close(double value,double expected,const char* reason,double tolerance=1e-7) {
    require(std::abs(value-expected)<=tolerance,reason);
}
inline void point(const gp_Pnt& actual,const gp_Pnt& expected,const char* reason) {
    close(actual.Distance(expected),0,reason);
}
inline std::string fileBytes(const fs::path& file) {
    std::ifstream in(file,std::ios::binary);
    require(in.good(),"read "+pathText(file));
    return {std::istreambuf_iterator<char>(in),{}};
}
inline void writeShape(std::ostream& out,const TopoDS_Shape& shape) {
    BRepTools::Write(shape,out);
}
inline std::string geometryBytes(const Document& doc) {
    std::ostringstream out;
    writeShape(out,doc.source.solid);
    writeShape(out,doc.candidate.solid);
    for(const auto* parts:{&doc.decomposition.extensions,&doc.decomposition.reductions})
        for(const auto& part:*parts) writeShape(out,part.solid);
    writeShape(out,doc.decomposition.reconstructed.solid);
    return out.str();
}
inline std::string geometryBytes(const QualifiedPresentation& model) {
    std::ostringstream out;
    for(const auto& part:model.constituents) writeShape(out,part.solid);
    writeShape(out,model.regenerated);
    if(const auto& c=model.qualification.conservative) {
        for(const auto& omission:c->individualOmissions)
            for(const auto& part:omission.solids) writeShape(out,part.solid);
        for(const auto& part:c->wholeOmission) writeShape(out,part.solid);
    }
    return out.str();
}

inline constexpr auto plain="COL_PLAIN.smd";
inline constexpr auto pocket="COL_SINGLE-POCKET.smd";
inline constexpr auto combined="COL_SINGLE-POCKET_SINGLE-CORBEL_02.smd";
inline constexpr auto fourSides="COL_4-SIDES_VARIABLECORBEL.smd";
inline constexpr auto s6="COL_SINGLE-POCKET_DOUBLE-CORBEL.smd";
} // namespace inspector::parametric_test
