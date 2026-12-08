#include "core/start_page.h"

#include <cctype>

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

namespace {

constexpr std::string_view kHistoryPrefix = "data:text/html;charset=utf-8,%3C!--argo-history--%3E";

// A JSON string literal that is also safe inside a <script>: no "</", no
// line separators, no HTML characters.
std::string JsonString(std::string_view s) {
  static const char kHex[] = "0123456789abcdef";
  std::string out = "\"";
  for (size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c == '"' || c == '\\') {
      out += '\\';
      out += static_cast<char>(c);
    } else if (c < 0x20 || c == '<' || c == '>' || c == '&') {
      out += "\\u00";
      out += kHex[c >> 4];
      out += kHex[c & 0xF];
    } else if (c == 0xE2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0x80 &&
               (static_cast<unsigned char>(s[i + 2]) == 0xA8 || static_cast<unsigned char>(s[i + 2]) == 0xA9)) {
      out += static_cast<unsigned char>(s[i + 2]) == 0xA8 ? "\\u2028" : "\\u2029";
      i += 2;
    } else {
      out += static_cast<char>(c);
    }
  }
  out += '"';
  return out;
}

constexpr std::string_view kArchivePrefix = "data:text/html;charset=utf-8,%3C!--argo-archive--%3E";

// The head of a page of Argo's own that lists pages by day: `heading` is its
// title, `search` the field's placeholder.
std::string ListPageStart(std::string_view heading, std::string_view search) {
  return std::string(
             "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>") +
         EscapeHtml(heading) +
         "</title>"
         "<style>"
         "html{background:#F7F5F0}"
         "body{margin:0 auto;max-width:720px;padding:48px 32px;color:#111827;"
         "font:14px/1.4 'Segoe UI',system-ui,sans-serif}"
         "h1{font:400 40px 'Instrument Serif',Georgia,serif;margin:0 0 24px}"
         "input{box-sizing:border-box;width:100%;padding:8px 12px;border:1px solid #D6D1C4;border-radius:10px;"
         "background:#fff;color:#111827;font:inherit;outline:none}"
         "input:focus{border-color:#1F4E79}"
         "h2{font-size:13px;font-weight:600;color:#4B5563;margin:28px 0 8px}"
         "a{display:flex;gap:16px;align-items:baseline;padding:6px 8px;margin:0 -8px;border-radius:6px;"
         "color:inherit;text-decoration:none}"
         "a:hover,a:focus{background:#ECE8DF;outline:none}"
         ".time{flex:none;width:72px;white-space:nowrap;color:#4B5563;font-variant-numeric:tabular-nums}"
         ".title{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}"
         ".site{flex:none;max-width:200px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;color:#4B5563}"
         ".empty{color:#4B5563;margin-top:28px}"
         "</style></head><body><h1>" +
         EscapeHtml(heading) + "</h1><input id=\"q\" type=\"search\" placeholder=\"" + EscapeHtml(search) +
         "\" aria-label=\"" + EscapeHtml(search) + "\"><div id=\"list\"></div><script>const rows=";
}

// After the rows and the words for none (`words`: [no match, nothing yet]).
constexpr std::string_view kListEnd =
    ";"
    "const list=document.getElementById('list'),field=document.getElementById('q');"
    "function midnight(d){const m=new Date(d);m.setHours(0,0,0,0);return m}"
    "function day(t){const d=new Date(t*1000),days=Math.round((midnight(new Date())-midnight(d))/864e5);"
    "if(days===0)return 'Today';if(days===1)return 'Yesterday';"
    "return d.toLocaleDateString(undefined,{weekday:'long',day:'numeric',month:'long',year:'numeric'})}"
    "function host(u){try{return new URL(u).hostname.replace(/^www\\./,'')}catch(e){return ''}}"
    "function span(c,t){const s=document.createElement('span');s.className=c;s.textContent=t;return s}"
    "function draw(){const q=field.value.trim().toLowerCase();list.textContent='';let last='',n=0;"
    "for(const r of rows){if(q&&!r[1].toLowerCase().includes(q)&&!r[0].toLowerCase().includes(q))continue;"
    "const h=day(r[2]);if(h!==last){const e=document.createElement('h2');e.textContent=h;list.appendChild(e);last=h}"
    "const a=document.createElement('a');if(/^https?:/i.test(r[0]))a.href=r[0];"
    "a.append(span('time',new Date(r[2]*1000).toLocaleTimeString(undefined,{hour:'numeric',minute:'2-digit'})),"
    "span('title',r[1]||host(r[0])||r[0]),span('site',host(r[0])));list.appendChild(a);n++}"
    "if(!n)list.appendChild(span('empty',q?words[0]:words[1]))}"
    "field.addEventListener('input',draw);draw();field.focus();"
    "</script></body></html>";

std::string ListPageUrl(std::string_view prefix, std::string_view heading, std::string_view search,
                        std::string_view no_match, std::string_view none, const std::vector<HistoryRow>& rows) {
  std::string html = ListPageStart(heading, search);
  html += '[';
  for (size_t i = 0; i < rows.size(); ++i) {
    if (i) html += ',';
    html += '[' + JsonString(rows[i].url) + ',' + JsonString(rows[i].title) + ',' + std::to_string(rows[i].visited) + ']';
  }
  html += "];const words=[" + JsonString(no_match) + ',' + JsonString(none) + ']';
  html += kListEnd;
  return std::string(prefix) + PercentEncode(html);
}

}  // namespace

std::string HistoryPageUrl(const std::vector<HistoryRow>& rows) {
  return ListPageUrl(kHistoryPrefix, "History", "Search history", "Nothing in your history matches.",
                     "Pages you visit show up here.", rows);
}

std::string ArchivePageUrl(const std::vector<HistoryRow>& rows) {
  return ListPageUrl(kArchivePrefix, "Archive", "Search archive", "Nothing in your archive matches.",
                     "Tabs you close show up here.", rows);
}

bool IsArchivePage(std::string_view url) { return url.substr(0, kArchivePrefix.size()) == kArchivePrefix; }

bool IsHistoryPage(std::string_view url) { return url.substr(0, kHistoryPrefix.size()) == kHistoryPrefix; }

namespace {

constexpr std::string_view kSettingsPrefix = "data:text/html;charset=utf-8,%3C!--argo-settings--%3E";

// The page's look follows the list pages': the cream page, the serif heading, white cards.
constexpr std::string_view kSettingsStart =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Settings</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0 auto;max-width:720px;padding:48px 32px;color:#111827;"
    "font:14px/1.4 'Segoe UI',system-ui,sans-serif}"
    "h1{font:400 40px 'Instrument Serif',Georgia,serif;margin:0 0 8px}"
    "h2{font-size:13px;font-weight:600;color:#4B5563;margin:28px 0 8px}"
    ".card{background:#fff;border:1px solid #E5E0D5;border-radius:10px}"
    ".row{display:flex;gap:16px;align-items:center;padding:12px 16px}"
    ".row+.row{border-top:1px solid #EEEAE1}"
    ".text{flex:1;min-width:0}.label{font-weight:500}.detail{color:#4B5563;font-size:12px;margin-top:2px}"
    "select,button{font:inherit;color:#111827;background:#fff;border:1px solid #D6D1C4;border-radius:6px;"
    "padding:4px 12px}"
    "select:focus,button:focus,input:focus{outline:2px solid #1F4E79;outline-offset:2px}"
    "input[type=checkbox]{appearance:none;flex:none;width:36px;height:20px;margin:0;border-radius:10px;"
    "background:#D6D1C4;position:relative;cursor:pointer;transition:background .2s}"
    "input[type=checkbox]::after{content:'';position:absolute;top:2px;left:2px;width:16px;height:16px;"
    "border-radius:50%;background:#fff;transition:left .2s}"
    "input[type=checkbox]:checked{background:#1F4E79}input[type=checkbox]:checked::after{left:18px}"
    "@media (prefers-reduced-motion:reduce){input[type=checkbox],input[type=checkbox]::after{transition:none}}"
    ".empty{color:#4B5563;margin-top:28px}"
    "</style></head><body><h1>Settings</h1><div id=\"list\"></div><script>const rows=";

constexpr std::string_view kSettingsEnd =
    ";"
    "const list=document.getElementById('list');let n=0;"
    // history.replaceState: Chromium refuses a page on a data: address a
    // fragment navigation (it counts as navigating the top frame to data:).
    "function send(k,v){history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+v)}"
    "function el(t,c,x){const e=document.createElement(t);if(c)e.className=c;if(x!==undefined)e.textContent=x;return e}"
    "let section='',card=null,first=null;"
    "for(const r of rows){const[sec,key,kind,value,label,detail,options]=r;"
    "if(sec!==section){section=sec;list.appendChild(el('h2','',sec));card=el('div','card');list.appendChild(card)}"
    "const row=el('div','row'),text=el('div','text');text.appendChild(el('div','label',label));"
    "if(detail)text.appendChild(el('div','detail',detail));row.appendChild(text);let c;"
    "if(kind==='toggle'){c=document.createElement('input');c.type='checkbox';c.setAttribute('role','switch');"
    "c.checked=value==='1';c.addEventListener('change',()=>send(key,c.checked?'1':'0'))}"
    "else if(kind==='choice'){c=document.createElement('select');"
    "for(const[v,l]of options){const o=el('option','',l);o.value=v;o.selected=v===value;c.appendChild(o)}"
    "c.addEventListener('change',()=>send(key,c.value))}"
    "else{c=el('button','',options.length?options[0][1]:label);c.addEventListener('click',()=>send(key,''))}"
    "c.setAttribute('aria-label',label);row.appendChild(c);card.appendChild(row);if(!first)first=c}"
    "if(!rows.length)list.appendChild(el('p','empty','Settings can\u2019t be changed in this build.'));"
    "if(first)first.focus();"
    "</script></body></html>";

}  // namespace

std::string SettingsPageUrl(const std::vector<SettingRow>& rows, std::string_view token) {
  std::string html(kSettingsStart);
  html += '[';
  for (size_t i = 0; i < rows.size(); ++i) {
    const SettingRow& r = rows[i];
    if (i) html += ',';
    html += '[' + JsonString(r.section) + ',' + JsonString(r.key) + ',' + JsonString(r.kind) + ',' +
            JsonString(r.value) + ',' + JsonString(r.label) + ',' + JsonString(r.detail) + ",[";
    for (size_t j = 0; j < r.options.size(); ++j) {
      if (j) html += ',';
      html += '[' + JsonString(r.options[j].first) + ',' + JsonString(r.options[j].second) + ']';
    }
    html += "]]";
  }
  html += "];const token=" + JsonString(token);
  html += kSettingsEnd;
  return std::string(kSettingsPrefix) + PercentEncode(html);
}

bool IsSettingsPage(std::string_view url) { return url.substr(0, kSettingsPrefix.size()) == kSettingsPrefix; }

std::optional<std::pair<std::string, std::string>> SettingsPageChange(std::string_view url, std::string_view token) {
  if (!IsSettingsPage(url) || token.empty()) return std::nullopt;
  const size_t hash = url.rfind('#');
  if (hash == std::string_view::npos) return std::nullopt;
  std::string_view fragment = url.substr(hash + 1);
  const std::string head = "argo:" + std::string(token) + ":";
  if (fragment.substr(0, head.size()) != head) return std::nullopt;
  fragment.remove_prefix(head.size());
  const size_t colon = fragment.find(':');  // after the change's number
  if (colon == std::string_view::npos || colon == 0) return std::nullopt;
  for (const char c : fragment.substr(0, colon)) {
    if (c < '0' || c > '9') return std::nullopt;
  }
  fragment.remove_prefix(colon + 1);
  const size_t equals = fragment.find('=');
  if (equals == std::string_view::npos || equals == 0) return std::nullopt;
  // Keys and values are letters and digits: anything else isn't the page's own.
  for (const char c : fragment) {
    if (c != '=' && !std::isalnum(static_cast<unsigned char>(c))) return std::nullopt;
  }
  if (fragment.find('=', equals + 1) != std::string_view::npos) return std::nullopt;
  return std::make_pair(std::string(fragment.substr(0, equals)), std::string(fragment.substr(equals + 1)));
}

bool IsBuiltInPage(std::string_view url) {
  return IsStartPage(url) || IsHistoryPage(url) || IsArchivePage(url) || IsSettingsPage(url);
}

}  // namespace argo::core
