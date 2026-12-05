#include "core/start_page.h"

#include <array>

namespace argo::core {
namespace {

constexpr std::string_view kPrefix = "data:text/html;charset=utf-8,%3C!--argo-start--%3E";

// Navy to Aegean, with a bronze edge (Argo's start glow).
constexpr std::string_view kPageStart =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>New tab</title>"
    "<style>"
    "html,body{height:100%;margin:0}"
    "body{display:flex;align-items:center;justify-content:center;"
    "background:radial-gradient(120% 90% at 50% 110%,#3C6E9F 0%,#1E3F66 45%,#0F1E3A 100%);"
    "box-shadow:inset 0 -2px 0 #B8864B;color:#F5F1E8;"
    "font-family:'Instrument Serif',Georgia,'Times New Roman',serif}"
    "h1{font-weight:400;font-size:54pt;margin:0;letter-spacing:-0.5px}"
    "@media (prefers-reduced-motion:no-preference){h1{animation:in .3s ease-out}}"
    "@keyframes in{from{opacity:0;transform:translateY(4px)}to{opacity:1}}"
    "</style></head><body><h1>";
constexpr std::string_view kPageEnd = "</h1></body></html>";

std::string PercentEncode(std::string_view s) {
  static const char kHex[] = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s) {
    const bool keep = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                      c == '-' || c == '_' || c == '.' || c == '~';
    if (keep) {
      out += static_cast<char>(c);
    } else {
      out += '%';
      out += kHex[c >> 4];
      out += kHex[c & 0xF];
    }
  }
  return out;
}

std::string EscapeHtml(std::string_view s) {
  std::string out;
  for (char c : s) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      default: out += c;
    }
  }
  return out;
}

}  // namespace

std::string Greeting(int hour, unsigned seed) {
  static const std::array<std::string_view, 3> kMorning = {"Good morning", "Fair winds this morning",
                                                           "A fresh start"};
  static const std::array<std::string_view, 3> kAfternoon = {"Good afternoon", "Steady as she goes",
                                                             "Where to next"};
  static const std::array<std::string_view, 3> kEvening = {"Good evening", "Calm seas tonight",
                                                           "Where to next"};
  static const std::array<std::string_view, 3> kNight = {"Still up", "Quiet waters",
                                                         "The stars are out"};
  const auto& set = hour < 5 ? kNight : hour < 12 ? kMorning : hour < 18 ? kAfternoon : kEvening;
  return std::string(set[seed % set.size()]);
}

std::string StartPageUrl(std::string_view greeting) {
  std::string html(kPageStart);
  html += EscapeHtml(greeting);
  html += kPageEnd;
  return std::string(kPrefix) + PercentEncode(html);
}

bool IsStartPage(std::string_view url) { return url.substr(0, kPrefix.size()) == kPrefix; }

}  // namespace argo::core
