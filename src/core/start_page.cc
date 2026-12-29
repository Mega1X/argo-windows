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
    // The media preview (ArgoCore MediaPreview): a panel over the dimmed page, 199/1728 of the width in from each
    // side and 133/1084 of the height from the top and bottom, a 46 px header, the picture 15 px inside the rest
    // over a blurred copy of itself.
    ".ov{position:fixed;inset:0;background:rgba(0,0,0,.45);z-index:9}.ov[hidden]{display:none}"
    ".pv{position:absolute;left:11.5%;right:11.5%;top:12.3%;bottom:12.3%;background:#fff;border-radius:16px;"
    "display:flex;flex-direction:column;box-shadow:0 12px 40px rgba(0,0,0,.3);transform-origin:0 0}"
    ".hd{height:46px;flex:none;display:flex;align-items:center;gap:4px;padding:0 8px}"
    ".ib{width:32px;height:32px;flex:none;border:0;border-radius:6px;background:none;color:#111827;cursor:pointer;"
    "font:16px 'Segoe UI',system-ui,sans-serif}"
    ".ib:hover{background:#ECE8DF}.ib:disabled{color:#C9C3B6;background:none;cursor:default}"
    ".info{flex:1;min-width:0;padding:0 8px}"
    ".info .nm{display:block;font-weight:600;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}"
    ".info .ag{display:block;color:#4B5563;font-size:12px}"
    ".op{flex:none;font:12px 'Segoe UI',system-ui,sans-serif;color:#fff;background:#1F4E79;border:0;border-radius:16px;"
    "padding:6px 12px;margin-left:4px;cursor:pointer}"
    ".mw{position:relative}"
    ".mn{position:absolute;top:36px;right:0;min-width:180px;background:#fff;border:1px solid #E5E0D5;border-radius:10px;"
    "padding:4px;box-shadow:0 8px 24px rgba(0,0,0,.18);z-index:1}.mn[hidden]{display:none}"
    ".mn button{display:block;width:100%;text-align:left;font:inherit;color:#111827;background:none;border:0;"
    "border-radius:6px;padding:6px 10px;cursor:pointer}.mn button:hover,.mn button:focus{background:#ECE8DF}"
    ".mn hr{border:0;border-top:1px solid #EEEAE1;margin:4px 0}"
    ".bx{position:relative;flex:1;margin:0 15px 15px;overflow:hidden;border-radius:10px;background:#ECE8DF}"
    ".bx .blur{position:absolute;left:-40px;top:-40px;width:calc(100% + 80px);height:calc(100% + 80px);"
    "object-fit:cover;filter:blur(30px);opacity:.55}"
    ".bx .pic{position:absolute;inset:0;width:100%;height:100%;object-fit:contain}"
    ".bx .none{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;color:#4B5563}"
    "</style></head><body><h1>Library</h1><nav id=\"nav\" role=\"tablist\"></nav>"
    "<input id=\"q\" type=\"search\"><div class=\"count\" id=\"count\"></div><div id=\"list\"></div>"
    "<script>const lists=";

constexpr std::string_view kLibraryEnd =
    ";"
    "const nav=document.getElementById('nav'),field=document.getElementById('q'),"
    "count=document.getElementById('count'),list=document.getElementById('list');let n=0,page=null,cur=[];"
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
    "cur=shown;if(page.id==='media'){const g=el('div','grid');for(const[it,i]of shown){const t=el('div','tile'),m=el('button','main');"
    "m.setAttribute('aria-label','Open '+it.title);"
    "if(it.thumb){const im=document.createElement('img');im.src=it.thumb;im.alt='';m.appendChild(im)}"
    "else m.textContent=it.video?'Video':'Picture';"
    "m.dataset.i=i;m.addEventListener('click',()=>preview(i,m));t.append(m,el('div','name',it.title));"
    "const a=el('div','acts');a.append(act('Show in folder','reveal',i),act('Hide from Library','hide',i));"
    "t.appendChild(a);g.appendChild(t)}list.appendChild(g)}"
    "else for(const[it,i]of shown){const r=el('div','row');let m;"
    "if(page.id==='archive'){m=el('a','main');if(/^https?:/i.test(it.url))m.href=it.url}"
    "else{m=el('button','main');m.addEventListener('click',()=>send(page.id+'open',i))}"
    "m.append(el('span','title',it.title||host(it.url)||it.url),"
    "el('span','detail',it.detail||(page.id==='archive'?host(it.url)+' \u00b7 '+when(it.date):'')));r.appendChild(m);"
    "if(page.id==='downloads')r.append(act('Show in folder','reveal',i),act('Hide from Library','hide',i));"
    "if(page.id==='boosts')r.append(act('Delete','hide',i));"
    "list.appendChild(r)}"
    "if(!shown.length)list.appendChild(el('p','empty',q?'Nothing matches.':'Nothing here yet.'))}"
    "function show(p){page=p;for(const b of nav.children)b.setAttribute('aria-selected',b.dataset.id===p.id);"
    "field.value='';draw();field.focus()}"
    "for(const p of lists){const b=el('button','',p.title);b.dataset.id=p.id;b.setAttribute('role','tab');"
    "b.addEventListener('click',()=>show(p));nav.appendChild(b)}"
    "field.addEventListener('input',draw);"
    // A picked picture or video opens over the page; ‹ › and the arrow keys step through the grid's order and stop
    // at its ends; ✕, Esc or a press on the dimmed page closes it. Argo gives its bigger copy and the app that opens
    // it through argoPreview(item, picture, app).
    "const ov=el('div','ov'),pv=el('div','pv'),hd=el('div','hd'),bx=el('div','bx'),info=el('div','info'),"
    "nm=el('span','nm'),ag=el('span','ag'),mw=el('div','mw'),mn=el('div','mn'),"
    "xb=el('button','ib','\u2715'),bk=el('button','ib','\u2039'),fw=el('button','ib','\u203a'),"
    "mb=el('button','ib','\u22ef'),ob=el('button','op');"
    "ov.hidden=true;mn.hidden=true;ov.setAttribute('role','dialog');ov.setAttribute('aria-modal','true');"
    "xb.setAttribute('aria-label','Close');bk.setAttribute('aria-label','Previous');fw.setAttribute('aria-label','Next');"
    "mb.setAttribute('aria-label','More');mb.setAttribute('aria-haspopup','menu');mn.setAttribute('role','menu');"
    "info.append(nm,ag);mw.append(mb,mn);hd.append(xb,bk,fw,info,mw,ob);pv.append(hd,bx);ov.appendChild(pv);"
    "document.body.appendChild(ov);"
    "let set=[],at=0,from=null;const big={},apps={},asked={};"
    "const still=matchMedia('(prefers-reduced-motion: reduce)');"
    "function age(t){const s=Date.now()/1000-t;if(s<60)return 'Just now';"
    "const f=new Intl.RelativeTimeFormat('en',{numeric:'always'});"
    "for(const[d,u]of[[31536000,'year'],[2592000,'month'],[604800,'week'],[86400,'day'],[3600,'hour'],[60,'minute']])"
    "if(s>=d)return f.format(-Math.floor(s/d),u)}"
    "function paint(){const[it,i]=set[at];nm.textContent=it.title;ag.textContent=it.date?age(it.date):'';"
    "bk.disabled=at<=0;fw.disabled=at>=set.length-1;ob.textContent=(apps[i]?'Open in '+apps[i]:'Open')+' \u2197';"
    "bx.textContent='';const src=big[i]||it.thumb;"
    "if(src){const b=document.createElement('img'),p=document.createElement('img');b.className='blur';b.alt='';"
    "b.src=src;p.className='pic';p.alt=it.title;p.src=src;bx.append(b,p)}"
    "else bx.appendChild(el('div','none',it.video?'Video':'Picture'));"
    "if(!asked[i]){asked[i]=1;send('mediapreview',i)}}"
    "function preview(i,tile){set=cur.slice();at=set.findIndex(([,j])=>j===i);if(at<0)return;from=tile;"
    "ov.hidden=false;mn.hidden=true;paint();xb.focus();"
    "if(tile&&!still.matches){const a=tile.getBoundingClientRect(),b=pv.getBoundingClientRect();"
    "pv.animate([{transform:'translate('+(a.left-b.left)+'px,'+(a.top-b.top)+'px) scale('+a.width/b.width+','+"
    "a.height/b.height+')',opacity:.4},{transform:'none',opacity:1}],{duration:210,easing:'cubic-bezier(.2,.75,.25,1)'})}}"
    "function shut(){if(ov.hidden)return;ov.hidden=true;mn.hidden=true;"
    "const t=from&&from.isConnected?from:list.querySelector('[data-i=\"'+(set[at]||[])[1]+'\"]');if(t)t.focus()}"
    "function step(d){mn.hidden=true;const k=at+d;if(k<0||k>=set.length)return;at=k;"
    "from=list.querySelector('[data-i=\"'+set[at][1]+'\"]');paint()}"
    "function item(label,k){const b=el('button','',label);b.setAttribute('role','menuitem');"
    "b.addEventListener('click',()=>{const[it,i]=set[at];mn.hidden=true;mb.focus();send('media'+k,i);"
    "if(k==='hide'){it.gone=true;draw();set.splice(at,1);if(!set.length){from=null;shut();return}"
    "at=Math.min(at,set.length-1);paint()}});return b}"
    "function menu(){const[it]=set[at];mn.textContent='';"
    "mn.append(item(it.video?'Copy Video':'Copy Image','copy'),document.createElement('hr'),"
    "item('Show in folder','reveal'),document.createElement('hr'),item('Hide from Library','hide'));"
    "mn.hidden=false;mn.querySelector('button').focus()}"
    "xb.addEventListener('click',shut);bk.addEventListener('click',()=>step(-1));fw.addEventListener('click',()=>step(1));"
    "mb.addEventListener('click',e=>{e.stopPropagation();if(mn.hidden)menu();else mn.hidden=true});"
    "ob.addEventListener('click',()=>send('mediaopen',set[at][1]));"
    "ov.addEventListener('click',e=>{if(e.target===ov)shut();else if(!mn.contains(e.target))mn.hidden=true});"
    "ov.addEventListener('keydown',e=>{if(e.key==='Escape'){e.preventDefault();if(!mn.hidden){mn.hidden=true;mb.focus()}"
    "else shut()}else if(!mn.hidden&&(e.key==='ArrowDown'||e.key==='ArrowUp')){e.preventDefault();"
    "const b=[...mn.querySelectorAll('button')],k=b.indexOf(document.activeElement);"
    "b[(k+(e.key==='ArrowDown'?1:b.length-1))%b.length].focus()}"
    "else if(mn.hidden&&(e.key==='ArrowLeft'||e.key==='ArrowRight')){e.preventDefault();step(e.key==='ArrowLeft'?-1:1)}});"
    "window.argoPreview=function(i,src,app){if(src)big[i]=src;if(app)apps[i]=app;"
    "if(!ov.hidden&&set[at]&&set[at][1]===i)paint()};"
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
    "td.title{max-width:0;width:100%;overflow:hidden;text-overflow:ellipsis}"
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

namespace {

constexpr std::string_view kBoostEditorPrefix = "data:text/html;charset=utf-8,%3C!--argo-boost--%3E";

// The boost editor: the boost's name and switch, then its colours, its text and its code, and Delete Boost. Each
// change goes back to Argo at once as the page's own fragment, numbers whole and text as hex.
constexpr std::string_view kBoostEditorStart =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Boost</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0;padding:20px 20px 28px;color:#111827;font:13px/1.4 'Segoe UI',system-ui,sans-serif}"
    "header{display:flex;align-items:center;gap:8px}"
    "#name{flex:1;min-width:0;font:400 26px 'Instrument Serif',Georgia,serif;border:0;background:none;color:#111827;"
    "padding:2px 4px;margin:0 -4px;border-radius:6px;outline:none}"
    "#name:focus{background:#fff;box-shadow:0 0 0 2px #1F4E79}"
    ".host{color:#4B5563;font-size:12px;margin:2px 0 16px}"
    "section{background:#fff;border:1px solid #E5E0D5;border-radius:10px;padding:12px 14px;margin-bottom:12px}"
    "h2{font-size:12px;font-weight:600;color:#4B5563;margin:0 0 8px}"
    "label{display:flex;align-items:center;gap:8px;min-height:28px}"
    "label span{width:84px;flex:none}"
    "input[type=range]{flex:1;accent-color:#1F4E79}"
    "#hue{-webkit-appearance:none;appearance:none;height:8px;border-radius:4px;"
    "background:linear-gradient(to right,#f00,#ff0,#0f0,#0ff,#00f,#f0f,#f00)}"
    "#hue::-webkit-slider-thumb{-webkit-appearance:none;width:16px;height:16px;border-radius:50%;background:#fff;"
    "border:2px solid #111827}"
    "select,textarea{font:inherit;color:#111827;border:1px solid #D6D1C4;border-radius:6px;background:#fff}"
    "select{flex:1;padding:4px 6px}"
    "textarea{box-sizing:border-box;width:100%;min-height:92px;padding:8px;margin:4px 0 8px;"
    "font:12px/1.45 'Cascadia Mono',Consolas,monospace;resize:vertical}"
    "button{font:inherit;border:0;border-radius:6px;padding:6px 12px;cursor:pointer}"
    ".quiet{background:#ECE8DF;color:#111827}.quiet:hover{background:#E0DACD}"
    ".go{background:#1F4E79;color:#fff}"
    ".delete{background:none;color:#7A2E2E;padding-left:0}.delete:hover{text-decoration:underline}"
    "button:focus-visible,select:focus-visible,textarea:focus-visible,input:focus-visible{outline:2px solid #1F4E79;"
    "outline-offset:2px}"
    ".row{display:flex;gap:8px;align-items:center;margin-top:6px}"
    ".help{color:#4B5563;margin:0 0 8px}"
    "#zapped button{display:flex;gap:8px;width:100%;margin-top:6px;text-align:left}"
    "#zapped span{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}"
    "</style></head><body>"
    "<header><input id=\"name\" aria-label=\"Name\" maxlength=\"80\">"
    "<label><input type=\"checkbox\" id=\"enabled\"> On</label></header><div class=\"host\" id=\"host\"></div>"
    "<section><h2>Colours</h2>"
    "<label><span>Tint</span><input type=\"range\" id=\"hue\" min=\"0\" max=\"360\"></label>"
    "<label><span>Strength</span><input type=\"range\" id=\"strength\" min=\"0\" max=\"100\"></label>"
    "<label><span>Contrast</span><input type=\"range\" id=\"contrast\" min=\"0\" max=\"100\"></label>"
    "<label><span>Brightness</span><input type=\"range\" id=\"brightness\" min=\"0\" max=\"100\"></label>"
    "<label><span>Saturation</span><input type=\"range\" id=\"saturation\" min=\"0\" max=\"100\"></label>"
    "<label><input type=\"checkbox\" id=\"invert\"> Invert lightness</label>"
    "<div class=\"row\"><button class=\"quiet\" id=\"reset\">Reset colours</button></div></section>"
    "<section><h2>Text</h2>"
    "<label><span>Font</span><select id=\"font\"></select></label>"
    "<label><span>Size</span><input type=\"range\" id=\"size\" min=\"50\" max=\"200\" step=\"5\"></label>"
    "<label><span>Case</span><select id=\"textCase\"></select></label></section>"
    "<section><h2>Zap</h2><p class=\"help\" id=\"zaphelp\"></p>"
    "<button class=\"quiet\" id=\"zap\" aria-pressed=\"false\">Zap</button><div id=\"zapped\"></div></section>"
    "<section><h2>Code</h2>"
    "<label for=\"css\">CSS</label><textarea id=\"css\" spellcheck=\"false\"></textarea>"
    "<label for=\"js\">JavaScript</label><textarea id=\"js\" spellcheck=\"false\"></textarea>"
    "<div class=\"row\"><button class=\"go\" id=\"apply\">Apply code</button></div></section>"
    "<button class=\"delete\" id=\"delete\">Delete Boost</button>"
    "<script>const b=JSON.parse(";

constexpr std::string_view kBoostEditorEnd =
    ";let n=0;const $=i=>document.getElementById(i);"
    "function send(k,v){history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+v)}"
    "function hex(t){return Array.from(new TextEncoder().encode(t),x=>x.toString(16).padStart(2,'0')).join('')}"
    "$('name').value=b.name;$('host').textContent=b.host;$('enabled').checked=b.enabled;$('invert').checked=b.invert;"
    "for(const k of['hue','strength','contrast','brightness','saturation','size'])$(k).value=b[k];"
    "const f=$('font');f.add(new Option(\"Site\u2019s own\",'none'));"
    "b.fonts.forEach((x,i)=>{const o=new Option(x,String(i));o.style.fontFamily=x;f.add(o)});"
    "f.value=b.font<0?'none':String(b.font);"
    "for(const[v,t]of b.cases)$('textCase').add(new Option(t,v));$('textCase').value=b.textCase;"
    "$('css').value=b.css;$('js').value=b.js;"
    "const timers={};function later(k,v){clearTimeout(timers[k]);timers[k]=setTimeout(()=>send(k,v),120)}"
    "for(const k of['hue','strength','contrast','brightness','saturation','size']){"
    "$(k).addEventListener('input',()=>later(k,$(k).value));$(k).addEventListener('change',()=>send(k,$(k).value))}"
    "for(const k of['enabled','invert'])$(k).addEventListener('change',()=>send(k,$(k).checked?1:0));"
    "f.addEventListener('change',()=>send('font',f.value));"
    "$('textCase').addEventListener('change',()=>send('textCase',$('textCase').value));"
    "$('name').addEventListener('change',()=>send('name',hex($('name').value)));"
    "$('name').addEventListener('keydown',e=>{if(e.key==='Enter')$('name').blur()});"
    "$('reset').addEventListener('click',()=>{send('resetColors',1);$('hue').value=0;$('strength').value=0;"
    "$('invert').checked=false;for(const k of['contrast','brightness','saturation'])$(k).value=50});"
    "$('apply').addEventListener('click',()=>send('code',hex($('css').value)+'x'+hex($('js').value)));"
    "$('delete').addEventListener('click',()=>send('delete',1));"
    // Zap: on, what's clicked on the page is hidden. Each thing hidden is a button that brings it back; the page dims
    // while the pointer is on one. Argo answers with argoZapping and argoState.
    "let zapping=false;"
    "function argoZapping(on){zapping=on;$('zap').textContent=on?'Done':'Zap';$('zap').setAttribute('aria-pressed',on);"
    "$('zaphelp').textContent=on?'Click something on the page to hide it.':'Hide parts of the page.'}"
    "function argoState(s){const l=$('zapped');l.textContent='';s.zapped.forEach((z,i)=>{"
    "const r=document.createElement('button'),t=document.createElement('span');r.className='quiet';t.textContent=z;"
    "r.title=z;r.append(t,'Restore');r.addEventListener('click',()=>send('unzap',i));"
    "r.addEventListener('mouseenter',()=>{if(zapping)send('dim',1)});"
    "r.addEventListener('mouseleave',()=>{if(zapping)send('dim',0)});l.append(r)})}"
    "$('zap').addEventListener('click',()=>send('zap',zapping?0:1));argoZapping(false);argoState({zapped:b.zapped||[]});"
    "</script></body></html>";

}  // namespace

std::string BoostEditorPageUrl(std::string_view state, std::string_view token) {
  std::string html(kBoostEditorStart);
  html += JsonString(state);
  html += ");const token=" + JsonString(token);
  html += kBoostEditorEnd;
  return std::string(kBoostEditorPrefix) + PercentEncode(html);
}

bool IsBoostEditorPage(std::string_view url) {
  return url.substr(0, kBoostEditorPrefix.size()) == kBoostEditorPrefix;
}

std::optional<std::pair<std::string, std::string>> BoostEditorChange(std::string_view url, std::string_view token) {
  if (!IsBoostEditorPage(url) && !IsThemeEditorPage(url) && !IsLinkRoutesPage(url) && !IsLiveFolderPage(url) &&
      !IsAgentsPage(url) && !IsShortcutsPage(url) && !IsBlockListsPage(url) && !IsWelcomePage(url) && !IsFolderPreviewPage(url) &&
      !IsAppMenuPage(url)) {
    return std::nullopt;
  }
  return FragmentChange(url, token);
}

namespace {

constexpr std::string_view kThemeEditorPrefix = "data:text/html;charset=utf-8,%3C!--argo-theme--%3E";

// The theme editor: a pad of every hue, full in the middle and paler toward the rim, the presets and the strength.
// The pad takes the arrow keys as well: left and right turn the hue, up and down move out and in.
constexpr std::string_view kThemeEditorPage =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Theme color</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0;padding:20px 20px 28px;color:#111827;font:13px/1.4 'Segoe UI',system-ui,sans-serif}"
    "h1{font:400 26px 'Instrument Serif',Georgia,serif;margin:0}"
    ".space{color:#4B5563;font-size:12px;margin:2px 0 16px}"
    "section{background:#fff;border:1px solid #E5E0D5;border-radius:10px;padding:14px;margin-bottom:12px}"
    "h2{font-size:12px;font-weight:600;color:#4B5563;margin:0 0 8px}"
    "#pad{position:relative;width:240px;height:240px;margin:0 auto;border-radius:50%;touch-action:none;cursor:pointer;"
    "background:radial-gradient(closest-side,rgba(255,255,255,0),rgba(255,255,255,.9)),"
    "conic-gradient(from 90deg,#f00,#ff0,#0f0,#0ff,#00f,#f0f,#f00)}"
    "#knob{position:absolute;width:28px;height:28px;margin:-14px 0 0 -14px;border-radius:50%;border:3px solid #fff;"
    "box-sizing:border-box;box-shadow:0 0 0 1px rgba(17,24,39,.35),0 2px 6px rgba(17,24,39,.25);pointer-events:none}"
    ".row{display:flex;justify-content:space-between;margin-top:8px}"
    ".row button{width:24px;height:24px;border-radius:50%;border:1px solid rgba(17,24,39,.15);padding:0;cursor:pointer}"
    ".row button[aria-pressed=true]{box-shadow:0 0 0 2px #fff,0 0 0 4px #1F4E79}"
    "input[type=range]{width:100%;accent-color:#1F4E79;margin:0}"
    "#sides{display:flex;gap:16px}#sides label{display:flex;gap:6px;align-items:center}#sides input{accent-color:#1F4E79;margin:0}"
    "#pad:focus-visible,button:focus-visible,input:focus-visible{outline:2px solid #1F4E79;outline-offset:3px}"
    "</style></head><body>"
    "<h1>Theme color</h1><div class=\"space\" id=\"space\"></div>"
    "<section><div id=\"pad\" tabindex=\"0\" role=\"slider\" aria-label=\"Hue\" aria-valuemin=\"0\" "
    "aria-valuemax=\"359\"><div id=\"knob\"></div></div></section>"
    "<section><h2 id=\"a\">Appearance</h2><div id=\"sides\" role=\"radiogroup\" aria-labelledby=\"a\"></div></section>"
    "<section><h2>Presets</h2><div id=\"presets\"></div></section>"
    "<section><h2 id=\"s\">Strength</h2>"
    "<input type=\"range\" id=\"strength\" min=\"0\" max=\"100\" aria-labelledby=\"s\"></section>"
    "<script>let t=JSON.parse(@STATE@);const token=@TOKEN@;let n=0;const $=i=>document.getElementById(i);"
    "function send(k,v){history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+v)}"
    "const pad=$('pad'),knob=$('knob');"
    "function draw(){const a=t.hue*Math.PI/180,r=Math.min(100,t.distance)*1.2;knob.style.left=120+r*Math.cos(a)+'px';"
    "knob.style.top=120+r*Math.sin(a)+'px';knob.style.background=t.color||'transparent';"
    "pad.setAttribute('aria-valuenow',t.hue);pad.setAttribute('aria-valuetext',t.color);"
    "document.querySelectorAll('.row button').forEach(b=>b.setAttribute('aria-pressed',b.dataset.c===t.color))}"
    // Argo's answer to a change: the colour it became. The knob stays where it was put, since the screen's nearest
    // colour can be a little off it, and goes to a preset's place.
    "let held=false,timer=0,picked=false;"
    "function argoTheme(s){t.color=s.color;if(picked){t.hue=s.hue;t.distance=s.distance}picked=false;draw()}"
    "function move(now){clearTimeout(timer);timer=setTimeout(()=>send('pad',t.hue+'x'+t.distance),now?0:120)}"
    "function at(e){const b=pad.getBoundingClientRect(),x=e.clientX-b.left-120,y=e.clientY-b.top-120;"
    "t.hue=Math.round(Math.atan2(y,x)*180/Math.PI+360)%360;t.distance=Math.min(100,Math.round(Math.hypot(x,y)/1.2));"
    "draw()}"
    "pad.addEventListener('pointerdown',e=>{held=true;pad.setPointerCapture(e.pointerId);at(e);move(false)});"
    "pad.addEventListener('pointermove',e=>{if(held){at(e);move(false)}});"
    "for(const u of['pointerup','pointercancel'])pad.addEventListener(u,()=>{if(held){held=false;move(true)}});"
    "pad.addEventListener('keydown',e=>{const d={ArrowRight:[5,0],ArrowLeft:[-5,0],ArrowUp:[0,5],ArrowDown:[0,-5]}[e.key];"
    "if(!d)return;e.preventDefault();t.hue=(t.hue+d[0]+360)%360;t.distance=Math.max(0,Math.min(100,t.distance+d[1]));"
    "draw();move(false)});"
    "const names=['Bright','Pastel','Muted','Grey'];"
    "t.presets.forEach((g,i)=>{const r=document.createElement('div');r.className='row';g.forEach((c,j)=>{"
    "const b=document.createElement('button');b.style.background=c;b.dataset.c=c;b.setAttribute('aria-label',names[i]+' '+(j+1));"
    "b.addEventListener('click',()=>{picked=true;send('preset',i+'x'+j)});r.append(b)});$('presets').append(r)});"
    "let later=0;$('strength').addEventListener('input',()=>{t.strength=+$('strength').value;clearTimeout(later);"
    "later=setTimeout(()=>send('strength',$('strength').value),120)});"
    "for(const[v,l]of[['auto','Automatic'],['light','Light'],['dark','Dark']]){const w=document.createElement('label'),"
    "r=document.createElement('input');r.type='radio';r.name='side';r.checked=t.appearance===v;"
    "r.addEventListener('change',()=>send('appearance',v));w.append(r,l);$('sides').append(w)}"
    "$('space').textContent=t.name;$('strength').value=t.strength;draw();"
    "</script></body></html>";

}  // namespace

std::string ThemeEditorPageUrl(std::string_view state, std::string_view token) {
  std::string html(kThemeEditorPage);
  html.replace(html.find("@STATE@"), 7, JsonString(state));
  html.replace(html.rfind("@TOKEN@"), 7, JsonString(token));
  return std::string(kThemeEditorPrefix) + PercentEncode(html);
}

bool IsThemeEditorPage(std::string_view url) {
  return url.substr(0, kThemeEditorPrefix.size()) == kThemeEditorPrefix;
}

namespace {

constexpr std::string_view kLinkRoutesPrefix = "data:text/html;charset=utf-8,%3C!--argo-routes--%3E";

// Air Traffic Control: the default place, then a card a route, first match first. The whole list goes back after each
// change, as hex.
constexpr std::string_view kLinkRoutesPage =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Air Traffic Control</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0;padding:20px 20px 28px;color:#111827;font:13px/1.4 'Segoe UI',system-ui,sans-serif}"
    "h1{font:400 26px 'Instrument Serif',Georgia,serif;margin:0}"
    ".help{color:#4B5563;margin:4px 0 16px}"
    "section{background:#fff;border:1px solid #E5E0D5;border-radius:10px;padding:12px 14px;margin-bottom:12px}"
    "label{display:flex;align-items:center;gap:8px}"
    "select,input{font:inherit;color:#111827;border:1px solid #D6D1C4;border-radius:6px;background:#fff;padding:5px 6px;"
    "min-width:0;box-sizing:border-box}"
    "label select{flex:1}"
    ".row{display:flex;gap:8px;margin-bottom:8px}.row input{flex:1}"
    ".foot{display:flex;gap:4px;justify-content:flex-end;margin-top:8px}"
    "button{font:inherit;border:0;border-radius:6px;padding:6px 12px;cursor:pointer}"
    ".go{background:#1F4E79;color:#fff}"
    ".foot button{background:none;color:#4B5563;padding:2px 8px}.foot button:hover{background:#ECE8DF}"
    ".foot .remove{color:#7A2E2E}"
    "button:focus-visible,select:focus-visible,input:focus-visible{outline:2px solid #1F4E79;outline-offset:1px}"
    "</style></head><body>"
    "<h1>Air Traffic Control</h1><div class=\"help\">Where links from other apps open. The first route that fits wins.</div>"
    "<section><label>Any other link <select id=\"rest\"></select></label></section>"
    "<div id=\"routes\"></div><button class=\"go\" id=\"new\">New route</button>"
    "<script>const s=JSON.parse(@STATE@);const token=@TOKEN@;let n=0,timer=0;const $=i=>document.getElementById(i);"
    "function send(){clearTimeout(timer);const t=JSON.stringify({default:s.default,routes:s.routes});"
    "history.replaceState(null,'','#argo:'+token+':'+(++n)+':linkRoutes='+"
    "Array.from(new TextEncoder().encode(t),x=>x.toString(16).padStart(2,'0')).join(''))}"
    "function places(e,at,name){e.textContent='';e.setAttribute('aria-label',name);"
    "const add=(p,l,v)=>p.append(new Option(l,v)),spaces=s.spaces.map(([i,t])=>[i,t||'Space']);"
    "add(e,'Most recent space','recent');for(const[i,t]of spaces)add(e,t,'space:'+i);add(e,'Little window','little');"
    "for(const[i,t]of spaces)add(e,'Little window in '+t,'little:'+i);"
    "if(![...e.options].some(o=>o.value===at))add(e,'A space that is gone',at);e.value=at}"
    "function draw(){const l=$('routes');l.textContent='';s.routes.forEach((r,i)=>{const c=document.createElement('section'),"
    "row=document.createElement('div'),m=document.createElement('select'),x=document.createElement('input'),"
    "w=document.createElement('label'),to=document.createElement('select'),f=document.createElement('div');"
    "row.className='row';f.className='foot';for(const[v,t]of s.matches)m.append(new Option(t,v));m.value=r.match;"
    "m.setAttribute('aria-label','Match');m.addEventListener('change',()=>{r.match=m.value;send()});"
    "x.value=r.text;x.placeholder='example.com';x.maxLength=500;x.spellcheck=false;x.setAttribute('aria-label','Address');"
    "x.addEventListener('input',()=>{r.text=x.value;clearTimeout(timer);timer=setTimeout(send,400)});"
    "x.addEventListener('change',send);row.append(m,x);places(to,r.to,'Opens in');"
    "to.addEventListener('change',()=>{r.to=to.value;send()});w.append('Opens in',to);"
    "const b=(t,k,d)=>{const e=document.createElement('button');e.textContent=t;e.className=k;e.addEventListener('click',d);"
    "f.append(e)};if(i)b('Move up','',()=>{s.routes.splice(i-1,0,...s.routes.splice(i,1));draw();send()});"
    "b('Remove','remove',()=>{s.routes.splice(i,1);draw();send()});c.append(row,w,f);l.append(c)})}"
    "places($('rest'),s.default,'Any other link');$('rest').addEventListener('change',()=>{s.default=$('rest').value;send()});"
    // It has an id once Argo keeps it; until then a new one is given each time, which nothing refers to.
    "$('new').addEventListener('click',()=>{s.routes.push({id:'',match:'contains',text:'',to:'recent'});draw();"
    "$('routes').lastChild.querySelector('input').focus()});draw();"
    "</script></body></html>";

}  // namespace

namespace {

constexpr std::string_view kShortcutsPrefix = "data:text/html;charset=utf-8,%3C!--argo-shortcuts--%3E";

// The shortcuts: a search by name or keys, then each action, changed ones first. An action opens to take new keys: the
// next press with a key of its own is sent, and Esc, Tab and Enter stay the page's.
constexpr std::string_view kShortcutsPage =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Keyboard shortcuts</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0;padding:20px 20px 28px;color:#111827;font:13px/1.4 'Segoe UI',system-ui,sans-serif}"
    "h1{font:400 26px 'Instrument Serif',Georgia,serif;margin:0 0 12px}"
    "input[type=search]{width:100%;box-sizing:border-box;font:inherit;color:#111827;border:1px solid #D6D1C4;"
    "border-radius:10px;background:#fff;padding:8px 12px}"
    "#note{color:#4B5563;min-height:18px;margin:8px 0}"
    "h2{font-size:12px;font-weight:600;color:#4B5563;margin:12px 0 4px}"
    "section{background:#fff;border:1px solid #E5E0D5;border-radius:10px;overflow:hidden}"
    ".a+.a{border-top:1px solid #ECE8DF}"
    ".row{display:flex;align-items:center;gap:8px;width:100%;text-align:left;background:none;border:0;font:inherit;"
    "color:inherit;padding:9px 12px;cursor:pointer}.row:hover{background:#FBFAF7}.row span:first-child{flex:1}"
    "kbd{font:600 11px 'Segoe UI',system-ui,sans-serif;color:#1F4E79;background:#ECE8DF;border-radius:6px;"
    "padding:2px 6px;margin-left:3px}.keys{white-space:nowrap}.keys+.keys{margin-left:6px}"
    ".open{padding:0 12px 12px}.take{border:1px dashed #1F4E79;border-radius:6px;padding:8px;text-align:center;"
    "color:#1F4E79}.open label{display:flex;gap:6px;align-items:center;margin:10px 0 0}.open input{accent-color:#1F4E79;margin:0}"
    ".foot{display:flex;gap:4px;justify-content:flex-end;margin-top:8px}"
    ".foot button,#all{font:inherit;border:0;border-radius:6px;background:none;color:#4B5563;padding:4px 8px;cursor:pointer}"
    ".foot button:hover,#all:hover{background:#ECE8DF}#all{margin-top:12px}"
    "button:focus-visible,input:focus-visible,.take:focus-visible{outline:2px solid #1F4E79;outline-offset:-2px}"
    "</style></head><body><h1>Keyboard shortcuts</h1>"
    "<input type=\"search\" id=\"q\" placeholder=\"Search by name or keys\" aria-label=\"Search shortcuts\" autofocus>"
    "<div id=\"note\" role=\"status\"></div><div id=\"list\"></div>"
    "<button id=\"all\">Reset all shortcuts</button>"
    "<script>let s=JSON.parse(@STATE@);const token=@TOKEN@;let n=0,open=-1;const $=i=>document.getElementById(i);"
    "function send(k,v){history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+v)}"
    "function el(t,c,x){const e=document.createElement(t);if(c)e.className=c;if(x)e.textContent=x;return e}"
    "const flat=t=>t.toLowerCase().replace(/[\\s+]+/g,' ').trim();"
    "function fits(a,q){return!q||flat(a.name).includes(q)||a.keys.some(k=>flat(k.join(' ')).startsWith(q))}"
    "function press(e){if(['Escape','Tab','Enter'].includes(e.key)&&!e.ctrlKey&&!e.altKey){if(e.key==='Escape'){"
    "e.preventDefault();e.stopPropagation();show(-1)}return}"
    "e.preventDefault();e.stopPropagation();"
    "if(['Control','Shift','Alt','AltGraph','Meta','CapsLock'].includes(e.key)||e.repeat||e.metaKey)return;"
    "send('set',open+'x'+((e.ctrlKey?1:0)|(e.shiftKey?2:0)|(e.altKey?4:0))+'x'+e.keyCode)}"
    "function detail(a){const d=el('div','open'),t=el('div','take','Press the new keys');t.tabIndex=0;"
    "t.setAttribute('role','button');t.setAttribute('aria-label','Press the new keys for '+a.name);"
    "t.addEventListener('keydown',press);d.append(t);if(a.keys.length){const l=el('label'),c=el('input');c.type='checkbox';"
    "c.checked=a.websites;c.addEventListener('change',()=>send('websites',a.i+'x'+(c.checked?1:0)));"
    "l.append(c,'Let websites use these keys first');d.append(l)}"
    "const f=el('div','foot'),b=(x,k)=>{const e=el('button','',x);e.addEventListener('click',()=>send(k,a.i));f.append(e)};"
    "if(a.keys.length)b('Remove','remove');if(a.custom)b('Reset to default','reset');if(f.firstChild)d.append(f);return d}"
    "function draw(){const l=$('list'),q=flat($('q').value);l.textContent='';"
    "const all=s.actions.filter(a=>fits(a,q)).sort((a,b)=>a.name.localeCompare(b.name,undefined,{numeric:true}));"
    "for(const[t,g]of[['Your shortcuts',all.filter(a=>a.custom)],['Default shortcuts',all.filter(a=>!a.custom&&a.keys.length)],"
    "['No shortcut yet',all.filter(a=>!a.custom&&!a.keys.length)]]){"
    "if(!g.length)continue;l.append(el('h2','',t));const c=el('section');for(const a of g){const w=el('div','a'),r=el('button','row');"
    "r.append(el('span','',a.name));for(const k of a.keys){const z=el('span','keys');for(const x of k)z.append(el('kbd','',x));"
    "r.append(z)}r.dataset.i=a.i;r.setAttribute('aria-expanded',a.i===open);"
    "r.addEventListener('click',()=>show(a.i===open?-1:a.i));w.append(r);if(a.i===open)w.append(detail(a));c.append(w)}l.append(c)}"
    "if(!all.length)l.append(el('p','','No shortcuts found'));$('note').textContent=s.note||'';"
    "$('all').hidden=!s.actions.some(a=>a.custom)}"
    "function show(i){const was=open;open=i;s.note='';draw();const t=i<0?document.querySelector('[data-i=\"'+was+'\"]'):"
    "document.querySelector('.take');if(t)t.focus()}"
    "function argoShortcuts(x){const c=document.activeElement.type==='checkbox';s=x;draw();"
    "const t=document.querySelector(c?'.open input':'.take');if(t){t.focus();t.scrollIntoView({block:'nearest'})}}"
    "$('q').addEventListener('input',()=>{open=-1;draw()});$('all').addEventListener('click',()=>send('resetAll',1));draw();"
    "</script></body></html>";

}  // namespace

std::string ShortcutsPageUrl(std::string_view state, std::string_view token) {
  std::string html(kShortcutsPage);
  html.replace(html.rfind("@TOKEN@"), 7, JsonString(token));
  html.replace(html.find("@STATE@"), 7, JsonString(state));
  return std::string(kShortcutsPrefix) + PercentEncode(html);
}

bool IsShortcutsPage(std::string_view url) { return url.substr(0, kShortcutsPrefix.size()) == kShortcutsPrefix; }

std::string LinkRoutesPageUrl(std::string_view state, std::string_view token) {
  std::string html(kLinkRoutesPage);
  html.replace(html.find("@STATE@"), 7, JsonString(state));
  html.replace(html.rfind("@TOKEN@"), 7, JsonString(token));
  return std::string(kLinkRoutesPrefix) + PercentEncode(html);
}

bool IsLinkRoutesPage(std::string_view url) { return url.substr(0, kLinkRoutesPrefix.size()) == kLinkRoutesPrefix; }

namespace {

constexpr std::string_view kBlockListsPrefix = "data:text/html;charset=utf-8,%3C!--argo-block-lists--%3E";

// The block lists: each group's lists with a switch, one to add by its address, and the person's own filters. A list's
// name and address come from its publisher, so they only ever go in as text.
constexpr std::string_view kBlockListsPage =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Block lists</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0;padding:20px 20px 28px;color:#111827;font:13px/1.4 'Segoe UI',system-ui,sans-serif}"
    "h1{font:400 26px 'Instrument Serif',Georgia,serif;margin:0}"
    "h2,summary{font-size:12px;font-weight:600;color:#4B5563;margin:0 0 6px}summary{cursor:pointer;margin:0}"
    "details[open] summary{margin-bottom:6px}"
    ".help{color:#4B5563;margin:4px 0 12px}p{margin:6px 0 0;color:#4B5563;font-size:12px}"
    "section{background:#fff;border:1px solid #E5E0D5;border-radius:10px;padding:12px 14px;margin-bottom:12px}"
    ".row{display:flex;gap:8px;align-items:center;padding:4px 0}"
    "label{display:flex;flex:1;gap:8px;align-items:center;min-width:0}label div{min-width:0;overflow-wrap:anywhere}"
    "label span{display:block;color:#4B5563;font-size:12px}"
    "input[type=checkbox]{accent-color:#1F4E79;margin:0;flex:none}"
    "input[type=text],textarea{box-sizing:border-box;font:inherit;color:#111827;border:1px solid #D6D1C4;border-radius:6px;"
    "background:#fff;padding:6px 8px;min-width:0;flex:1}"
    "textarea{width:100%;height:140px;resize:vertical;font:12px/1.4 Consolas,monospace;margin:6px 0}"
    "button{font:inherit;border:0;border-radius:6px;padding:5px 12px;cursor:pointer;background:#ECE8DF;color:#111827}"
    "button:disabled{opacity:.5;cursor:default}.go{background:#1F4E79;color:#fff}.remove{background:none;color:#7A2E2E}"
    "#note:empty{display:none}#note{margin:0 0 12px}"
    ":focus-visible{outline:2px solid #1F4E79;outline-offset:1px}"
    "</style></head><body>"
    "<h1>Block lists</h1><div class=\"help\">Pick lists one by one, add a list by its address or write your own filters.</div>"
    "<p id=\"note\" role=\"status\"></p><div id=\"groups\"></div>"
    "<section><h2>Manage lists</h2><form class=\"row\" id=\"adding\"><input type=\"text\" id=\"address\" maxlength=\"2000\" "
    "spellcheck=\"false\" placeholder=\"https://example.com/list.txt\" aria-label=\"List address\"><button class=\"go\">Add list</button>"
    "</form><button id=\"update\">Update enabled lists</button></section>"
    "<section><h2>Custom filters</h2><label><input type=\"checkbox\" id=\"use\">Use my filters</label>"
    "<textarea id=\"filters\" spellcheck=\"false\" aria-label=\"My filters\"></textarea>"
    "<button class=\"go\" id=\"save\">Save filters</button>"
    "<p>One domain, network rule, exception or element filter per line. To allow network requests on a site, enter "
    "@@||example.org^$document.</p></section>"
    "<p>Enabled lists update automatically. Downloads contact each list\xE2\x80\x99s host, which can see your IP address. "
    "Filtering happens on this PC.</p>"
    "<script>const token=@TOKEN@;let n=0,open=false,typed=false;const $=i=>document.getElementById(i);"
    "const hex=t=>Array.from(new TextEncoder().encode(t),x=>x.toString(16).padStart(2,'0')).join('');"
    "const send=(k,v)=>history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+hex(v));"
    "const make=(t,p,c,x)=>{const e=document.createElement(t);if(c)e.className=c;if(x)e.textContent=x;p.append(e);return e};"
    "function argoLists(s){const at=document.activeElement?.id;$('note').textContent=s.note||(s.busy?'Getting lists\xE2\x80\xA6':'');"
    "const all=$('groups');all.textContent='';for(const g of s.groups){const c=make('section',all);let into=c;"
    "if(g.folded){into=make('details',c);into.open=open;into.addEventListener('toggle',()=>open=into.open);"
    "make('summary',into,'',g.title+' \xC2\xB7 '+g.rows.filter(r=>r.on).length+' of '+g.rows.length+' selected')}else make('h2',c,'',g.title);"
    "for(const r of g.rows){const row=make('div',into,'row'),l=make('label',row),b=make('input',l);b.type='checkbox';b.checked=r.on;"
    "b.id='l:'+r.id;const t=make('div',l,'',r.name);const about=r.detail===r.name?'':r.detail;"
    "if(about||r.waiting)make('span',t,'',about+(r.waiting?(about?' \xC2\xB7 ':'')+(s.busy?'Getting it\xE2\x80\xA6':'Not fetched yet'):''));"
    "b.addEventListener('change',()=>send(b.checked?'on':'off',r.id));"
    "if(g.removable){const x=make('button',row,'remove','Remove');x.id='x:'+r.id;x.setAttribute('aria-label','Remove '+r.name);"
    "x.addEventListener('click',()=>send('remove',r.id))}}}"
    "$('update').disabled=s.busy;$('use').checked=s.useFilters;if(!typed)$('filters').value=s.filters;"
    "if(at&&document.activeElement?.id!==at)$(at)?.focus()}"
    "$('adding').addEventListener('submit',e=>{e.preventDefault();const a=$('address').value.trim();if(a){$('address').value='';send('add',a)}});"
    "$('update').addEventListener('click',()=>send('update',''));$('use').addEventListener('change',()=>send('useFilters',$('use').checked?'1':'0'));"
    "$('filters').addEventListener('input',()=>typed=true);"
    "$('save').addEventListener('click',()=>{typed=false;send('filters',$('filters').value)});"
    "argoLists(JSON.parse(@STATE@));document.querySelector('input').focus()</script></body></html>";

}  // namespace

std::string BlockListsPageUrl(std::string_view state, std::string_view token) {
  std::string html(kBlockListsPage);
  html.replace(html.find("@TOKEN@"), 7, JsonString(token));
  html.replace(html.rfind("@STATE@"), 7, JsonString(state));
  return std::string(kBlockListsPrefix) + PercentEncode(html);
}

bool IsBlockListsPage(std::string_view url) { return url.substr(0, kBlockListsPrefix.size()) == kBlockListsPrefix; }

namespace {

constexpr std::string_view kWelcomePrefix = "data:text/html;charset=utf-8,%3C!--argo-welcome--%3E";

// The welcome: one step on screen at a time, each a heading, a line and what to choose, with the way on at the foot. The
// first and last are Argo's navy-to-Aegean glow. Browsers' names come from the folders found, so they go in as text.
constexpr std::string_view kWelcomePage =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Welcome to Argo</title>"
    "<style>"
    "html,body{height:100%}html{background:#F7F5F0}"
    "body{margin:0;color:#111827;font:14px/1.45 'Segoe UI',system-ui,sans-serif}"
    "main{box-sizing:border-box;height:100%;display:flex;flex-direction:column;padding:44px 56px 32px}"
    "main.glow{background:linear-gradient(160deg,#0F1E3A,#1E3F66 55%,#3C6E9F);color:#fff;border-bottom:3px solid #B8864B}"
    "h1{font:400 34px/1.15 'Instrument Serif',Georgia,serif;margin:0 0 8px;outline:none}.glow h1{font-size:54px;margin-top:88px}"
    "p{margin:0;color:#4B5563;max-width:460px}.glow p{color:rgba(255,255,255,.8);font-size:16px}"
    "#body{flex:1;min-height:0;overflow:auto;margin:20px -4px 0;padding:4px}"
    ".card{display:flex;gap:12px;align-items:center;background:#fff;border:1px solid #E5E0D5;border-radius:10px;padding:12px 16px;"
    "margin-bottom:8px}.card div{flex:1;min-width:0;overflow-wrap:anywhere}.card span{display:block;color:#4B5563;font-size:12px}"
    "label.card{cursor:pointer}input[type=checkbox],input[type=radio]{accent-color:#1F4E79;margin:0;flex:none}"
    ".grid{display:grid;grid-template-columns:repeat(4,1fr);gap:8px}"
    ".site{background:#fff;border:1px solid #E5E0D5;border-radius:10px;padding:18px 8px;color:#111827}"
    ".site[aria-pressed=true]{border-color:#1F4E79;box-shadow:inset 0 0 0 1px #1F4E79}"
    ".colors{display:flex;gap:16px;margin-bottom:12px}"
    ".colors button{width:36px;height:36px;border-radius:50%;border:1px solid rgba(17,24,39,.15);padding:0}"
    ".colors button[aria-pressed=true]{box-shadow:0 0 0 2px #F7F5F0,0 0 0 4px #1F4E79}"
    ".sides{display:flex;gap:16px;margin-top:20px}.sides label{display:flex;gap:6px;align-items:center}"
    ".tip{display:flex;gap:16px;align-items:center;margin-bottom:12px}kbd{font:600 12px 'Segoe UI',sans-serif;min-width:104px;"
    "text-align:center;border:1px solid rgba(255,255,255,.35);border-radius:6px;padding:4px 8px;box-sizing:border-box}"
    "#note:empty{display:none}#note{margin-top:12px;color:#1F4E79}"
    "footer{display:flex;gap:8px;margin-top:16px}footer i{flex:1}footer .quiet:first-child{margin-left:-18px}"
    "button{font:inherit;border:0;border-radius:6px;padding:8px 18px;cursor:pointer;background:#ECE8DF;color:#111827}"
    "button.go{background:#1F4E79;color:#fff}button.quiet{background:none;color:#4B5563}"
    ".glow button.go{background:#fff;color:#0F1E3A}.glow button.quiet{color:rgba(255,255,255,.8)}"
    "button:disabled{opacity:.5;cursor:default}"
    ":focus-visible{outline:2px solid #1F4E79;outline-offset:2px}.glow :focus-visible{outline-color:#fff}"
    "</style></head><body><main id=\"main\"><h1 id=\"title\" tabindex=\"-1\"></h1><p id=\"about\"></p><div id=\"body\"></div>"
    "<p id=\"note\" role=\"status\"></p><footer id=\"foot\"></footer></main>"
    "<script>const token=@TOKEN@,s=JSON.parse(@STATE@);let n=0,at=0,color='',busy=false,sent='';const picked=new Set();"
    "const $=i=>document.getElementById(i);"
    "const hex=t=>Array.from(new TextEncoder().encode(t),x=>x.toString(16).padStart(2,'0')).join('');"
    "const send=(k,v)=>history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+hex(String(v)));"
    "const make=(t,p,c,x)=>{const e=document.createElement(t);if(c)e.className=c;if(x)e.textContent=x;p.append(e);return e};"
    "const button=(p,x,c,f)=>{const b=make('button',p,c,x);b.addEventListener('click',f);return b};"
    "const go=d=>{at+=d;$('note').textContent='';show()};"
    "const steps=[{glow:1,title:'Welcome to Argo',about:'A calm, private browser. It takes a minute to set up, and you can change everything later.',"
    "next:'Get started',other:['Skip',()=>send('done','skipped')]},"
    "...s.offersDefault?[{title:'Open links in Argo',about:'Windows lets only you choose your browser. Pick Argo on the page it opens, then come back.',"
    "body(p){button(p,'Choose in Windows Settings','',()=>send('default',''))}}]:[],"
    "{title:'Your privacy',about:'Your spaces, tabs and archive stay on this PC. Argo sends no usage reports.',body(p){for(const o of s.privacy){"
    "const l=make('label',p,'card'),b=make('input',l),t=make('div',l,'',o.name);b.type='checkbox';b.checked=o.on;make('span',t,'',o.detail);"
    "b.addEventListener('change',()=>{o.on=b.checked;send(o.key,b.checked?1:0)})}}},"
    "...s.browsers.length?[{title:'Bring your tabs',about:'Bookmarks become pinned tabs, and open tabs go in Today. The other browser stays as it is.',"
    "body(p){s.browsers.forEach((o,i)=>{const c=make('div',p,'card'),t=make('div',c,'',o.name);make('span',t,'',o.detail);"
    "const b=button(c,o.done?'Imported':'Import','',()=>{busy=true;sent=i;show();$('note').textContent='Importing from '+o.name+'\xE2\x80\xA6';send('import',i)});"
    "b.setAttribute('aria-label',(o.done?'Imported from ':'Import from ')+o.name);b.disabled=busy||o.done})}}]:[],"
    "{title:'Keep favorites close',about:'Pick the sites you use most. They stay at the top of the sidebar.',body(p){const g=make('div',p,'grid');"
    "s.sites.forEach((o,i)=>{const b=button(g,o,'site',()=>{picked.has(i)?picked.delete(i):picked.add(i);b.setAttribute('aria-pressed',picked.has(i))});"
    "b.setAttribute('aria-pressed',picked.has(i))})},leave(){if(picked.size)send('sites',[...picked].join(','))}},"
    "{title:'Make it yours',about:'Pick a color for this space, and where the sidebar goes.',body(p){s.colors.forEach((g,i)=>{const r=make('div',p,'colors');"
    "g.forEach((c,j)=>{const v=i+'x'+j,b=button(r,'','',()=>{color=v;send('color',v);for(const e of p.querySelectorAll('.colors button'))"
    "e.setAttribute('aria-pressed',e===b)});b.style.background=c;b.setAttribute('aria-label','Color '+(i*g.length+j+1));b.setAttribute('aria-pressed',color===v)})});"
    "const w=make('div',p,'sides');for(const[x,v]of[['Sidebar on the left',false],['On the right',true]]){const l=make('label',w),b=make('input',l);"
    "b.type='radio';b.name='side';b.checked=s.right===v;l.append(x);b.addEventListener('change',()=>{s.right=v;send('sidebarOnRight',v?1:0)})}}},"
    "{glow:1,title:'All set',about:'Three keys worth knowing.',next:'Start browsing',body(p){for(const[k,x]of[['Ctrl + K','Find a tab, a page or a command'],"
    "['Alt + Shift + =','Put two pages side by side'],['Ctrl + ,','Open Settings']]){const t=make('div',p,'tip');make('kbd',t,'',k);make('div',t,'',x)}}}];"
    "function show(){const o=steps[at],last=at===steps.length-1;$('main').className=o.glow?'glow':'';$('title').textContent=o.title;"
    "$('about').textContent=o.about;const p=$('body'),f=$('foot');p.textContent='';f.textContent='';if(o.body)o.body(p);"
    "if(at&&!last)button(f,'Back','quiet',()=>go(-1)).disabled=busy;make('i',f);if(o.other)button(f,o.other[0],'quiet',o.other[1]);"
    "const b=button(f,o.next||'Continue','go',()=>{if(o.leave)o.leave();last?send('done','finished'):go(1)});b.disabled=busy;b.focus()}"
    "function argoWelcome(r){busy=false;if(r.imported)s.browsers[sent].done=true;if(r.sites){s.sites=r.sites;picked.clear();for(const i of r.visited)picked.add(i)}show();$('note').textContent=r.note}"
    "show()</script></body></html>";

}  // namespace

std::string WelcomePageUrl(std::string_view state, std::string_view token) {
  std::string html(kWelcomePage);
  html.replace(html.find("@TOKEN@"), 7, JsonString(token));
  html.replace(html.find("@STATE@"), 7, JsonString(state));
  return std::string(kWelcomePrefix) + PercentEncode(html);
}

bool IsWelcomePage(std::string_view url) { return url.substr(0, kWelcomePrefix.size()) == kWelcomePrefix; }

namespace {

constexpr std::string_view kFolderPreviewPrefix = "data:text/html;charset=utf-8,%3C!--argo-folder--%3E";

// A folder's preview: a field that has the keys and, under it, the folder's tabs. Up and Down pick one, Enter goes to it.
constexpr std::string_view kFolderPreviewPage =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Folder preview</title>"
    "<style>"
    ":root{--ground:#fff;--ink:#111827;--soft:#4B5563;--line:#E5E0D5;--lit:#ECE8DF}"
    ":root.dark{color-scheme:dark;--ground:#1C2541;--ink:#F3F4F6;--soft:#B6BECB;--line:rgba(255,255,255,.14);--lit:rgba(255,255,255,.1)}"
    "*{box-sizing:border-box}html,body{height:100%}"
    "body{margin:0;display:flex;flex-direction:column;overflow:hidden;background:var(--ground);color:var(--ink);"
    "font:13px/1.3 'Segoe UI',system-ui,sans-serif;border:1px solid var(--line)}"
    "#q{flex:none;height:48px;padding:0 12px;border:0;border-bottom:1px solid var(--line);background:none;color:inherit;font:inherit;"
    "outline:0}#q::placeholder{color:var(--soft);opacity:1}#q::-webkit-search-cancel-button{display:none}"
    "#list{flex:1;overflow-y:auto;padding:4px 4px 0;scrollbar-width:thin}"
    ".tab{display:flex;align-items:center;gap:10px;height:44px;margin-bottom:1px;padding:0 10px;border-radius:6px;cursor:default}"
    ".tab:hover,.tab[aria-selected=true]{background:var(--lit)}"
    ".tab img,.tab i{flex:none;width:16px;height:16px}.tab i{border:1px solid var(--soft);border-radius:50%;opacity:.6}"
    ".words{min-width:0}.words div{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.age{color:var(--soft);font-size:11px}"
    "#none{color:var(--soft);text-align:center;margin:24px;flex:1}"
    "#new{flex:none;height:40px;border:0;border-top:1px solid var(--line);background:none;color:inherit;font:inherit;text-align:left;"
    "padding:0 14px}#new:hover{background:var(--lit)}[hidden]{display:none!important}"
    "</style></head><body>"
    "<input id=\"q\" type=\"search\" spellcheck=\"false\" autocomplete=\"off\" role=\"combobox\" aria-expanded=\"true\" "
    "aria-controls=\"list\"><div id=\"list\" role=\"listbox\" aria-label=\"Tabs\"></div>"
    "<p id=\"none\" role=\"status\" hidden>No tabs match that search</p>"
    "<button id=\"new\" hidden></button>"
    "<script>const token=@TOKEN@;let n=0,s={tabs:[]},shown=[],at=0;const $=i=>document.getElementById(i);"
    "const send=(k,v)=>history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+v);"
    "function light(){[...$('list').children].forEach((e,i)=>e.setAttribute('aria-selected',!s.newURL&&i===at));"
    "const e=$('list').children[at];if(e){e.scrollIntoView({block:'nearest'});$('q').setAttribute('aria-activedescendant',e.id)}"
    "else $('q').removeAttribute('aria-activedescendant')}"
    "function draw(){const w=$('q').value.toLowerCase().split(' ').filter(Boolean),l=$('list');"
    "shown=s.tabs.filter(t=>{const h=(t.title+' '+t.url).toLowerCase();return w.every(x=>h.includes(x))});l.textContent='';"
    "for(const t of shown){const e=document.createElement('div');e.className='tab';e.id='tab'+t.id;e.setAttribute('role','option');"
    "const p=document.createElement(t.icon?'img':'i');if(t.icon){p.src=t.icon;p.alt=''}"
    "const d=document.createElement('div');d.className='words';const a=document.createElement('div'),b=document.createElement('div');"
    "a.textContent=t.title;b.textContent=t.age;b.className='age';d.append(a,b);e.append(p,d);e.title=t.title;"
    "e.addEventListener('click',()=>send('pick',t.id));"
    "if(!s.newURL)e.addEventListener('contextmenu',v=>send('menu',t.id+'x'+Math.round(v.clientX)+'x'+Math.round(v.clientY)));l.append(e)}"
    "$('none').hidden=shown.length>0;l.hidden=!shown.length;at=Math.max(0,Math.min(at,shown.length-1));light()}"
    "function argoFolder(x){const id=shown[at]?.id;s=x;document.documentElement.classList.toggle('dark',s.dark);"
    "const card=!!s.newURL;$('q').hidden=card;$('new').hidden=!card;if(card){$('new').textContent='+  '+s.newLabel;"
    "$('none').textContent=s.empty;$('list').setAttribute('aria-label',s.title)}"
    "const name='Search '+s.title+'\xE2\x80\xA6';$('q').placeholder=name;$('q').setAttribute('aria-label',name);draw();"
    "const i=shown.findIndex(t=>t.id===id);if(i>=0){at=i;light()}}"
    "addEventListener('contextmenu',e=>e.preventDefault());$('new').addEventListener('click',()=>send('pick',0));"
    "$('q').addEventListener('input',()=>{at=0;send('held',1);draw()});"
    "addEventListener('keydown',e=>{const d=e.key==='ArrowDown'?1:e.key==='ArrowUp'?-1:0;"
    "if(d&&shown.length){e.preventDefault();send('held',1);at=Math.max(0,Math.min(at+d,shown.length-1));light()}"
    "else if(e.key==='Enter'&&shown[at]){e.preventDefault();send('pick',shown[at].id)}"
    "else if(e.key==='Escape'){e.preventDefault();send('close',1)}});"
    "argoFolder(JSON.parse(@STATE@));if(!s.newURL)$('q').focus();</script></body></html>";

}  // namespace

std::string FolderPreviewPageUrl(std::string_view state, std::string_view token) {
  std::string html(kFolderPreviewPage);
  // The state last: a tab's title could hold the other's mark.
  html.replace(html.find("@TOKEN@"), 7, JsonString(token));
  html.replace(html.rfind("@STATE@"), 7, JsonString(state));
  return std::string(kFolderPreviewPrefix) + PercentEncode(html);
}

bool IsFolderPreviewPage(std::string_view url) { return url.substr(0, kFolderPreviewPrefix.size()) == kFolderPreviewPrefix; }

namespace {

constexpr std::string_view kAppMenuPrefix = "data:text/html;charset=utf-8,%3C!--argo-menu--%3E";

// Argo's menu. A submenu opens in its place, under a row that goes back. The row under the pointer has the focus, as in
// Windows' own menus, so the arrows go on from it.
constexpr std::string_view kAppMenuPage =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Menu</title>"
    "<style>"
    ":root{--ground:#fff;--ink:#111827;--soft:#4B5563;--line:#E5E0D5;--lit:#ECE8DF}"
    ":root.dark{color-scheme:dark;--ground:#1C2541;--ink:#F3F4F6;--soft:#B6BECB;--line:rgba(255,255,255,.14);--lit:rgba(255,255,255,.1)}"
    "*{box-sizing:border-box}html,body{height:100%}"
    "body{margin:0;overflow:hidden;background:var(--ground);color:var(--ink);font:13px/1.3 'Segoe UI',system-ui,sans-serif;"
    "border:1px solid var(--line);user-select:none;cursor:default}"
    "#menu{height:100%;overflow-y:auto;padding:6px;scrollbar-width:thin;outline:0}"
    ".row{display:flex;align-items:center;gap:12px;width:100%;height:30px;padding:0 10px;border-radius:6px;outline:0}"
    ".row:focus,.zoom b:hover{background:var(--lit)}.row[aria-disabled=true]{opacity:.45}"
    ".row i,.zoom b{font:normal 15px/1 'Segoe Fluent Icons','Segoe MDL2 Assets',sans-serif}"
    ".row i,.row img,.row s{flex:none;width:16px;height:16px;text-align:center}.row s{border:1px solid var(--soft);border-radius:50%;"
    "opacity:.6}.row .t{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}"
    ".row .k{flex:none;color:var(--soft);font-size:12px}.row .k.to{font:10px/1 'Segoe Fluent Icons','Segoe MDL2 Assets',sans-serif}"
    ".line{height:1px;margin:4px 10px;background:var(--line)}"
    ".head{height:30px;padding:9px 10px 0;color:var(--soft);font-size:12px}.back{font-weight:600}"
    ".zoom{padding-right:0}.zoom:focus b:hover{background:var(--line)}.zoom b{display:grid;place-items:center;width:32px;height:28px;border-radius:6px;"
    "font-size:12px}.zoom .now{width:52px;margin:0 -12px;font:13px 'Segoe UI',system-ui,sans-serif}.zoom .full{margin-left:0}"
    ".zoom[aria-disabled=true]{opacity:1}.zoom .off{opacity:.45;pointer-events:none}"
    "</style></head><body><div id=\"menu\" role=\"menu\" aria-label=\"Argo menu\" tabindex=\"-1\"></div>"
    "<script>const token=@TOKEN@;let n=0,sub=-1;const s=JSON.parse(@STATE@),m=document.getElementById('menu');"
    "const send=(k,v)=>history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+v);"
    "document.documentElement.classList.toggle('dark',s.dark);"
    "const el=(t,c,x)=>{const e=document.createElement(t);if(c)e.className=c;if(x)e.textContent=x;return e};"
    "const rows=()=>[...m.querySelectorAll('.row')].filter(e=>e.getAttribute('aria-disabled')!=='true'||e.classList.contains('zoom'));"
    "function go(i){const l=rows();if(l.length)l[(i+l.length)%l.length].focus()}"
    // A menu that opens under a still pointer is told of a move too: only another place is one.
    "let px,py;const moved=v=>{const y=px!==undefined&&(v.screenX!==px||v.screenY!==py);px=v.screenX;py=v.screenY;return y};"
    "function make(title,glyph,on){const e=el('div','row');e.tabIndex=-1;e.setAttribute('role','menuitem');"
    "if(!on)e.setAttribute('aria-disabled','true');e.append(el('i','',glyph),el('span','t',title));"
    "e.addEventListener('pointermove',v=>{if(moved(v)&&document.activeElement!==e&&on)e.focus({preventScroll:true})});return e}"
    "function zoomRow(r){const e=make(r.title,r.glyph,r.enabled);e.classList.add('zoom');"
    "const b=(k,c,g,name,off)=>{const x=el('b',c,g);x.title=name;x.setAttribute('role','button');x.setAttribute('aria-label',name);"
    "if(off)x.classList.add('off');x.addEventListener('click',()=>send('zoom',k));e.append(x);return x};"
    "const off=!r.enabled;b('out','','\xEE\x9C\xB8','Zoom out',off);const now=b('reset','now',s.zoom,'Actual size',off);now.id='now';"
    "b('in','','\xEE\x9C\x90','Zoom in',off);b('full','full',s.fullScreen?'\xEE\x9C\xBF':'\xEE\x9D\x80',"
    "s.fullScreen?'Exit full screen':'Full screen');e.setAttribute('aria-label','Zoom '+s.zoom);return e}"
    "function draw(at,keys){if(at!==sub)send('open',at);sub=at;m.textContent='';m.scrollTop=0;let inside=-1;"
    "if(at>=0){const e=make(s.rows[at].title,'\xEE\x9D\xAB',true);e.classList.add('back');e.setAttribute('aria-label','Back');"
    "e.addEventListener('click',()=>up());m.append(e,el('div','line'))}"
    "s.rows.forEach((r,i)=>{if(r.id==='<'){inside=-1;return}const here=inside===at;if(r.id==='>')inside=i;if(!here)return;"
    "if(r.id==='-'){const l=el('div','line');l.setAttribute('role','separator');m.append(l);return}"
    "if(r.id==='#'){m.append(el('div','head',r.title));return}"
    "if(r.id==='zoom'){m.append(zoomRow(r));return}"
    "const e=make(r.title,r.glyph,r.enabled);e.dataset.at=i;"
    "if(r.id.startsWith('show:')){const p=el(r.icon?'img':'s');if(r.icon){p.src=r.icon;p.alt=''}e.firstChild.replaceWith(p);e.title=r.title}"
    "if(r.id==='>'){e.append(el('span','k to','\xEE\x9D\xAC'));e.setAttribute('aria-haspopup','menu')}"
    "else if(r.keys)e.append(el('span','k',r.keys));"
    "if(r.enabled)e.addEventListener('click',()=>r.id==='>'?draw(i,true):send('run',i));m.append(e)});"
    "if(keys)go(at>=0&&rows().length>1?1:0);else m.focus()}"
    "function up(){const from=sub;draw(-1);const e=m.querySelector('[data-at=\"'+from+'\"]');if(e)e.focus()}"
    "function argoZoom(z){s.zoom=z;const e=document.getElementById('now');if(e){e.textContent=z;e.parentNode.setAttribute('aria-label','Zoom '+z)}}"
    "addEventListener('contextmenu',e=>e.preventDefault());"
    "let typed='',when=0;addEventListener('keydown',e=>{const l=rows(),a=document.activeElement,i=l.indexOf(a),k=e.key;"
    "const z=a.classList.contains('zoom'),on=a.getAttribute('aria-disabled')!=='true';"
    "if(k==='ArrowDown')go(i+1);else if(k==='ArrowUp')go(i<0?-1:i-1);else if(k==='Home')go(0);else if(k==='End')go(-1);"
    "else if(k==='Tab')go(e.shiftKey?(i<0?-1:i-1):i+1);"
    "else if(z&&on&&(k==='ArrowRight'||k==='+'||k==='='))send('zoom','in');else if(z&&on&&(k==='ArrowLeft'||k==='-'))send('zoom','out');"
    "else if(z&&(k==='Enter'||k===' ')){if(on)send('zoom','reset')}"
    "else if((k==='Enter'||k===' ')&&i>=0)a.click();"
    "else if(k==='ArrowRight'){if(i>=0&&a.getAttribute('aria-haspopup'))a.click()}"
    "else if(k==='ArrowLeft'){if(sub>=0)up()}"
    "else if(k==='Escape'){if(sub>=0)up();else send('close',1)}"
    "else if(k.length===1&&!e.ctrlKey&&!e.altKey&&!e.metaKey){const t=Date.now();typed=(t-when<800?typed:'')+k.toLowerCase();when=t;"
    "const from=typed.length>1?Math.max(i,0):i+1,f=[...l.slice(from),...l.slice(0,from)].find(x=>"
    "x.querySelector('.t').textContent.toLowerCase().startsWith(typed));if(f)f.focus()}"
    "else return;e.preventDefault()});"
    "draw(-1);</script></body></html>";

}  // namespace

std::string AppMenuPageUrl(std::string_view state, std::string_view token) {
  std::string html(kAppMenuPage);
  // The state last: a tab's title could hold the other's mark.
  html.replace(html.find("@TOKEN@"), 7, JsonString(token));
  html.replace(html.rfind("@STATE@"), 7, JsonString(state));
  return std::string(kAppMenuPrefix) + PercentEncode(html);
}

bool IsAppMenuPage(std::string_view url) { return url.substr(0, kAppMenuPrefix.size()) == kAppMenuPrefix; }

namespace {

constexpr std::string_view kAgentsPrefix = "data:text/html;charset=utf-8,%3C!--argo-agents--%3E";

// Agents in Argo: the switch, the agents found on this PC, the ones that asked, and what they may do.
constexpr std::string_view kAgentsPage =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Agents in Argo</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0;padding:20px 20px 28px;color:#111827;font:13px/1.4 'Segoe UI',system-ui,sans-serif}"
    "h1{font:400 26px 'Instrument Serif',Georgia,serif;margin:0}"
    "h2{font-size:12px;font-weight:600;color:#4B5563;margin:0 0 6px}"
    ".help{color:#4B5563;margin:4px 0 16px}p{margin:4px 0 0;color:#4B5563}"
    "section{background:#fff;border:1px solid #E5E0D5;border-radius:10px;padding:12px 14px;margin-bottom:12px}"
    "label{display:flex;align-items:center;gap:8px;padding:3px 0}"
    "input[type=checkbox]{accent-color:#1F4E79;margin:0;flex:none}"
    ".row{display:flex;gap:8px;align-items:center;padding:5px 0}.row div{flex:1;min-width:0;overflow-wrap:anywhere}"
    ".row span{display:block;color:#4B5563;font-size:12px}"
    "textarea{box-sizing:border-box;width:100%;height:120px;resize:vertical;font:12px/1.4 Consolas,monospace;color:#111827;"
    "border:1px solid #D6D1C4;border-radius:6px;padding:6px;margin:6px 0}"
    "button{font:inherit;border:0;border-radius:6px;padding:5px 12px;cursor:pointer;background:#ECE8DF;color:#111827}"
    ".go{background:#1F4E79;color:#fff}#said:empty{display:none}#said{margin:0 0 12px}.failed{color:#7A2E2E}"
    "button:focus-visible,input:focus-visible,textarea:focus-visible{outline:2px solid #1F4E79;outline-offset:1px}"
    "</style></head><body>"
    "<h1>Agents in Argo</h1><div class=\"help\">AI agents on this PC, such as Claude Code and Cursor, can work in your "
    "tabs, signed in as you. Argo asks before an agent does the first time.</div>"
    "<section><label><input type=\"checkbox\" id=\"enabled\">Let agents on this PC use Argo</label>"
    "<p id=\"status\" role=\"status\"></p></section>"
    "<p id=\"said\" role=\"status\"></p>"
    "<section id=\"apps\"></section><section id=\"agents\"></section>"
    "<section><h2>What agents may do</h2>"
    "<label><input type=\"checkbox\" id=\"scripts\">Let agents run JavaScript in pages</label>"
    "<label><input type=\"checkbox\" id=\"history\">Let agents read your history</label></section>"
    "<section><h2>Another agent</h2><p>Paste this into its MCP settings.</p>"
    "<textarea id=\"configuration\" readonly spellcheck=\"false\" aria-label=\"Configuration\"></textarea>"
    "<button id=\"copy\">Copy</button></section>"
    "<script>const token=@TOKEN@;let n=0;const $=i=>document.getElementById(i);"
    "const hex=t=>Array.from(new TextEncoder().encode(t),x=>x.toString(16).padStart(2,'0')).join('');"
    "const send=(k,v)=>history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+hex(v));"
    "const make=(t,p,c,x)=>{const e=document.createElement(t);if(c)e.className=c;if(x)e.textContent=x;p.append(e);return e};"
    "function list(e,title,rows,none){const at=e.contains(document.activeElement)?document.activeElement.id:'';"
    "e.textContent='';make('h2',e,'',title);if(!rows.length)make('p',e,'',none);"
    "for(const[id,name,about,buttons]of rows){const r=make('div',e,'row'),t=make('div',r,'',name);if(about)make('span',t,'',about);"
    "for(const[label,key,go]of buttons){const b=make('button',r,go?'go':'',label);b.id=key+':'+id;"
    "b.setAttribute('aria-label',label+' '+name);b.addEventListener('click',()=>send(key,id))}}"
    "if(at)($(at)||e.querySelector('button'))?.focus()}"
    "function argoAgents(s){for(const k of['enabled','scripts','history'])$(k).checked=s[k];$('status').textContent=s.status;"
    "$('said').textContent=s.said;$('said').className=s.failed?'failed':'';"
    "if($('configuration').value!==s.configuration)$('configuration').value=s.configuration;"
    "list($('apps'),'Add Argo to an agent',s.apps.map(a=>[a.id,a.name,a.state==='unreadable'?'Can\xE2\x80\x99" "t edit its settings':a.detail,"
    "a.state==='added'?[['Remove','remove']]:a.state==='outdated'?[['Update','add',1],['Remove','remove']]:"
    "a.state==='absent'?[['Add','add',1]]:[]]),'Argo found none on this PC.');"
    "list($('agents'),'Agents that asked',s.agents.map(a=>[a.id,a.name,a.allowed?'Allowed':'Not allowed',[['Forget','forget']]]),"
    "'None yet.')}"
    "for(const k of['enabled','scripts','history'])$(k).addEventListener('change',e=>send(k,e.target.checked?'1':'0'));"
    "$('copy').addEventListener('click',()=>{$('configuration').select();document.execCommand('copy');"
    "$('copy').textContent='Copied';setTimeout(()=>$('copy').textContent='Copy',2000)});"
    "argoAgents(JSON.parse(@STATE@));$('enabled').focus()</script></body></html>";

}  // namespace

std::string AgentsPageUrl(std::string_view state, std::string_view token) {
  std::string html(kAgentsPage);
  html.replace(html.find("@TOKEN@"), 7, JsonString(token));
  html.replace(html.rfind("@STATE@"), 7, JsonString(state));
  return std::string(kAgentsPrefix) + PercentEncode(html);
}

bool IsAgentsPage(std::string_view url) { return url.substr(0, kAgentsPrefix.size()) == kAgentsPrefix; }

std::string TextFromHex(std::string_view hex) {
  auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
  std::string text;
  if (hex.size() % 2) return text;
  for (size_t i = 0; i < hex.size(); i += 2) {
    const int high = digit(hex[i]), low = digit(hex[i + 1]);
    if (high < 0 || low < 0) return {};
    text += static_cast<char>(high * 16 + low);
  }
  return text;
}

namespace {

constexpr std::string_view kLiveFolderPrefix = "data:text/html;charset=utf-8,%3C!--argo-live-folder--%3E";

constexpr std::string_view kLiveFolderStart =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Live folder</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0;padding:20px 20px 28px;color:#111827;font:13px/1.4 'Segoe UI',system-ui,sans-serif}"
    "h1{font:400 26px 'Instrument Serif',Georgia,serif;margin:0}"
    "h2{font-size:12px;font-weight:600;color:#4B5563;margin:0 0 6px}"
    ".help{color:#4B5563;margin:4px 0 16px}p{margin:0 0 8px;color:#4B5563}"
    "section{background:#fff;border:1px solid #E5E0D5;border-radius:10px;padding:12px 14px;margin-bottom:12px}"
    "section:empty{display:none}"
    "label{display:flex;align-items:center;gap:8px;padding:3px 0;overflow-wrap:anywhere}"
    "input[type=checkbox]{accent-color:#1F4E79;margin:0;flex:none}"
    ".row{display:flex;gap:8px;align-items:center}"
    "input[type=text]{flex:1;min-width:0;font:inherit;color:#111827;border:1px solid #D6D1C4;border-radius:6px;padding:5px 6px}"
    "button{font:inherit;border:0;border-radius:6px;padding:6px 12px;cursor:pointer;background:#ECE8DF;color:#111827}"
    ".go{background:#1F4E79;color:#fff}.remove{background:none;color:#7A2E2E;padding:6px 0}"
    ".error{color:#7A2E2E;margin:0 0 12px}.error:empty{display:none}"
    "button:focus-visible,input:focus-visible{outline:2px solid #1F4E79;outline-offset:1px}"
    "</style></head><body>";

// Sends a change to the shell; text goes as hex.
constexpr std::string_view kLiveFolderSend =
    "<script>const token=@TOKEN@;let n=0;const $=i=>document.getElementById(i);"
    "const hex=t=>Array.from(new TextEncoder().encode(t),x=>x.toString(16).padStart(2,'0')).join('');"
    "const send=(k,v)=>history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+v);"
    "const make=(t,p,c,x)=>{const e=document.createElement(t);if(c)e.className=c;if(x)e.textContent=x;p.append(e);return e};";

// One folder: when it was last read, what it holds and what stays out of it. argoLive draws it again.
constexpr std::string_view kLiveFolderBody =
    "<h1 id=\"title\"></h1><div class=\"help\" id=\"status\" role=\"status\"></div><section id=\"notes\"></section>"
    "<section id=\"filters\"></section><section id=\"groups\"></section>"
    "<div class=\"row\"><button class=\"go\" id=\"refresh\">Refresh</button></div>"
    "<button class=\"remove\" id=\"delete\">Delete live folder\xE2\x80\xA6</button>";
constexpr std::string_view kLiveFolderScript =
    "function boxes(e,title,about,rows,key){const at=e.contains(document.activeElement)?document.activeElement.id:'';"
    "e.textContent='';if(!rows.length)return;make('h2',e,'',title);if(about)make('p',e,'',about);"
    "for(const[id,name,on]of rows){const l=make('label',e),b=document.createElement('input');b.type='checkbox';"
    "b.checked=on;b.id=key+':'+id;b.addEventListener('change',()=>send(key,hex(id)));l.append(b,name)}if(at)$(at)?.focus()}"
    "function argoLive(s){$('title').textContent=s.title;$('status').textContent=(s.detail?s.detail+' \xC2\xB7 ':'')+"
    "(s.refreshing?'Updating\xE2\x80\xA6':s.status);const o=$('notes');o.textContent='';"
    "if(s.note||s.empty)make('p',o,'',s.note||s.empty);"
    "s.links.forEach(([t],i)=>make('button',o,'',t).addEventListener('click',()=>send('open',i)));"
    "boxes($('filters'),'Show','',s.filters,'filter');"
    "boxes($('groups'),s.groupsTitle,s.groupsAbout,s.groups.map(([g,on])=>[g,g,on]),'group')}"
    "$('refresh').addEventListener('click',()=>send('refresh',1));let sure=false;"
    "$('delete').addEventListener('click',()=>{if(sure)send('delete','');sure=true;"
    "$('delete').textContent='Delete it and its tabs'});argoLive(JSON.parse(@STATE@));</script></body></html>";

// The services, each with its button and, where it has servers of its own, the address.
constexpr std::string_view kNewLiveFolderBody =
    "<h1>New live folder</h1><div class=\"help\">It fills itself, signed in as you are in this space.</div>"
    "<div class=\"error\" id=\"error\" role=\"alert\"></div><div id=\"list\"></div>";
constexpr std::string_view kNewLiveFolderScript =
    "function argoLiveError(t){$('error').textContent=t}"
    "for(const s of JSON.parse(@STATE@)){const c=make('section',$('list'));make('h2',c,'',s.name);make('p',c,'',s.about);"
    "const r=make('div',c,'row');let a=null;if(s.address){a=make('input',r);a.type='text';a.spellcheck=false;"
    "a.placeholder=s.name==='GitLab'?'https://gitlab.com':'Its address';a.setAttribute('aria-label',s.name+' address')}"
    "const b=make('button',r,'go','Add'),add=()=>{argoLiveError('');send('add',hex(s.id)+'x'+hex(a?a.value:''))};"
    "b.setAttribute('aria-label','Add '+s.name);b.addEventListener('click',add);"
    "a?.addEventListener('keydown',e=>{if(e.key==='Enter')add()})}"
    "document.querySelector('#list input,#list button')?.focus();</script></body></html>";

std::string LivePage(std::string_view body, std::string_view script, std::string_view state, std::string_view token) {
  std::string head(kLiveFolderSend);
  head.replace(head.find("@TOKEN@"), 7, JsonString(token));
  std::string tail(script);
  tail.replace(tail.find("@STATE@"), 7, JsonString(state));
  return std::string(kLiveFolderPrefix) + PercentEncode(std::string(kLiveFolderStart) + std::string(body) + head + tail);
}

}  // namespace

std::string LiveFolderPageUrl(std::string_view state, std::string_view token) {
  return LivePage(kLiveFolderBody, kLiveFolderScript, state, token);
}

std::string NewLiveFolderPageUrl(std::string_view services, std::string_view token) {
  return LivePage(kNewLiveFolderBody, kNewLiveFolderScript, services, token);
}

bool IsLiveFolderPage(std::string_view url) { return url.substr(0, kLiveFolderPrefix.size()) == kLiveFolderPrefix; }

namespace {

constexpr std::string_view kAskPrefix = "data:text/html;charset=utf-8,%3C!--argo-ask--%3E";

// The Ask page: a question field with Find passages, Summarize, then the answer's passages, each of which finds itself
// on the page when pressed. What it asks goes back to Argo as the page's own fragment, text as hex.
constexpr std::string_view kAskStart =
    "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>Ask About This Page</title>"
    "<style>"
    "html{background:#F7F5F0}"
    "body{margin:0;padding:20px 20px 28px;color:#111827;font:13px/1.45 'Segoe UI',system-ui,sans-serif}"
    "h1{font:400 26px 'Instrument Serif',Georgia,serif;margin:0 0 12px}"
    "form{display:flex;gap:8px}"
    "#q{flex:1;min-width:0;font:inherit;color:#111827;border:1px solid #D6D1C4;border-radius:6px;background:#fff;"
    "padding:6px 8px}"
    "button{font:inherit;border:0;border-radius:6px;padding:6px 12px;cursor:pointer}"
    ".go{background:#1F4E79;color:#fff}"
    ".quiet{background:#ECE8DF;color:#111827}.quiet:hover{background:#E0DACD}"
    "button:focus-visible,#q:focus-visible{outline:2px solid #1F4E79;outline-offset:2px}"
    ".row{margin-top:8px}"
    "#answer{margin-top:16px}"
    "h2{font-size:12px;font-weight:600;color:#4B5563;margin:0 0 8px}"
    ".passage{display:block;width:100%;text-align:left;background:#fff;border:1px solid #E5E0D5;border-radius:10px;"
    "padding:10px 12px;margin-bottom:8px;color:#111827;line-height:1.5}"
    ".passage:hover{border-color:#1F4E79}"
    ".quiet-text{color:#4B5563}"
    ".said{white-space:pre-wrap;margin:0 0 12px;line-height:1.5}"
    "footer{margin-top:16px;color:#4B5563;font-size:12px}"
    "</style></head><body>"
    "<h1>Ask About This Page</h1>"
    "<form id=\"form\"><input id=\"q\" placeholder=\"Ask a question\u2026\" aria-label=\"Question\" maxlength=\"500\">"
    "<button class=\"go\" type=\"submit\">@ASK@</button></form>"
    "<div class=\"row\"><button class=\"quiet\" id=\"summary\" type=\"button\">Summarize This Page</button></div>"
    "<div id=\"answer\" aria-live=\"polite\"></div>"
    "<footer>@FOOTER@</footer>"
    "<script>const token=";

constexpr std::string_view kAskEnd =
    ";let n=0;const $=i=>document.getElementById(i);"
    "function send(k,v){history.replaceState(null,'','#argo:'+token+':'+(++n)+':'+k+'='+v)}"
    "function hex(t){return Array.from(new TextEncoder().encode(t),x=>x.toString(16).padStart(2,'0')).join('')}"
    "function reading(){const a=$('answer');a.textContent='';const p=document.createElement('p');"
    "p.className='quiet-text';p.textContent='Reading the page\u2026';a.append(p)}"
    "$('form').addEventListener('submit',e=>{e.preventDefault();const q=$('q').value.trim();if(!q)return;"
    "reading();send('ask',hex(q))});"
    "$('summary').addEventListener('click',()=>{reading();send('summary',1)});"
    "function start(t){if(t.length<=100)return t;const c=t.slice(0,100);const s=c.lastIndexOf(' ');"
    "return s>40?c.slice(0,s):c}"
    "window.argoAsk=r=>{const a=$('answer');a.textContent='';"
    "if(r.state!=='ok'){const p=document.createElement('p');p.className='quiet-text';p.textContent=r.text;a.append(p);"
    "return}"
    "const h=document.createElement('h2');h.textContent=r.heading;a.append(h);"
    // The model's answer: its text with the key answer in bold, then only the quotes found on the page.
    "if(r.model){const p=document.createElement('p');p.className='said';const k=r.keyAnswer||'';"
    "const i=k?r.answer.indexOf(k):-1;if(i<0)p.textContent=r.answer;else{const b=document.createElement('strong');"
    "b.textContent=k;p.append(r.answer.slice(0,i),b,r.answer.slice(i+k.length))}a.append(p);"
    "for(const q of r.quotes){const b=document.createElement('button');b.className='passage';b.type='button';"
    "b.textContent='\u201c'+q.text+'\u201d';b.title='Find on the page';"
    "b.addEventListener('click',()=>send('find',hex(q.find||start(q.text))));a.append(b)}"
    "if(r.fraction){const f=document.createElement('p');f.className='quiet-text';f.textContent=r.fraction;a.append(f)}"
    "return}"
    "if(!r.passages.length){const p=document.createElement('p');p.className='quiet-text';p.textContent=r.empty;"
    "a.append(p);return}"
    "for(const t of r.passages){const b=document.createElement('button');b.className='passage';b.type='button';"
    "b.textContent=t;b.title='Find on the page';b.addEventListener('click',()=>send('find',hex(start(t))));a.append(b)}};"
    "if(first==='summary'){reading();send('summary',1)}else $('q').focus();"
    "</script></body></html>";

}  // namespace

std::optional<std::string> FromHex(std::string_view hex) {
  if (hex.size() % 2 != 0) return std::nullopt;
  std::string text;
  text.reserve(hex.size() / 2);
  auto digit = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  for (size_t i = 0; i < hex.size(); i += 2) {
    const int high = digit(hex[i]);
    const int low = digit(hex[i + 1]);
    if (high < 0 || low < 0) return std::nullopt;
    text += static_cast<char>(high * 16 + low);
  }
  return text;
}

std::string AskPageUrl(std::string_view token, bool summary, bool model) {
  std::string html(kAskStart);
  auto put = [&html](std::string_view mark, std::string_view text) { html.replace(html.find(mark), mark.size(), text); };
  put("@ASK@", model ? "Ask" : "Find passages");
  put("@FOOTER@", model ? "Answers come from Windows\u2019 own model on this PC. Nothing is sent anywhere."
                        : "Passages come from the page itself. Argo reads it on this PC and sends nothing anywhere.");
  html += JsonString(token);
  html += ";const first=" + JsonString(summary ? "summary" : "ask");
  html += kAskEnd;
  return std::string(kAskPrefix) + PercentEncode(html);
}

bool IsAskPage(std::string_view url) { return url.substr(0, kAskPrefix.size()) == kAskPrefix; }

std::optional<std::pair<std::string, std::string>> AskPageRequest(std::string_view url, std::string_view token) {
  if (!IsAskPage(url)) return std::nullopt;
  auto change = FragmentChange(url, token);
  if (!change) return std::nullopt;
  if (change->first == "summary") return change;
  if (change->first != "ask" && change->first != "find") return std::nullopt;
  std::optional<std::string> text = FromHex(change->second);
  if (!text || text->empty()) return std::nullopt;
  return std::make_pair(change->first, *text);
}

std::string AskPageUpdate(std::string_view answer) {
  // The answer is core::Ask's JSON, read as JSON by the page, never run as script.
  return "window.argoAsk&&argoAsk(JSON.parse(" + JsonString(answer) + "))";
}

std::string BoostSheetScript(std::string_view css) {
  // A stylesheet the document adopts from Argo's own world, kept there so the next one replaces it (the Mac's adopt).
  return "(()=>{let s=window.__argoBoost;if(!s){if(" + std::string(css.empty() ? "true" : "false") +
         ")return;s=window.__argoBoost=new CSSStyleSheet();"
         "document.adoptedStyleSheets=[...document.adoptedStyleSheets,s]}s.replaceSync(" +
         JsonString(css) + ")})();";
}

std::string LibraryPreviewUpdate(int item, std::string_view picture, std::string_view app) {
  return "window.argoPreview&&argoPreview(" + std::to_string(item) + ',' + JsonString(picture) + ',' + JsonString(app) +
         ')';
}

namespace {
constexpr std::string_view kProofDeskPrefix = "data:text/html;charset=utf-8,%3C!--argo-desk--%3E";
}  // namespace

std::string ProofDeskPageUrl(std::string_view html) {
  return html.empty() ? std::string() : std::string(kProofDeskPrefix) + PercentEncode(html);
}

bool IsProofDeskPage(std::string_view url) { return url.substr(0, kProofDeskPrefix.size()) == kProofDeskPrefix; }

bool IsBuiltInPage(std::string_view url) {
  return IsStartPage(url) || IsHistoryPage(url) || IsArchivePage(url) || IsSettingsPage(url) || IsLibraryPage(url) ||
         IsTaskManagerPage(url) || IsProofDeskPage(url);
}

}  // namespace argo::core
