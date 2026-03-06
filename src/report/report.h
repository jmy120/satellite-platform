#pragma once
#include "core/types.h"
#include "analysis/visibility.h"
#include "analysis/coverage.h"
#include "analysis/dop.h"
#include <string>
#include <vector>

namespace scsp::report {

struct Summary {
  std::string epoch_utc;
  double duration_sec = 0;
  double step_sec = 0;

  // Coverage
  double covered_fraction = 0;
  double avg_visible_sats = 0;

  // DOP
  double pdop_p50 = 0;
  double pdop_p95 = 0;
  double pdop_max = 0;

  // Inter-sat visibility (avg over all pairs)
  double avg_pair_visibility = 0;
};

Summary make_summary(const std::string& epoch_utc, double duration_sec, double step_sec,
                   const scsp::analysis::CoverageResult& cov,
                   const scsp::analysis::VisibilityStats& inter,
                   const std::vector<scsp::analysis::DopSample>& dop);

void write_report_bundle(const std::string& out_dir,
                         const Summary& summary,
                         const scsp::analysis::CoverageResult& cov,
                         const std::vector<scsp::analysis::DopSample>& dop,
                         const scsp::analysis::VisibilityStats& inter);

} // namespace scsp::report
