#include "report.h"
#include "io/fs.h"
#include "io/csv.h"
#include "json/minijson.h"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <cmath>

namespace scsp::report {

static double percentile(std::vector<double> v, double p){
  if(v.empty()) return 0.0;
  std::sort(v.begin(), v.end());
  const double idx = p * (v.size()-1);
  const size_t i0 = (size_t)std::floor(idx);
  const size_t i1 = (size_t)std::ceil(idx);
  if(i0==i1) return v[i0];
  const double t = idx - (double)i0;
  return v[i0]*(1.0-t) + v[i1]*t;
}

Summary make_summary(const std::string& epoch_utc,
                     double duration_sec,
                     double step_sec,
                     const scsp::analysis::CoverageResult& cov,
                     const scsp::analysis::VisibilityStats& inter,
                     const std::vector<scsp::analysis::DopSample>& dop){

  Summary s{};
  s.epoch_utc = epoch_utc;
  s.duration_sec = duration_sec;
  s.step_sec = step_sec;
  s.covered_fraction = cov.covered_fraction;
  s.avg_visible_sats = cov.avg_visible_sats;

  std::vector<double> pdops;
  pdops.reserve(dop.size());
  for(const auto& d : dop){
    if(d.n_sats >= 4 && d.pdop > 0) pdops.push_back(d.pdop);
  }
  s.pdop_p50 = percentile(pdops, 0.50);
  s.pdop_p95 = percentile(pdops, 0.95);
  s.pdop_max = pdops.empty() ? 0.0 : *std::max_element(pdops.begin(), pdops.end());

  // avg inter-sat visibility
  if(!inter.fraction_visible.empty()){
    double sum=0; int n=0;
    for(const auto& kv : inter.fraction_visible){ sum += kv.second; n++; }
    s.avg_pair_visibility = (n>0)? sum/n : 0.0;
  }

  return s;
}

static std::string svg_line_plot(const std::vector<double>& x, const std::vector<double>& y,
                                 int w=800, int h=240, int pad=30){
  if(x.empty() || y.empty() || x.size()!=y.size()) return "<svg/>";
  double xmin=x[0], xmax=x[0], ymin=y[0], ymax=y[0];
  for(size_t i=0;i<x.size();i++){
    xmin = std::min(xmin, x[i]); xmax = std::max(xmax, x[i]);
    ymin = std::min(ymin, y[i]); ymax = std::max(ymax, y[i]);
  }
  if(std::fabs(xmax-xmin) < 1e-9) xmax = xmin + 1.0;
  if(std::fabs(ymax-ymin) < 1e-9) ymax = ymin + 1.0;

  auto X = [&](double xv){
    return pad + (xv-xmin)/(xmax-xmin) * (w-2*pad);
  };
  auto Y = [&](double yv){
    return h-pad - (yv-ymin)/(ymax-ymin) * (h-2*pad);
  };

  std::ostringstream oss;
  oss << "<svg xmlns='http://www.w3.org/2000/svg' width='"<<w<<"' height='"<<h<<"'>\n";
  oss << "<rect x='0' y='0' width='"<<w<<"' height='"<<h<<"' fill='white'/>\n";
  oss << "<line x1='"<<pad<<"' y1='"<<h-pad<<"' x2='"<<w-pad<<"' y2='"<<h-pad<<"' stroke='black'/>\n";
  oss << "<line x1='"<<pad<<"' y1='"<<pad<<"' x2='"<<pad<<"' y2='"<<h-pad<<"' stroke='black'/>\n";

  oss << "<polyline fill='none' stroke='black' stroke-width='1' points='";
  for(size_t i=0;i<x.size();i++){
    oss << X(x[i]) << "," << Y(y[i]) << " ";
  }
  oss << "'/>\n";

  oss << "</svg>\n";
  return oss.str();
}

void write_report_bundle(const std::string& out_dir,
                         const Summary& summary,
                         const scsp::analysis::CoverageResult& cov,
                         const std::vector<scsp::analysis::DopSample>& dop,
                         const scsp::analysis::VisibilityStats& inter){

  using scsp::json::Value; using scsp::json::Object; using scsp::json::Array;
  scsp::io::ensure_dir(out_dir);

  // summary.json
  Value js(Object{});
  js["epoch_utc"] = summary.epoch_utc;
  js["duration_sec"] = summary.duration_sec;
  js["step_sec"] = summary.step_sec;
  js["coverage"] = Value(Object{});
  js["coverage"]["covered_fraction"] = cov.covered_fraction;
  js["coverage"]["avg_visible_sats"] = cov.avg_visible_sats;
  js["dop"] = Value(Object{});
  js["dop"]["pdop_p50"] = summary.pdop_p50;
  js["dop"]["pdop_p95"] = summary.pdop_p95;
  js["dop"]["pdop_max"] = summary.pdop_max;
  js["inter_sat"] = Value(Object{});
  js["inter_sat"]["avg_pair_visibility"] = summary.avg_pair_visibility;
  js["inter_sat"]["pairs"] = (int)inter.fraction_visible.size();

  scsp::io::write_lines(scsp::io::join(out_dir,"summary.json"), { js.dump(2) });

  // dop.csv
  std::vector<std::string> dop_lines;
  dop_lines.push_back("t_sec,site,n_sats,pdop,hdop,vdop,tdop");
  dop_lines.reserve(dop.size()+1);
  for(const auto& d : dop){
    std::ostringstream oss;
    oss << d.t_sec << "," << d.site << "," << d.n_sats << ","
        << d.pdop << "," << d.hdop << "," << d.vdop << "," << d.tdop;
    dop_lines.push_back(oss.str());
  }
  scsp::io::write_lines(scsp::io::join(out_dir,"dop.csv"), dop_lines);

  // inter_sat.csv
  std::vector<std::string> inter_lines;
  inter_lines.push_back("link,fraction_visible");
  for(const auto& kv : inter.fraction_visible){
    inter_lines.push_back(kv.first + "," + std::to_string(kv.second));
  }
  scsp::io::write_lines(scsp::io::join(out_dir,"inter_sat.csv"), inter_lines);

  // SVG plot: PDOP vs time for first site
  std::vector<double> x, y;
  std::string first_site;
  for(const auto& d : dop){
    if(first_site.empty()) first_site = d.site;
    if(d.site != first_site) continue;
    if(d.n_sats < 4 || d.pdop<=0) continue;
    x.push_back(d.t_sec/3600.0);
    y.push_back(d.pdop);
  }
  const std::string svg = svg_line_plot(x,y);
  scsp::io::write_lines(scsp::io::join(out_dir,"pdop.svg"), {svg});

  // report.html (very small, self-contained)
  std::ostringstream html;
  html << "<!doctype html><html><head><meta charset='utf-8'/><title>SCSP Report</title>"
       << "<style>body{font-family:system-ui,Segoe UI,Arial;margin:24px} .kpi{display:flex;gap:16px;flex-wrap:wrap}"
       << ".card{border:1px solid #ddd;border-radius:12px;padding:12px;min-width:220px}"
       << "code{background:#f5f5f5;padding:2px 6px;border-radius:6px}</style></head><body>";
  html << "<h1>SCSP 仿真报告</h1>";
  html << "<p>Epoch: <code>"<<summary.epoch_utc<<"</code>, duration: <code>"<<summary.duration_sec<<"</code>s, step: <code>"<<summary.step_sec<<"</code>s</p>";

  html << "<div class='kpi'>";
  html << "<div class='card'><b>覆盖率</b><div>"<< std::fixed << std::setprecision(3) << summary.covered_fraction << "</div></div>";
  html << "<div class='card'><b>平均可见星数</b><div>"<< std::fixed << std::setprecision(2) << summary.avg_visible_sats << "</div></div>";
  html << "<div class='card'><b>PDOP P50</b><div>"<< std::fixed << std::setprecision(2) << summary.pdop_p50 << "</div></div>";
  html << "<div class='card'><b>PDOP P95</b><div>"<< std::fixed << std::setprecision(2) << summary.pdop_p95 << "</div></div>";
  html << "<div class='card'><b>平均星间互见</b><div>"<< std::fixed << std::setprecision(3) << summary.avg_pair_visibility << "</div></div>";
  html << "</div>";

  html << "<h2>PDOP 曲线（示例：第一个地面点）</h2>";
  html << "<img src='pdop.svg' alt='pdop plot'/>";

  html << "<h2>产物</h2><ul>";
  html << "<li><code>summary.json</code>：关键指标汇总</li>";
  html << "<li><code>dop.csv</code>：DOP 时序</li>";
  html << "<li><code>inter_sat.csv</code>：星间互见统计</li>";
  html << "</ul>";

  html << "<p>可视化：<code>../viz/tracks.czml</code> 可用 Cesium 播放，<code>../viz/tracks.geojson</code> 可导入 GIS/网页地图。</p>";

  html << "</body></html>";
  scsp::io::write_lines(scsp::io::join(out_dir,"report.html"), {html.str()});
}

} // namespace scsp::report
