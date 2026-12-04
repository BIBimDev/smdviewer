#pragma once

#include "smd_parametric/occt_adapter.hpp"

namespace smd_parametric::detail {
// Construct from a source-local minimum and the XYZ spans.
TopoDS_Solid makeRectangularSolid(const SourceLocalTranslation& minimum,
                                 const SourceLocalTranslation& dimensions);
}
