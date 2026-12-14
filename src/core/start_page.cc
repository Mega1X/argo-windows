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

namespace {

// The change a page of Argo's own gives as its fragment, "argo:<token>:<n>:<key>=<value>", for `token`.
std::optional<std::pair<std::string, std::string>> FragmentChange(std::string_view url, std::string_view token) {
  if (token.empty()) return std::nullopt;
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

constexpr std::string_view kLibraryPrefix = "data:text/html;charset=utf-8,%3C!--argo-library--%3E";

// The library page: the list pages' cream, a row of its pages, the search field, the count, then the list or the
// media grid.
constexpr std::string_view kLibraryStart =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Library</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0 auto;max-width:960px;padding:48px 32px;color:#111827;"
    "font:14px/1.4 'Segoe UI',system-ui,sans-serif}"
    "h1{font:400 40px 'Instrument Serif',Georgia,serif;margin:0 0 16px}"
    "nav{display:flex;gap:4px;margin-bottom:16px}"
    "nav button{font:inherit;color:#4B5563;background:none;border:0;border-radius:6px;padding:6px 12px;cursor:pointer}"
    "nav button[aria-selected=true]{background:#fff;color:#111827;box-shadow:0 0 0 1px #E5E0D5}"
    "button:focus-visible,a:focus-visible,input:focus{outline:2px solid #1F4E79;outline-offset:2px}"
    "input{box-sizing:border-box;width:100%;padding:8px 12px;border:1px solid #D6D1C4;border-radius:10px;"
    "background:#fff;color:#111827;font:inherit;outline:none}"
    ".count{color:#4B5563;font-size:12px;margin:12px 0 8px}"
    ".row{display:flex;gap:12px;align-items:center;padding:6px 8px;margin:0 -8px;border-radius:6px}"
    ".row:hover{background:#ECE8DF}"
    ".row .main{flex:1;min-width:0;display:block;color:inherit;text-decoration:none;cursor:pointer;background:none;"
    "border:0;font:inherit;text-align:left;padding:0}"
    ".title{display:block;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}"
    ".detail{display:block;color:#4B5563;font-size:12px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}"
    ".act{font:12px 'Segoe UI',system-ui,sans-serif;color:#1F4E79;background:none;border:0;border-radius:6px;"
    "padding:4px 8px;cursor:pointer}"
    ".act:hover{background:#E0DACD}"
    ".grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(200px,1fr));gap:12px}"
    ".tile{background:#fff;border:1px solid #E5E0D5;border-radius:10px;overflow:hidden;display:flex;flex-direction:column}"
    ".tile .main{border:0;padding:0;background:#ECE8DF;cursor:pointer;height:150px;display:flex;align-items:center;"
    "justify-content:center;color:#4B5563;font:inherit}"
    ".tile img{width:100%;height:150px;object-fit:cover;display:block}"
    ".tile .name{padding:6px 8px 0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}"
    ".tile .acts{display:flex;justify-content:space-between;padding:2px 4px 4px}"
    ".empty{color:#4B5563;margin-top:28px}"
    "</style></head><body><h1>Library</h1><nav id=\"nav\" role=\"tablist\"></nav>"
    "<input id=\"q\" type=\"search\"><div class=\"count\" id=\"count\"></div><div id=\"list\"></div>"
    "<script>const lists=";

constexpr std::string_view kLibraryEnd =
    ";"
    "const nav=document.getElementById('nav'),field=document.getElementById('q'),"
    "count=document.getElementById('count'),list=document.getElementById('list');let n=0,page=null;"
    "function send(k,i){history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+i)}"
    "function el(t,c,x){const e=document.createElement(t);if(c)e.className=c;if(x!==undefined)e.textContent=x;return e}"
    "function host(u){try{return new URL(u).hostname.replace(/^www\\./,'')}catch(e){return ''}}"
    "function when(t){return t?new Date(t*1000).toLocaleDateString(undefined,{day:'numeric',month:'short',year:'numeric'}):''}"
    "function act(label,k,i){const b=el('button','act',label);b.addEventListener('click',e=>{e.stopPropagation();"
    "send(page.id+k,i);if(k==='hide'){page.items[i].gone=true;draw()}});return b}"
    "function draw(){const q=field.value.trim().toLowerCase();list.textContent='';"
    "field.placeholder=page.prompt;field.setAttribute('aria-label',page.prompt);"
    "const live=page.items.map((it,i)=>[it,i]).filter(([it])=>!it.gone),"
    "shown=live.filter(([it])=>!q||it.title.toLowerCase().includes(q)||(it.detail||'').toLowerCase().includes(q)"
    "||(it.url||'').toLowerCase().includes(q));"
    "count.textContent=shown.length<live.length?shown.length+' of '+live.length:live.length+' '+(live.length===1?page.one:page.many);"
    "if(page.id==='media'){const g=el('div','grid');for(const[it,i]of shown){const t=el('div','tile'),m=el('button','main');"
    "m.setAttribute('aria-label','Open '+it.title);"
    "if(it.thumb){const im=document.createElement('img');im.src=it.thumb;im.alt='';m.appendChild(im)}"
    "else m.textContent=it.video?'Video':'Picture';"
    "m.addEventListener('click',()=>send('mediaopen',i));t.append(m,el('div','name',it.title));"
    "const a=el('div','acts');a.append(act('Show in folder','reveal',i),act('Hide from Library','hide',i));"
    "t.appendChild(a);g.appendChild(t)}list.appendChild(g)}"
    "else for(const[it,i]of shown){const r=el('div','row');let m;"
    "if(page.id==='archive'){m=el('a','main');if(/^https?:/i.test(it.url))m.href=it.url}"
    "else{m=el('button','main');m.addEventListener('click',()=>send(page.id+'open',i))}"
    "m.append(el('span','title',it.title||host(it.url)||it.url),"
    "el('span','detail',it.detail||(page.id==='archive'?host(it.url)+' \u00b7 '+when(it.date):'')));r.appendChild(m);"
    "if(page.id==='downloads')r.append(act('Show in folder','reveal',i),act('Hide from Library','hide',i));"
    "list.appendChild(r)}"
    "if(!shown.length)list.appendChild(el('p','empty',q?'Nothing matches.':'Nothing here yet.'))}"
    "function show(p){page=p;for(const b of nav.children)b.setAttribute('aria-selected',b.dataset.id===p.id);"
    "field.value='';draw();field.focus()}"
    "for(const p of lists){const b=el('button','',p.title);b.dataset.id=p.id;b.setAttribute('role','tab');"
    "b.addEventListener('click',()=>show(p));nav.appendChild(b)}"
    "field.addEventListener('input',draw);"
    "show(lists.find(p=>p.id===start)||lists[0]);"
    "</script></body></html>";

}  // namespace

std::optional<std::pair<std::string, std::string>> SettingsPageChange(std::string_view url, std::string_view token) {
  if (!IsSettingsPage(url)) return std::nullopt;
  return FragmentChange(url, token);
}

std::string LibraryPageUrl(const std::vector<LibraryList>& lists, std::string_view start, std::string_view token) {
  std::string html(kLibraryStart);
  html += '[';
  for (size_t i = 0; i < lists.size(); ++i) {
    const LibraryList& l = lists[i];
    if (i) html += ',';
    html += "{id:" + JsonString(l.id) + ",title:" + JsonString(l.title) + ",one:" + JsonString(l.one) +
            ",many:" + JsonString(l.many) + ",prompt:" + JsonString(l.prompt) + ",items:[";
    for (size_t j = 0; j < l.items.size(); ++j) {
      const LibraryItem& it = l.items[j];
      if (j) html += ',';
      html += "{title:" + JsonString(it.title) + ",detail:" + JsonString(it.detail) + ",url:" + JsonString(it.url) +
              ",thumb:" + JsonString(it.thumb) + ",date:" + std::to_string(it.date) +
              ",video:" + (it.video ? "true" : "false") + '}';
    }
    html += "]}";
  }
  html += "];const start=" + JsonString(start) + ";const token=" + JsonString(token);
  html += kLibraryEnd;
  return std::string(kLibraryPrefix) + PercentEncode(html);
}

namespace {

constexpr std::string_view kTaskManagerPrefix = "data:text/html;charset=utf-8,%3C!--argo-tasks--%3E";

constexpr std::string_view kTaskManagerStart =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Task Manager</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0 auto;max-width:880px;padding:48px 32px;color:#111827;"
    "font:14px/1.4 'Segoe UI',system-ui,sans-serif}"
    "h1{font:400 40px 'Instrument Serif',Georgia,serif;margin:0 0 4px}"
    ".summary{color:#4B5563;margin-bottom:20px}"
    "table{width:100%;border-collapse:collapse;background:#fff;border:1px solid #E5E0D5;border-radius:10px;"
    "overflow:hidden;font-variant-numeric:tabular-nums}"
    "th{font-size:12px;font-weight:600;color:#4B5563;text-align:left;padding:8px 12px;border-bottom:1px solid #EEEAE1}"
    "td{padding:6px 12px;border-top:1px solid #EEEAE1;white-space:nowrap}"
    "td.title{max-width:360px;overflow:hidden;text-overflow:ellipsis}"
    "th.n,td.n{text-align:right}td.kind{color:#4B5563}"
    "button{font:12px 'Segoe UI',system-ui,sans-serif;color:#7A2E2E;background:none;border:0;border-radius:6px;"
    "padding:4px 8px;cursor:pointer}"
    "button:hover{background:#F1E7E3}button:focus-visible{outline:2px solid #1F4E79;outline-offset:2px}"
    "</style></head><body><h1>Task Manager</h1><div class=\"summary\" id=\"summary\">Reading processes\u2026</div>"
    "<table><thead><tr><th>Process</th><th>Kind</th><th class=\"n\">Memory</th><th class=\"n\">Processor</th>"
    "<th></th></tr></thead><tbody id=\"rows\"></tbody></table><script>const token=";

constexpr std::string_view kTaskManagerEnd =
    ";let n=0;const body=document.getElementById('rows');"
    "function td(c,t){const e=document.createElement('td');if(c)e.className=c;if(t!==undefined)e.textContent=t;return e}"
    "window.argoTasks=function(summary,rows){document.getElementById('summary').textContent=summary;"
    "const focused=document.activeElement&&document.activeElement.dataset.id;body.textContent='';"
    "for(const[id,kind,title,memory,cpu,killable]of rows){const tr=document.createElement('tr');"
    "tr.append(td('title',title),td('kind',kind),td('n',memory),td('n',cpu));const last=td('n');"
    "if(killable){const b=document.createElement('button');b.textContent='End Process';b.dataset.id=id;"
    "b.setAttribute('aria-label','End '+title);"
    "b.addEventListener('click',()=>history.replaceState(null,'','#argo:'+token+':'+(++n)+':end='+id));"
    "last.appendChild(b);if(String(id)===focused)setTimeout(()=>b.focus())}"
    "tr.appendChild(last);body.appendChild(tr)}};"
    "</script></body></html>";

}  // namespace

std::string TaskManagerPageUrl(std::string_view token) {
  std::string html(kTaskManagerStart);
  html += JsonString(token);
  html += kTaskManagerEnd;
  return std::string(kTaskManagerPrefix) + PercentEncode(html);
}

std::string TaskManagerUpdate(std::string_view summary, const std::vector<std::vector<std::string>>& rows) {
  std::string script = "window.argoTasks&&argoTasks(" + JsonString(summary) + ",[";
  bool first = true;
  for (const std::vector<std::string>& row : rows) {
    if (row.size() != 6) continue;
    if (!first) script += ',';
    first = false;
    script += '[' + JsonString(row[0]) + ',' + JsonString(row[1]) + ',' + JsonString(row[2]) + ',' + JsonString(row[3]) +
              ',' + JsonString(row[4]) + ',' + (row[5] == "1" ? "true" : "false") + ']';
  }
  return script + "])";
}

bool IsTaskManagerPage(std::string_view url) {
  return url.substr(0, kTaskManagerPrefix.size()) == kTaskManagerPrefix;
}

std::optional<long long> TaskManagerEnd(std::string_view url, std::string_view token) {
  if (!IsTaskManagerPage(url)) return std::nullopt;
  const auto change = FragmentChange(url, token);
  if (!change || change->first != "end" || change->second.empty() || change->second.size() > 18) return std::nullopt;
  for (const char c : change->second) {
    if (c < '0' || c > '9') return std::nullopt;
  }
  return std::atoll(change->second.c_str());
}

bool IsLibraryPage(std::string_view url) { return url.substr(0, kLibraryPrefix.size()) == kLibraryPrefix; }

std::optional<std::pair<std::string, int>> LibraryPageAction(std::string_view url, std::string_view token) {
  if (!IsLibraryPage(url)) return std::nullopt;
  const auto change = FragmentChange(url, token);
  if (!change || change->second.empty() || change->second.size() > 6) return std::nullopt;
  for (const char c : change->second) {
    if (c < '0' || c > '9') return std::nullopt;
  }
  return std::make_pair(change->first, std::atoi(change->second.c_str()));
}

bool IsBuiltInPage(std::string_view url) {
  return IsStartPage(url) || IsHistoryPage(url) || IsArchivePage(url) || IsSettingsPage(url) || IsLibraryPage(url) ||
         IsTaskManagerPage(url);
}

}  // namespace argo::core
