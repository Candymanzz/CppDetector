#pragma once
#include "inspector.h"

namespace cd {
// Numerical measurements of the accepted mask, never of the decorative heatmap.
nlohmann::json inspectionMetrics(const InspectResult& result, cv::Size frameSize);
}
