#include "core/address.h"

#include <algorithm>
#include <cctype>
#include <regex>
#include <utility>

namespace argo::core {
namespace {

bool StartsWith(std::string_view s, std::string_view prefix) {
  return s.substr(0, prefix.size()) == prefix;
}

const std::regex& SchemeWithSlashes() {
  static const std::regex re(R"(^[a-zA-Z][a-zA-Z0-9+.\-]*://)");
  return re;
}

const std::regex& BareScheme() {
  static const std::regex re(R"(^[a-zA-Z][a-zA-Z0-9+.\-]*:)");
  return re;
}

const std::regex& Ipv4Address() {
  static const std::regex re(R"(^(\d{1,3}\.){3}\d{1,3}(:\d+)?(/.*)?$)");
  return re;
}

const std::regex& Ipv4Start() {
  static const std::regex re(R"(^(\d{1,3}\.){3}\d{1,3})");
  return re;
}

const std::regex& HostWithDots() {
  static const std::regex re(R"(^[\w\-]+(\.[\w\-]+)+(:\d+)?(/\S*)?$)");
  return re;
}

bool Search(const std::string& s, const std::regex& re) {
  return std::regex_search(s, re);
}

// Characters Foundation's urlQueryAllowed keeps, minus '&' and '+', which
// ArgoCore escapes so they stay part of the query.
bool KeptInQuery(unsigned char c) {
  if (std::isalnum(c)) return true;
  switch (c) {
    case '!': case '$': case '\'': case '(': case ')': case '*': case ',':
    case '-': case '.': case '/': case ':': case ';': case '=': case '?':
    case '@': case '_': case '~':
      return true;
    default:
      return false;
  }
}

}  // namespace

std::string Trim(std::string_view s) {
  size_t start = 0;
  size_t end = s.size();
  while (start < end && (s[start] == ' ' || s[start] == '\t')) ++start;
  while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t')) --end;
  return std::string(s.substr(start, end - start));
}

bool LooksLikeUrl(std::string_view typed) {
  const std::string t = Trim(typed);
  if (t.empty() || t.find(' ') != std::string::npos) return false;
  if (Search(t, SchemeWithSlashes())) return true;
  for (std::string_view p : {"localhost", "about:", "view-source:", "data:", "file:"}) {
    if (StartsWith(t, p)) return true;
  }
  if (Search(t, Ipv4Address())) return true;
  if (!Search(t, HostWithDots())) return false;
  // A top-level domain is never all digits: "3.14" or "chapter-2.16" is a search.
  const std::string host = t.substr(0, t.find_first_of("/:"));
  const std::string tld = host.substr(host.rfind('.') + 1);
  for (unsigned char c : tld) {
    if (std::isalpha(c)) return true;
  }
  return false;
}

std::string FromInput(std::string_view typed) {
  const std::string t = Trim(typed);
  if (Search(t, SchemeWithSlashes())) return t;
  // Before the bare-scheme check: "localhost:3000" is a host and port.
  if (StartsWith(t, "localhost") || Search(t, Ipv4Start())) return "http://" + t;
  if (Search(t, BareScheme())) return t;
  return "https://" + t;
}

std::string SearchUrl(SearchEngine engine, std::string_view query) {
  static const char kHex[] = "0123456789ABCDEF";
  std::string q;
  for (unsigned char c : query) {
    if (KeptInQuery(c)) {
      q += static_cast<char>(c);
    } else {
      q += '%';
      q += kHex[c >> 4];
      q += kHex[c & 0xF];
    }
  }
  switch (engine) {
    case SearchEngine::kDuckDuckGo: return "https://duckduckgo.com/?q=" + q;
    case SearchEngine::kBing: return "https://www.bing.com/search?q=" + q;
    case SearchEngine::kKagi: return "https://kagi.com/search?q=" + q;
    case SearchEngine::kGoogle: break;
  }
  return "https://www.google.com/search?q=" + q;
}

std::string NavigationFor(std::string_view typed, SearchEngine engine) {
  const std::string t = Trim(typed);
  if (t.empty()) return {};
  return LooksLikeUrl(t) ? FromInput(t) : SearchUrl(engine, t);
}

std::string FileUrlForPath(std::string_view path) {
  const bool drive = path.size() >= 3 && std::isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':' &&
                     (path[2] == '\\' || path[2] == '/');
  const bool unc = path.size() > 2 && path[0] == '\\' && path[1] == '\\';
  if (!drive && !unc) return {};
  std::string url = unc ? "file:" : "file:///";
  static const char kHex[] = "0123456789ABCDEF";
  for (const char c : path) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (c == '\\') {
      url += '/';
    } else if (u < 0x21 || c == '%' || c == '#' || c == '?' || c == '"' || c == '<' || c == '>' || c == '`' ||
               c == '{' || c == '}' || c == '|' || c == '^' || u == 0x7F) {
      // Letters beyond ASCII stay UTF-8, as Chromium takes them; what would end or break the address is escaped.
      url += '%';
      url += kHex[u >> 4];
      url += kHex[u & 15];
    } else {
      url += c;
    }
  }
  return url;
}

std::string FirstPageArgument(const std::vector<std::string>& args) {
  for (const std::string& arg : args) {
    const std::string t = Trim(arg);
    if (t.empty() || t[0] == '-') continue;
    // A file Windows hands over (an .html Argo opens): its file:// address.
    if (std::string file = FileUrlForPath(t); !file.empty()) return file;
    return t;
  }
  return {};
}

std::string HostOf(std::string_view url) {
  std::string_view rest;
  if (StartsWith(url, "https://")) {
    rest = url.substr(8);
  } else if (StartsWith(url, "http://")) {
    rest = url.substr(7);
  } else {
    return {};
  }
  rest = rest.substr(0, rest.find_first_of("/?#"));
  if (const size_t at = rest.rfind('@'); at != std::string_view::npos) rest = rest.substr(at + 1);
  if (!rest.empty() && rest.front() != '[') rest = rest.substr(0, rest.find(':'));
  return std::string(rest);
}

std::string OriginOf(std::string_view url) {
  const bool secure = StartsWith(url, "https://");
  if (!secure && !StartsWith(url, "http://")) return {};
  std::string_view rest = url.substr(secure ? 8 : 7);
  rest = rest.substr(0, rest.find_first_of("/?#"));
  if (const size_t at = rest.rfind('@'); at != std::string_view::npos) rest = rest.substr(at + 1);
  if (rest.empty()) return {};
  // An IPv6 host keeps its brackets; a port follows the host.
  const size_t bracket = rest.front() == '[' ? rest.find(']') : std::string_view::npos;
  const size_t colon = rest.find(':', bracket == std::string_view::npos ? 0 : bracket);
  std::string_view host = rest.substr(0, colon);
  std::string_view port = colon == std::string_view::npos ? std::string_view() : rest.substr(colon);
  if (host.empty()) return {};
  if (port == ":") port = {};
  return std::string(secure ? "https://" : "http://") + std::string(host) + std::string(port);
}

namespace {

// A query value as its words. Empty when it holds what could pass for something else beside the host: control
// characters, marks that turn or hide text, or bytes that aren't UTF-8.
std::string QueryWords(std::string_view value) {
  const auto hex = [](char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
  };
  std::string out;
  for (size_t i = 0; i < value.size(); ++i) {
    if (value[i] == '%' && i + 2 < value.size() && hex(value[i + 1]) >= 0 && hex(value[i + 2]) >= 0) {
      out += static_cast<char>(hex(value[i + 1]) * 16 + hex(value[i + 2]));
      i += 2;
    } else {
      out += value[i] == '+' ? ' ' : value[i];
    }
  }
  for (size_t i = 0; i < out.size();) {
    const auto first = static_cast<unsigned char>(out[i]);
    const size_t length = first < 0x80 ? 1 : first >= 0xC2 && first < 0xE0 ? 2 : first >= 0xE0 && first < 0xF0 ? 3
                          : first >= 0xF0 && first < 0xF5 ? 4 : 0;
    if (!length || i + length > out.size() || first < 0x20 || first == 0x7F) return std::string();
    unsigned code = length == 1 ? first : first & (0x7F >> length);
    for (size_t k = 1; k < length; ++k) {
      const auto next = static_cast<unsigned char>(out[i + k]);
      if ((next & 0xC0) != 0x80) return std::string();
      code = code << 6 | (next & 0x3F);
    }
    if ((code >= 0x80 && code < 0xA0) || code == 0x61C || (code >= 0x200B && code <= 0x200F) ||
        (code >= 0x2028 && code <= 0x202E) || (code >= 0x2060 && code <= 0x206F) || code == 0xFEFF) {
      return std::string();
    }
    i += length;
  }
  return Trim(out);
}

}  // namespace

std::string ShortAddress(std::string_view url) {
  const std::string origin = OriginOf(url);
  if (origin.rfind("https://", 0) != 0) return std::string(url);
  std::string site = origin.substr(8);
  if (site.rfind("www.", 0) == 0 && site.find('.', 4) != std::string::npos) site.erase(0, 4);
  const size_t after = url.find_first_of("/?#", 8);
  const std::string_view rest = after == std::string_view::npos ? std::string_view() : url.substr(after);
  const std::string_view page = rest.substr(0, rest.find('#'));
  const size_t mark = page.find('?');
  const std::string path(page.substr(0, mark));
  const bool results = path == "/search" ? site == "google.com" || site == "bing.com" || site == "kagi.com"
                                         : (path == "/" || path.empty()) && site == "duckduckgo.com";
  if (results && mark != std::string_view::npos) {
    std::string_view query = page.substr(mark + 1);
    while (!query.empty()) {
      const size_t end = query.find('&');
      const std::string_view pair = query.substr(0, end);
      if (pair.substr(0, 2) == "q=") {
        const std::string words = QueryWords(pair.substr(2));
        if (!words.empty()) return site + " \xC2\xB7 " + words;
        break;
      }
      query = end == std::string_view::npos ? std::string_view() : query.substr(end + 1);
    }
  }
  return path == "/" ? site : site + path;
}

std::vector<std::string> WrapWords(std::string_view text, const std::function<bool(const std::string&)>& fits,
                                   size_t most) {
  std::vector<std::string> lines;
  std::string line;
  for (size_t at = 0; at < text.size();) {
    const size_t end = (std::min)(text.find(' ', at), text.size());
    if (end > at) {
      const std::string word(text.substr(at, end - at));
      const std::string longer = line.empty() ? word : line + " " + word;
      if (line.empty() || lines.size() + 1 >= most || fits(longer)) {
        line = longer;
      } else {
        lines.push_back(std::exchange(line, word));
      }
    }
    at = end + 1;
  }
  if (!line.empty()) lines.push_back(line);
  return lines;
}

std::string PasteLine(std::string_view clipboard) {
  std::string line;
  bool space = false;
  size_t characters = 0;
  for (const char c : clipboard) {
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f') {
      space = !line.empty();
      continue;
    }
    if (space) {
      line += ' ';
      ++characters;
      space = false;
    }
    line += c;
    if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++characters;  // a UTF-8 character's first byte
  }
  return characters > 2048 ? std::string() : line;
}

namespace {

// A text fragment's words: percent-encoded but for ASCII letters, digits and ._~,
// so its own - , & never clash.
std::string FragmentEscape(std::string_view s) {
  static constexpr char kHex[] = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ||
        c == '~') {
      out += static_cast<char>(c);
    } else {
      out += '%';
      out += kHex[c >> 4];
      out += kHex[c & 15];
    }
  }
  return out;
}

std::string JoinWords(const std::vector<std::string>& words, size_t from, size_t to) {
  std::string out;
  for (size_t i = from; i < to; ++i) out += (i > from ? " " : "") + words[i];
  return out;
}

}  // namespace

std::string QuoteLinkFor(std::string_view selection, std::string_view url) {
  std::vector<std::string> words;
  std::string word;
  for (char c : selection) {
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v') {
      if (!word.empty()) words.push_back(std::move(word));
      word.clear();
    } else {
      word += c;
    }
  }
  if (!word.empty()) words.push_back(std::move(word));
  if (words.empty()) return std::string();
  const std::string text = JoinWords(words, 0, words.size());
  const std::string base(url.substr(0, url.find('#')));
  const std::string directive = words.size() > 10
      ? FragmentEscape(JoinWords(words, 0, 5)) + "," + FragmentEscape(JoinWords(words, words.size() - 5, words.size()))
      : FragmentEscape(text);
  return "\xE2\x80\x9C" + text + "\xE2\x80\x9D\n" + base + "#:~:text=" + directive;
}

std::string MarkdownLinkFor(std::string_view name, std::string_view title, std::string_view url) {
  std::string shown(name);
  if (shown.empty()) {
    if (url.empty() || url == "about:blank") {
      shown = "New Tab";
    } else if (!title.empty()) {
      shown = title;
    } else {
      shown = HostOf(url);
      if (shown.empty()) shown = url;
    }
  }
  return "[" + shown + "](" + std::string(url) + ")";
}

}  // namespace argo::core
