#include "core/argocore.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <vector>

#include "core/address.h"
#include "core/incognito.h"
#include "core/media.h"
#include "core/profile.h"
#include "core/save_page.h"
#include "core/sqlite_copy.h"
#include "core/tabs.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace argo::core {
namespace {

// The functions of include/argo_core.h this file uses.
struct Api {
  int (*abi)() = nullptr;
  void (*free_string)(char*) = nullptr;
  char* (*upstream)() = nullptr;
  char* (*navigation_for)(const char*, const char*) = nullptr;
  std::ptrdiff_t (*close_successor)(std::ptrdiff_t, std::ptrdiff_t, std::ptrdiff_t) = nullptr;
  char* (*clean_url)(const char*) = nullptr;
  char* (*settings_search_engine)(const char*) = nullptr;
  char* (*sidebar_today_tabs)(const char*, const char*) = nullptr;
  char* (*sidebar_set_today_tabs)(const char*, const char*, const char*) = nullptr;
  char* (*sidebar_spaces)(const char*) = nullptr;
  char* (*sidebar_add_space)(const char*) = nullptr;
  char* (*sidebar_add_today_tab)(const char*, const char*, const char*, const char*) = nullptr;
  void (*history_load)(const char*) = nullptr;
  void (*history_record)(const char*, const char*, int) = nullptr;
  char* (*history_json)() = nullptr;
  char* (*command_bar)(const char*, const char*, std::ptrdiff_t, const char*, const char*, const char*, int,
                       const char*) = nullptr;
  char* (*blocker_load)(const char*, const char*, const char*, const char*) = nullptr;
  int (*blocker_verdict)(const char*, const char*, const char*) = nullptr;
  char* (*settings_privacy)(const char*) = nullptr;
  char* (*cookie_banner_script)(const char*) = nullptr;
  char* (*block_lists_due)(const char*, const char*, int) = nullptr;
  char* (*block_list_store)(const char*, const char*, const char*) = nullptr;
  char* (*page_filter)(const char*) = nullptr;
  char* (*search_suggest_url)(const char*, const char*, int) = nullptr;
  int (*search_suggestions_answered)(const char*, const char*, const char*) = nullptr;
  void (*search_suggestions_reset)() = nullptr;
  void (*archive_load)(const char*) = nullptr;
  void (*archive_add)(const char*, const char*, const char*, const char*, const char*) = nullptr;
  char* (*archive_restore_last)(const char*, const char*) = nullptr;
  int (*archive_restore)(const char*) = nullptr;
  char* (*archive_json)() = nullptr;
  char* (*sidebar_rename_space)(const char*, const char*, const char*) = nullptr;
  char* (*sidebar_style_space)(const char*, const char*, const char*, int) = nullptr;
  char* (*space_swatches)() = nullptr;
  char* (*auto_archive_due)(const char*, const char*, const char*, double) = nullptr;
  char* (*sidebar_remove)(const char*, const char*) = nullptr;
  char* (*windows_expanded_folders)(const char*) = nullptr;
  char* (*auto_archive_notice)(int) = nullptr;
  char* (*windows_set_expanded_folders)(const char*, const char*) = nullptr;
  char* (*sidebar_space_tabs)(const char*, const char*) = nullptr;
  char* (*sidebar_delete_space)(const char*, const char*) = nullptr;
  char* (*sidebar_tabs)(const char*, const char*) = nullptr;
  char* (*sidebar_set_tabs)(const char*, const char*, const char*) = nullptr;
  char* (*sidebar_space_engine)(const char*, const char*, const char*) = nullptr;
  char* (*sidebar_profiles)(const char*) = nullptr;
  char* (*sidebar_space_profile)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*space_symbols)() = nullptr;
  char* (*live_folders)(const char*, const char*, long long) = nullptr;
  char* (*live_services)(const char*) = nullptr;
  char* (*live_refresh)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*live_permits)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*live_apply)(const char*, const char*, const char*, const char*, long long) = nullptr;
  char* (*live_expire)(const char*, const char*, const char*, long long) = nullptr;
  char* (*live_add_script)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*live_add)(const char*, const char*, const char*, const char*, const char*) = nullptr;
  char* (*live_change)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*live_state)(const char*, const char*, long long) = nullptr;
  char* (*link_routes)(const char*, const char*) = nullptr;
  void (*agents_start)(const char*, const char*, const char*, AgentsCall) = nullptr;
  void (*agents_connected)(long long, const char*, const char*) = nullptr;
  void (*agents_received)(long long, const char*) = nullptr;
  void (*agents_disconnected)(long long) = nullptr;
  void (*agents_answer)(long long, int, const char*) = nullptr;
  void (*agents_event)(long long, const char*, const char*) = nullptr;
  void (*agents_change)(const char*, const char*) = nullptr;
  char* (*space_theme)(const char*, const char*) = nullptr;
  char* (*sidebar_space_theme)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*dark_spaces)(const char*, std::int32_t) = nullptr;
  std::int32_t (*archive_forget)(const char*) = nullptr;
  void (*sync_load)(const char*, const char*, const char*, const char*) = nullptr;
  void (*sync_file)(const char*, const char*, std::int32_t) = nullptr;
  char* (*sync_act)(const char*, const char*, double) = nullptr;
  char* (*sync_take)(const char*) = nullptr;
  char* (*shortcuts)(const char*, const char*) = nullptr;
  char* (*download_location)(const char*, const char*) = nullptr;
  char* (*new_document)(const char*, const char*) = nullptr;
  char* (*quit_question)(const char*, int) = nullptr;
  char* (*setting_value)(const char*, const char*) = nullptr;
  char* (*block_lists_state)(const char*, const char*, const char*, int) = nullptr;
  char* (*block_lists_change)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*sidebar_menu)(const char*) = nullptr;
  char* (*sidebar_drop)(const char*, const char*, double) = nullptr;
  void (*sidebar_resize_begin)(double) = nullptr;
  double (*sidebar_resize_move)(double, double) = nullptr;
  double (*windows_sidebar_width)(const char*) = nullptr;
  char* (*windows_set_sidebar_width)(const char*, double) = nullptr;
  int32_t (*welcome_due)(const char*, const char*) = nullptr;
  char* (*welcome_state)(const char*, const char*, int32_t) = nullptr;
  int32_t (*welcome_may_change)(const char*, const char*) = nullptr;
  char* (*welcome_imported)(int32_t, int32_t, const char*) = nullptr;
  char* (*sidebar_welcome_favorites)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*firefox_profiles)(const char*) = nullptr;
  char* (*import_firefox)(const char*, const char*, const char*, const unsigned char*, int, int*, int*) = nullptr;
  int32_t (*archive_import_arc)(const char*, const char*, const char*) = nullptr;
  char* (*import_zen)(const char*, const unsigned char*, int, const unsigned char*, int, const char*, const char*, int*,
                      int*) = nullptr;
  char* (*import_arc)(const char*, const char*, const char*, int*, int*) = nullptr;
  char* (*settings_import_arc)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*welcome_sites)(const char*) = nullptr;
  char* (*shortcuts_state)(const char*, const char*, const char*) = nullptr;
  char* (*shortcuts_change)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*sidebar_space_symbol)(const char*, const char*, const char*) = nullptr;
  char* (*sidebar_space_picture)(const char*, const char*) = nullptr;
  char* (*sidebar_set_space_picture)(const char*, const char*, const char*) = nullptr;
  char* (*downloads_add)(const char*, const char*, const char*) = nullptr;
  char* (*downloads_hide)(const char*, const char*) = nullptr;
  char* (*downloads_tray)(const char*, int) = nullptr;
  char* (*download_subtitle)(int, long long, long long, double) = nullptr;
  int (*settings_shared_favorites)(const char*) = nullptr;
  char* (*settings_set_shared_favorites)(const char*, int) = nullptr;
  char* (*sidebar_share_favorites)(const char*, int) = nullptr;
  char* (*history_list)(int) = nullptr;
  char* (*archive_list)(int) = nullptr;
  int (*archive_clear)() = nullptr;
  char* (*clear_history_choices)() = nullptr;
  std::ptrdiff_t (*clear_history)(int) = nullptr;
  int (*windows_sidebar_shown)(const char*) = nullptr;
  char* (*windows_set_sidebar_shown)(const char*, int) = nullptr;
  std::ptrdiff_t (*shortcut_target)(int, std::ptrdiff_t, std::ptrdiff_t, std::ptrdiff_t) = nullptr;
  char* (*paste_and_go)(int, const char*) = nullptr;
  char* (*markdown_link)(const char*, const char*, const char*) = nullptr;
  char* (*quote_link)(const char*, const char*) = nullptr;
  int (*shield_load)(const char*) = nullptr;
  void (*shield_refresh)(const char*, const char*) = nullptr;
  int (*shield_visit)(const char*, double) = nullptr;
  char* (*shield_decide)(const char*) = nullptr;
  char* (*shield_json)() = nullptr;
  char* (*settings_page)(const char*, const char*) = nullptr;
  char* (*settings_set)(const char*, const char*, const char*) = nullptr;
  char* (*windows_restore)(const char*, const char*, const char*, double) = nullptr;
  char* (*windows_set_open)(const char*, const char*, double) = nullptr;
  char* (*import_sources)(const char*, const char*) = nullptr;
  char* (*import_profiles)(const char*, const char*, const char*) = nullptr;
  char* (*import_profile)(const char*, const char*, const char*, const char*, const unsigned char*, int, int*,
                          int*) = nullptr;
  char* (*picture_in_picture_script)() = nullptr;
  char* (*picture_in_picture_note)(const char*) = nullptr;
  char* (*pause_media_script)() = nullptr;
  char* (*pause_media_toast)(const char*) = nullptr;
  char* (*save_page_name)(const char*) = nullptr;
  int (*save_page_single_file)(const char*) = nullptr;
  int (*incognito_allows)(const char*) = nullptr;
  char* (*incognito_look)() = nullptr;
  std::ptrdiff_t (*recent_tab)(const char*, std::ptrdiff_t, int) = nullptr;
  char* (*lookout_rest)(const char*, const char*, const char*, int, int) = nullptr;
  char* (*lookout_plan)(const char*, const char*, const char*, int) = nullptr;
  char* (*lookout_script)(const char*, const char*) = nullptr;
  int (*lookout_site_on)(const char*, const char*) = nullptr;
  char* (*lookout_press)(const char*, const char*, const char*, int, int) = nullptr;
  int (*peek_opens)(const char*, const char*, const char*, int) = nullptr;
  char* (*peek_card)(int, int) = nullptr;
  char* (*tab_sleep)(const char*, const char*, int, double, double) = nullptr;
  char* (*tab_sleep_probe)(const char*, int) = nullptr;
  char* (*tab_sleep_refusal)(const char*) = nullptr;
  int (*keeps_active)(const char*, const char*) = nullptr;
  char* (*lookout_ahead)(const char*, const char*, const char*, const char*, int, int) = nullptr;
  char* (*sidebar_pinned_home)(const char*, const char*) = nullptr;
  char* (*sidebar_set_pinned_home)(const char*, const char*, const char*) = nullptr;
  char* (*folder_preview)(const char*) = nullptr;
  void (*ranking_load)(const char*) = nullptr;
  char* (*ranking_json)() = nullptr;
  void (*ranking_record)(const char*, const char*) = nullptr;
  void (*ranking_shown)(const char*) = nullptr;
  char* (*recent_pages)(const char*, const char*) = nullptr;
  char* (*site_card_source)(const char*, const char*) = nullptr;
  char* (*outlook_script)(const char*) = nullptr;
  int32_t (*outlook_signed_out)(const char*) = nullptr;
  char* (*calendar_watched)(const char*, const char*) = nullptr;
  char* (*calendar_countdown)(const char*) = nullptr;
  char* (*site_card)(const char*, const char*) = nullptr;
  int32_t (*history_delete)(const char*) = nullptr;
  char* (*sidebar_folder_icons)(const char*) = nullptr;
  char* (*sidebar_set_folder_icon)(const char*, const char*, const char*) = nullptr;
  char* (*link_place)(const char*, const char*, int32_t, int32_t, int32_t, double) = nullptr;
  int32_t (*little_window_expired)(const char*, double) = nullptr;
  char* (*sidebar_export)(const char*, const char*) = nullptr;
  char* (*sidebar_pick)(const char*, int32_t, const char*, const char*, const char*, const char*) = nullptr;
  char* (*windows_collapsed_pinned)(const char*) = nullptr;
  char* (*windows_set_collapsed_pinned)(const char*, const char*) = nullptr;
  char* (*pinned_listed)(const char*, const char*, const char*) = nullptr;
  char* (*split_references)(const char*) = nullptr;
  char* (*windows_little_size)(const char*) = nullptr;
  char* (*little_space)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*little_remember)(const char*, const char*, const char*) = nullptr;
  char* (*little_reload)(const char*, const char*, int32_t) = nullptr;
  char* (*windows_set_little_size)(const char*, int, int) = nullptr;
  char* (*link_destination)(const char*, const char*) = nullptr;
  char* (*typed_space)(const char*, const char*, const char*) = nullptr;
  char* (*privacy_snapshot)(const char*, const char*, int) = nullptr;
  char* (*signin_lookalike)(const char*) = nullptr;
  char* (*signin_watch)() = nullptr;
  void (*password_load)(const char*) = nullptr;
  char* (*sidebar_move_space)(const char*, const char*, int) = nullptr;
  int (*third_parties_on)(const char*, const char*) = nullptr;
  char* (*third_parties_held)(const char*, const char*) = nullptr;
  char* (*third_parties_released)(const char*) = nullptr;
  char* (*third_parties_script)() = nullptr;
  char* (*devtools_script)(const char*, int) = nullptr;
  char* (*default_browser)(int, int) = nullptr;
  char* (*update_check)(const char*, const char*, const char*) = nullptr;
  char* (*update_downloaded)(const char*, const char*, const char*) = nullptr;
  int (*update_due)(long long, long long) = nullptr;
  char* (*blank_window_look)() = nullptr;
  char* (*languages_clean)(const char*) = nullptr;
  char* (*languages_summary)(const char*) = nullptr;
  char* (*stronghold_look)() = nullptr;
  int (*stronghold_shields)(const char*) = nullptr;
  char* (*library_pages)() = nullptr;
  char* (*library_folders)(const char*) = nullptr;
  char* (*library_media)(const char*, const char*, int) = nullptr;
  char* (*task_manager_rows)(const char*) = nullptr;
  char* (*boosts_page)(const char*, const char*, const char*) = nullptr;
  char* (*boosts_for_site)(const char*, const char*) = nullptr;
  char* (*boosts_editor)(const char*, const char*) = nullptr;
  char* (*boosts_change)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*boosts_list)(const char*) = nullptr;
  char* (*boost_zap)(std::int32_t) = nullptr;
  char* (*developer_subtitle)(const char*, const char*) = nullptr;
  char* (*ask_script)() = nullptr;
  int (*ask_can_offer)(const char*, int) = nullptr;
  char* (*ask)(const char*, const char*, const char*, const char*, int) = nullptr;
  char* (*ask_model_request)(const char*, const char*, const char*, const char*, int, const char*, int) = nullptr;
  char* (*ask_model_answer)(const char*, const char*) = nullptr;
  char* (*tidy_title_request)(const char*, const char*, const char*, const char*, int) = nullptr;
  char* (*tidy_title_name)(const char*, const char*, int) = nullptr;
  char* (*tidy_download_request)(const char*, const char*, const char*, const char*, const char*, const char*) = nullptr;
  char* (*tidy_download_name)(const char*, const char*) = nullptr;
  char* (*downloads_move)(const char*, const char*, const char*) = nullptr;
  int (*tidy_tabs_offers)(const char*, int, const char*, const char*) = nullptr;
  char* (*tidy_tabs_request)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*tidy_tabs_plan)(const char*, const char*) = nullptr;
  char* (*instant_links_request)(const char*, const char*) = nullptr;
  char* (*instant_links_plan)(const char*, const char*) = nullptr;
  char* (*instant_links_page)(const char*) = nullptr;
  char* (*instant_links_script)(int) = nullptr;
  char* (*instant_links_results)(const char*, int) = nullptr;
  int (*link_preview_may_open)(const char*, const char*, int) = nullptr;
  char* (*link_preview_hover_script)(double, double, const char*) = nullptr;
  char* (*link_preview_kind)(const char*, const char*, int, int) = nullptr;
  char* (*link_preview_target)(const char*, const char*, int) = nullptr;
  char* (*link_preview_request)(const char*, const char*, const char*, const char*, const char*, int) = nullptr;
  char* (*link_preview_fake)(const char*) = nullptr;
  char* (*link_preview_card)(const char*, const char*, const char*) = nullptr;
  char* (*link_preview_page)(const char*, const char*, const char*) = nullptr;
  int (*popup_blocks)(int, int, int) = nullptr;
  char* (*popups_menu)(const char*, const char*) = nullptr;
  char* (*popups_open)(const char*, int) = nullptr;
  char* (*popups_opened)(const char*, const char*) = nullptr;
  int (*popups_allowed)(const char*, const char*) = nullptr;
  char* (*engine_settings_rows)(const char*, const char*, int, int) = nullptr;
  char* (*engine_setting)(const char*, const char*) = nullptr;
  char* (*secure_dns_line)(const char*, const char*) = nullptr;
  int (*page_lens_allows)(const char*, int) = nullptr;
  char* (*page_lens_place)(double, double, double, double) = nullptr;
  char* (*page_lens_key)(const char*, const char*, int, double, double) = nullptr;
  char* (*page_lens_capture)(const char*, double, double, const char*, double) = nullptr;
  char* (*page_lens_metrics_script)() = nullptr;
  char* (*page_lens_page)(int, int, const char*) = nullptr;
  char* (*password_typed)(const char*, const char*, int) = nullptr;
  char* (*password_json)() = nullptr;
  void (*password_clear)() = nullptr;
  char* (*password_watch)(int) = nullptr;
  char* (*site_controls)(const char*, const char*, const char*, const char*) = nullptr;
  void (*blocker_pause)(const char*) = nullptr;
  char* (*switcher_cards)(const char*, std::ptrdiff_t) = nullptr;
  int (*switcher_key)(int, int) = nullptr;
  char* (*meeting_calendars)(const char*, const char*) = nullptr;
  char* (*meeting_script)() = nullptr;
  char* (*meeting_decide)(const char*) = nullptr;
  int (*proof_allows)(const char*, int) = nullptr;
  int (*proof_on)(const char*) = nullptr;
  int (*proof_automatic)(const char*, const char*) = nullptr;
  char* (*proof_page_script)(const char*, const char*, const char*) = nullptr;
  char* (*proof_request)(const char*) = nullptr;
  char* (*proof_reply)(const char*, const char*, const char*, int) = nullptr;
  char* (*proof_learned)(const char*, const char*) = nullptr;
  char* (*proof_command)(const char*) = nullptr;
  char* (*proof_notice)(const char*, const char*) = nullptr;
  char* (*page_menu)(const char*, const char*, const char*, const char*, int, const char*, int) = nullptr;
  char* (*link_click)(int, int, int) = nullptr;
  char* (*site_icon_file)(const char*) = nullptr;
  char* (*tab_icon_pick)(const char*, std::int32_t) = nullptr;
  char* (*tab_icon_file)(const char*) = nullptr;
  char* (*search_url)(const char*, const char*) = nullptr;
  char* (*ask_permission)(const char*, unsigned) = nullptr;
  char* (*ask_media)(const char*, unsigned) = nullptr;
  char* (*ask_sign_in)(const char*, int, int, const char*, const char*) = nullptr;
  char* (*app_link)(const char*) = nullptr;
  char* (*ask_app)(const char*, const char*) = nullptr;
  char* (*app_link_handed)(const char*) = nullptr;
  char* (*full_screen_notice)(const char*) = nullptr;
  char* (*auto_picture_in_picture)(const char*, const char*) = nullptr;
  char* (*page_trouble)(const char*, int) = nullptr;
  char* (*history_rows)(const char*, int, const char*) = nullptr;
  char* (*proof_desk)(const char*, const char*, const char*, const char*) = nullptr;
  char* (*proof_desk_message)(const char*) = nullptr;
  char* (*proof_instruction_page)(const char*, const char*, const char*) = nullptr;
  char* (*proof_instruction_token)(const char*) = nullptr;
  char* (*proof_instruction_script)(const char*, const char*) = nullptr;
  char* (*proof_instruction_speech)(const char*, const char*) = nullptr;
  char* (*speak_key)(const char*, const char*) = nullptr;
  int (*speak_hold_delay)() = nullptr;
  int (*speak_allows)(const char*) = nullptr;
  char* (*speak_script)(const char*, const char*, const char*) = nullptr;
  char* (*speak_target)(const char*, double, double, double) = nullptr;
  char* (*speak_tidy)(const char*, int) = nullptr;
  char* (*speak_piece)(const char*, const char*) = nullptr;
  char* (*speak_outcome)(const char*) = nullptr;
  char* (*speak_message)(const char*) = nullptr;
  char* (*speak_settings_rows)(const char*, double, const char*) = nullptr;
  char* (*speak_page)(const char*) = nullptr;
  char* (*speak_show)(const char*, const char*, int, int) = nullptr;
  char* (*blocked_savings)(const char*, const char*, double) = nullptr;
};

constexpr int kAbi = 112;

struct State {
  std::once_flag once;
  bool loaded = false;
  Api api;
  std::string status = "ArgoCore not loaded: LoadArgoCore was not called";
  SearchEngine engine = SearchEngine::kGoogle;
  std::string engine_name = "google";
  // The shown space's own engine (Space ▸ Search Engine), empty for the settings' one.
  std::string space_engine;
  std::filesystem::path data_dir;
  std::string last_save;
  // Set at launch, then again from the thread that keeps downloaded lists.
  std::mutex blocker_mutex;
  std::mutex password_mutex;  // password-checks.json writes, off the UI thread
  std::mutex third_mutex;     // third_settings, read by the request filter on the network thread
  std::optional<std::string> third_settings;
  std::string blocker = "blocker off: ArgoCore isn't loaded";
  std::filesystem::path blocklist_folder;
  std::atomic<bool> blocking{false};
  std::atomic<bool> system_dark{false};  // Windows shows apps dark
  bool https_only = true;
  std::optional<std::string> settings_text;  // settings.json as last read, for Lookout
  bool block_cookie_banners = false;
  bool search_suggestions = true;
  int split_panes = 4;
  int website_appearance = 0;
  bool links_in_front = false;
  bool sidebar_right = false;
  std::string cookie_banner_script;
  // sidebar.json and settings.json as the shield last read them (times are too coarse
  // to tell two quick writes apart).
  std::optional<std::string> shield_sidebar, shield_settings;
  bool shield_read = false;
};

State& Shared() {
  static State state;
  return state;
}

}  // namespace
// site-visits.json from the shield's log.
void SaveSiteVisits(State& state);
namespace {

// The engine the command bar searches with: the shown space's, else the settings' one.
const std::string& EngineName(const State& state) {
  return state.space_engine.empty() ? state.engine_name : state.space_engine;
}

void* OpenLibrary(const std::filesystem::path& path, std::string* error) {
#if defined(_WIN32)
  // Its own folder first, so the Swift runtime DLLs beside it are the ones found.
  HMODULE module = LoadLibraryExW(path.wstring().c_str(), nullptr,
                                  LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  if (!module) *error = "Windows error " + std::to_string(GetLastError());
  return reinterpret_cast<void*>(module);
#else
  void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!handle) {
    const char* message = dlerror();
    *error = message ? message : "dlopen failed";
  }
  return handle;
#endif
}

void* Find(void* library, const char* name) {
#if defined(_WIN32)
  return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(library), name));
#else
  return dlsym(library, name);
#endif
}

template <typename F>
bool Bind(void* library, const char* name, F* slot) {
  *slot = reinterpret_cast<F>(Find(library, name));
  return *slot != nullptr;
}

// A string the library returned, copied and handed back to it.
std::string Take(const Api& api, char* s) {
  if (!s) return {};
  std::string out(s);
  api.free_string(s);
  return out;
}

SearchEngine EngineNamed(const std::string& name) {
  if (name == "duckduckgo") return SearchEngine::kDuckDuckGo;
  if (name == "bing") return SearchEngine::kBing;
  if (name == "kagi") return SearchEngine::kKagi;
  return SearchEngine::kGoogle;
}

std::optional<std::string> ReadFile(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::vector<std::string> Split(const std::string& line, char separator);

// What the app keeps from settings.json: the search engine, the privacy switches
// and the cookie banner script. Again after the settings page changes one.
void ReadSettings(State& state) {
  const Api& api = state.api;
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  const char* text = settings ? settings->c_str() : nullptr;
  state.settings_text = settings;
  state.engine_name = Take(api, api.settings_search_engine(text));
  state.engine = EngineNamed(state.engine_name);
  state.https_only = true;
  state.block_cookie_banners = false;
  state.search_suggestions = true;
  state.split_panes = 4;
  state.website_appearance = 0;
  state.links_in_front = false;
  state.sidebar_right = false;
  for (const std::string& line : Split(Take(api, api.settings_privacy(text)), '\n')) {
    if (line == "httpsOnly=0") state.https_only = false;
    if (line == "blockCookieBanners=1") state.block_cookie_banners = true;
    if (line == "searchSuggestions=0") state.search_suggestions = false;
    if (line.rfind("splitPanes=", 0) == 0) state.split_panes = (std::max)(2, std::atoi(line.c_str() + 11));
    if (line == "linksInFront=1") state.links_in_front = true;
    if (line == "sidebarRight=1") state.sidebar_right = true;
    if (line.rfind("websiteAppearance=", 0) == 0) {
      const int mode = std::atoi(line.c_str() + 18);
      state.website_appearance = mode >= 0 && mode <= 2 ? mode : 0;
    }
  }
  state.cookie_banner_script = Take(api, api.cookie_banner_script(text));
  std::lock_guard<std::mutex> lock(state.third_mutex);
  state.third_settings = settings;
}

void Load(State& state, const std::filesystem::path& folder,
          const std::optional<std::string>& override_path, const std::filesystem::path& data_dir) {
  const std::filesystem::path path = override_path && !override_path->empty()
                                         ? PathFromUtf8(*override_path)
                                         : folder / ArgoCoreLibraryName();
  std::string error;
  void* library = OpenLibrary(path, &error);
  if (!library) {
    state.status = "ArgoCore not loaded from " + PathToUtf8(path) + ": " + error;
    return;
  }
  Api api;
  const bool found = Bind(library, "argo_core_abi", &api.abi) &&
                     Bind(library, "argo_core_free", &api.free_string) &&
                     Bind(library, "argo_core_upstream", &api.upstream) &&
                     Bind(library, "argo_core_navigation_for", &api.navigation_for) &&
                     Bind(library, "argo_core_close_successor", &api.close_successor) &&
                     Bind(library, "argo_core_clean_url", &api.clean_url) &&
                     Bind(library, "argo_core_settings_search_engine", &api.settings_search_engine) &&
                     Bind(library, "argo_core_sidebar_today_tabs", &api.sidebar_today_tabs) &&
                     Bind(library, "argo_core_sidebar_set_today_tabs", &api.sidebar_set_today_tabs) &&
                     Bind(library, "argo_core_sidebar_spaces", &api.sidebar_spaces) &&
                     Bind(library, "argo_core_sidebar_add_space", &api.sidebar_add_space) &&
                     Bind(library, "argo_core_sidebar_add_today_tab", &api.sidebar_add_today_tab) &&
                     Bind(library, "argo_core_history_load", &api.history_load) &&
                     Bind(library, "argo_core_history_record", &api.history_record) &&
                     Bind(library, "argo_core_history_json", &api.history_json) &&
                     Bind(library, "argo_core_command_bar", &api.command_bar) &&
                     Bind(library, "argo_core_blocker_load", &api.blocker_load) &&
                     Bind(library, "argo_core_blocker_verdict", &api.blocker_verdict) &&
                     Bind(library, "argo_core_settings_privacy", &api.settings_privacy) &&
                     Bind(library, "argo_core_cookie_banner_script", &api.cookie_banner_script) &&
                     Bind(library, "argo_core_block_lists_due", &api.block_lists_due) &&
                     Bind(library, "argo_core_block_list_store", &api.block_list_store) &&
                     Bind(library, "argo_core_page_filter", &api.page_filter) &&
                     Bind(library, "argo_core_search_suggest_url", &api.search_suggest_url) &&
                     Bind(library, "argo_core_search_suggestions_answered", &api.search_suggestions_answered) &&
                     Bind(library, "argo_core_search_suggestions_reset", &api.search_suggestions_reset) &&
                     Bind(library, "argo_core_archive_load", &api.archive_load) &&
                     Bind(library, "argo_core_archive_add", &api.archive_add) &&
                     Bind(library, "argo_core_archive_restore_last", &api.archive_restore_last) &&
                     Bind(library, "argo_core_archive_restore", &api.archive_restore) &&
                     Bind(library, "argo_core_archive_json", &api.archive_json) &&
                     Bind(library, "argo_core_sidebar_rename_space", &api.sidebar_rename_space) &&
                     Bind(library, "argo_core_sidebar_style_space", &api.sidebar_style_space) &&
                     Bind(library, "argo_core_space_swatches", &api.space_swatches) &&
                     Bind(library, "argo_core_auto_archive_due", &api.auto_archive_due) &&
                     Bind(library, "argo_core_sidebar_remove", &api.sidebar_remove) &&
                     Bind(library, "argo_core_windows_expanded_folders", &api.windows_expanded_folders) &&
                     Bind(library, "argo_core_auto_archive_notice", &api.auto_archive_notice) &&
                     Bind(library, "argo_core_windows_set_expanded_folders", &api.windows_set_expanded_folders) &&
                     Bind(library, "argo_core_sidebar_space_tabs", &api.sidebar_space_tabs) &&
                     Bind(library, "argo_core_sidebar_delete_space", &api.sidebar_delete_space) &&
                     Bind(library, "argo_core_sidebar_tabs", &api.sidebar_tabs) &&
                     Bind(library, "argo_core_sidebar_space_engine", &api.sidebar_space_engine) &&
                     Bind(library, "argo_core_sidebar_profiles", &api.sidebar_profiles) &&
                     Bind(library, "argo_core_space_symbols", &api.space_symbols) &&
                     Bind(library, "argo_core_live_folders", &api.live_folders) &&
                     Bind(library, "argo_core_live_services", &api.live_services) &&
                     Bind(library, "argo_core_live_refresh", &api.live_refresh) &&
                     Bind(library, "argo_core_live_permits", &api.live_permits) &&
                     Bind(library, "argo_core_live_apply", &api.live_apply) &&
                     Bind(library, "argo_core_live_expire", &api.live_expire) &&
                     Bind(library, "argo_core_live_add_script", &api.live_add_script) &&
                     Bind(library, "argo_core_live_add", &api.live_add) &&
                     Bind(library, "argo_core_live_change", &api.live_change) &&
                     Bind(library, "argo_core_live_state", &api.live_state) &&
                     Bind(library, "argo_core_link_routes", &api.link_routes) &&
                     Bind(library, "argo_core_agents_start", &api.agents_start) &&
                     Bind(library, "argo_core_agents_connected", &api.agents_connected) &&
                     Bind(library, "argo_core_agents_received", &api.agents_received) &&
                     Bind(library, "argo_core_agents_disconnected", &api.agents_disconnected) &&
                     Bind(library, "argo_core_agents_answer", &api.agents_answer) &&
                     Bind(library, "argo_core_agents_event", &api.agents_event) &&
                     Bind(library, "argo_core_agents_change", &api.agents_change) &&
                     Bind(library, "argo_core_space_theme", &api.space_theme) &&
                     Bind(library, "argo_core_sidebar_space_theme", &api.sidebar_space_theme) &&
                     Bind(library, "argo_core_dark_spaces", &api.dark_spaces) &&
                     Bind(library, "argo_core_archive_forget", &api.archive_forget) &&
                     Bind(library, "argo_core_sync_load", &api.sync_load) &&
                     Bind(library, "argo_core_sync_file", &api.sync_file) &&
                     Bind(library, "argo_core_sync_act", &api.sync_act) &&
                     Bind(library, "argo_core_sync_take", &api.sync_take) &&
                     Bind(library, "argo_core_shortcuts", &api.shortcuts) &&
                     Bind(library, "argo_core_download_location", &api.download_location) &&
                     Bind(library, "argo_core_new_document", &api.new_document) &&
                     Bind(library, "argo_core_quit_question", &api.quit_question) &&
                     Bind(library, "argo_core_setting_value", &api.setting_value) &&
                     Bind(library, "argo_core_block_lists_state", &api.block_lists_state) &&
                     Bind(library, "argo_core_block_lists_change", &api.block_lists_change) &&
                     Bind(library, "argo_core_sidebar_menu", &api.sidebar_menu) &&
                     Bind(library, "argo_core_sidebar_drop", &api.sidebar_drop) &&
                     Bind(library, "argo_core_sidebar_resize_begin", &api.sidebar_resize_begin) &&
                     Bind(library, "argo_core_sidebar_resize_move", &api.sidebar_resize_move) &&
                     Bind(library, "argo_core_windows_sidebar_width", &api.windows_sidebar_width) &&
                     Bind(library, "argo_core_windows_set_sidebar_width", &api.windows_set_sidebar_width) &&
                     Bind(library, "argo_core_welcome_due", &api.welcome_due) &&
                     Bind(library, "argo_core_welcome_state", &api.welcome_state) &&
                     Bind(library, "argo_core_welcome_may_change", &api.welcome_may_change) &&
                     Bind(library, "argo_core_welcome_imported", &api.welcome_imported) &&
                     Bind(library, "argo_core_sidebar_welcome_favorites", &api.sidebar_welcome_favorites) &&
                     Bind(library, "argo_core_firefox_profiles", &api.firefox_profiles) &&
                     Bind(library, "argo_core_import_firefox", &api.import_firefox) &&
                     Bind(library, "argo_core_archive_import_arc", &api.archive_import_arc) &&
                     Bind(library, "argo_core_import_zen", &api.import_zen) &&
                     Bind(library, "argo_core_import_arc", &api.import_arc) &&
                     Bind(library, "argo_core_settings_import_arc", &api.settings_import_arc) &&
                     Bind(library, "argo_core_welcome_sites", &api.welcome_sites) &&
                     Bind(library, "argo_core_shortcuts_state", &api.shortcuts_state) &&
                     Bind(library, "argo_core_shortcuts_change", &api.shortcuts_change) &&
                     Bind(library, "argo_core_sidebar_space_symbol", &api.sidebar_space_symbol) &&
                     Bind(library, "argo_core_sidebar_space_picture", &api.sidebar_space_picture) &&
                     Bind(library, "argo_core_sidebar_set_space_picture", &api.sidebar_set_space_picture) &&
                     Bind(library, "argo_core_sidebar_space_profile", &api.sidebar_space_profile) &&
                     Bind(library, "argo_core_downloads_add", &api.downloads_add) &&
                     Bind(library, "argo_core_downloads_hide", &api.downloads_hide) &&
                     Bind(library, "argo_core_downloads_tray", &api.downloads_tray) &&
                     Bind(library, "argo_core_download_subtitle", &api.download_subtitle) &&
                     Bind(library, "argo_core_settings_shared_favorites", &api.settings_shared_favorites) &&
                     Bind(library, "argo_core_settings_set_shared_favorites", &api.settings_set_shared_favorites) &&
                     Bind(library, "argo_core_sidebar_share_favorites", &api.sidebar_share_favorites) &&
                     Bind(library, "argo_core_shortcut_target", &api.shortcut_target) &&
                     Bind(library, "argo_core_history_list", &api.history_list) &&
                     Bind(library, "argo_core_archive_list", &api.archive_list) &&
                     Bind(library, "argo_core_archive_clear", &api.archive_clear) &&
                     Bind(library, "argo_core_clear_history_choices", &api.clear_history_choices) &&
                     Bind(library, "argo_core_clear_history", &api.clear_history) &&
                     Bind(library, "argo_core_windows_sidebar_shown", &api.windows_sidebar_shown) &&
                     Bind(library, "argo_core_windows_set_sidebar_shown", &api.windows_set_sidebar_shown) &&
                     Bind(library, "argo_core_paste_and_go", &api.paste_and_go) &&
                     Bind(library, "argo_core_markdown_link", &api.markdown_link) &&
                     Bind(library, "argo_core_quote_link", &api.quote_link) &&
                     Bind(library, "argo_core_shield_load", &api.shield_load) &&
                     Bind(library, "argo_core_shield_refresh", &api.shield_refresh) &&
                     Bind(library, "argo_core_shield_visit", &api.shield_visit) &&
                     Bind(library, "argo_core_shield_decide", &api.shield_decide) &&
                     Bind(library, "argo_core_shield_json", &api.shield_json) &&
                     Bind(library, "argo_core_settings_page", &api.settings_page) &&
                     Bind(library, "argo_core_settings_set", &api.settings_set) &&
                     Bind(library, "argo_core_windows_restore", &api.windows_restore) &&
                     Bind(library, "argo_core_windows_set_open", &api.windows_set_open) &&
                     Bind(library, "argo_core_import_sources", &api.import_sources) &&
                     Bind(library, "argo_core_import_profiles", &api.import_profiles) &&
                     Bind(library, "argo_core_import_profile", &api.import_profile) &&
                     Bind(library, "argo_core_picture_in_picture_script", &api.picture_in_picture_script) &&
                     Bind(library, "argo_core_picture_in_picture_note", &api.picture_in_picture_note) &&
                     Bind(library, "argo_core_pause_media_script", &api.pause_media_script) &&
                     Bind(library, "argo_core_pause_media_toast", &api.pause_media_toast) &&
                     Bind(library, "argo_core_save_page_name", &api.save_page_name) &&
                     Bind(library, "argo_core_save_page_single_file", &api.save_page_single_file) &&
                     Bind(library, "argo_core_incognito_allows", &api.incognito_allows) &&
                     Bind(library, "argo_core_incognito_look", &api.incognito_look) &&
                     Bind(library, "argo_core_recent_tab", &api.recent_tab) &&
                     Bind(library, "argo_core_lookout_rest", &api.lookout_rest) &&
                     Bind(library, "argo_core_lookout_plan", &api.lookout_plan) &&
                     Bind(library, "argo_core_lookout_script", &api.lookout_script) &&
                     Bind(library, "argo_core_lookout_site_on", &api.lookout_site_on) &&
                     Bind(library, "argo_core_lookout_press", &api.lookout_press) &&
                     Bind(library, "argo_core_peek_opens", &api.peek_opens) &&
                     Bind(library, "argo_core_peek_card", &api.peek_card) &&
                     Bind(library, "argo_core_tab_sleep", &api.tab_sleep) &&
                     Bind(library, "argo_core_tab_sleep_probe", &api.tab_sleep_probe) &&
                     Bind(library, "argo_core_tab_sleep_refusal", &api.tab_sleep_refusal) &&
                     Bind(library, "argo_core_keeps_active", &api.keeps_active) &&
                     Bind(library, "argo_core_lookout_ahead", &api.lookout_ahead) &&
                     Bind(library, "argo_core_sidebar_pinned_home", &api.sidebar_pinned_home) &&
                     Bind(library, "argo_core_sidebar_set_pinned_home", &api.sidebar_set_pinned_home) &&
                     Bind(library, "argo_core_sidebar_pick", &api.sidebar_pick) &&
                     Bind(library, "argo_core_folder_preview", &api.folder_preview) &&
                     Bind(library, "argo_core_ranking_load", &api.ranking_load) &&
                     Bind(library, "argo_core_ranking_json", &api.ranking_json) &&
                     Bind(library, "argo_core_ranking_record", &api.ranking_record) &&
                     Bind(library, "argo_core_ranking_shown", &api.ranking_shown) &&
                     Bind(library, "argo_core_recent_pages", &api.recent_pages) &&
                     Bind(library, "argo_core_outlook_script", &api.outlook_script) &&
                     Bind(library, "argo_core_outlook_signed_out", &api.outlook_signed_out) &&
                     Bind(library, "argo_core_calendar_watched", &api.calendar_watched) &&
                     Bind(library, "argo_core_calendar_countdown", &api.calendar_countdown) &&
                     Bind(library, "argo_core_site_card_source", &api.site_card_source) &&
                     Bind(library, "argo_core_site_card", &api.site_card) &&
                     Bind(library, "argo_core_history_delete", &api.history_delete) &&
                     Bind(library, "argo_core_sidebar_folder_icons", &api.sidebar_folder_icons) &&
                     Bind(library, "argo_core_sidebar_set_folder_icon", &api.sidebar_set_folder_icon) &&
                     Bind(library, "argo_core_link_place", &api.link_place) &&
                     Bind(library, "argo_core_little_window_expired", &api.little_window_expired) &&
                     Bind(library, "argo_core_sidebar_export", &api.sidebar_export) &&
                     Bind(library, "argo_core_windows_collapsed_pinned", &api.windows_collapsed_pinned) &&
                     Bind(library, "argo_core_windows_set_collapsed_pinned", &api.windows_set_collapsed_pinned) &&
                     Bind(library, "argo_core_pinned_listed", &api.pinned_listed) &&
                     Bind(library, "argo_core_split_references", &api.split_references) &&
                     Bind(library, "argo_core_windows_little_size", &api.windows_little_size) &&
                     Bind(library, "argo_core_little_space", &api.little_space) &&
                     Bind(library, "argo_core_little_remember", &api.little_remember) &&
                     Bind(library, "argo_core_little_reload", &api.little_reload) &&
                     Bind(library, "argo_core_windows_set_little_size", &api.windows_set_little_size) &&
                     Bind(library, "argo_core_link_destination", &api.link_destination) &&
                     Bind(library, "argo_core_typed_space", &api.typed_space) &&
                     Bind(library, "argo_core_privacy_snapshot", &api.privacy_snapshot) &&
                     Bind(library, "argo_core_signin_lookalike", &api.signin_lookalike) &&
                     Bind(library, "argo_core_signin_watch", &api.signin_watch) &&
                     Bind(library, "argo_core_password_load", &api.password_load) &&
                     Bind(library, "argo_core_sidebar_move_space", &api.sidebar_move_space) &&
                     Bind(library, "argo_core_third_parties_on", &api.third_parties_on) &&
                     Bind(library, "argo_core_third_parties_held", &api.third_parties_held) &&
                     Bind(library, "argo_core_third_parties_released", &api.third_parties_released) &&
                     Bind(library, "argo_core_third_parties_script", &api.third_parties_script) &&
                     Bind(library, "argo_core_devtools_script", &api.devtools_script) &&
                     Bind(library, "argo_core_default_browser", &api.default_browser) &&
                     Bind(library, "argo_core_update_check", &api.update_check) &&
                     Bind(library, "argo_core_update_downloaded", &api.update_downloaded) &&
                     Bind(library, "argo_core_update_due", &api.update_due) &&
                     Bind(library, "argo_core_blank_window_look", &api.blank_window_look) &&
                     Bind(library, "argo_core_languages_clean", &api.languages_clean) &&
                     Bind(library, "argo_core_languages_summary", &api.languages_summary) &&
                     Bind(library, "argo_core_stronghold_look", &api.stronghold_look) &&
                     Bind(library, "argo_core_stronghold_shields", &api.stronghold_shields) &&
                     Bind(library, "argo_core_library_pages", &api.library_pages) &&
                     Bind(library, "argo_core_library_folders", &api.library_folders) &&
                     Bind(library, "argo_core_library_media", &api.library_media) &&
                     Bind(library, "argo_core_task_manager_rows", &api.task_manager_rows) &&
                     Bind(library, "argo_core_boosts_page", &api.boosts_page) &&
                     Bind(library, "argo_core_boosts_for_site", &api.boosts_for_site) &&
                     Bind(library, "argo_core_boosts_editor", &api.boosts_editor) &&
                     Bind(library, "argo_core_boosts_change", &api.boosts_change) &&
                     Bind(library, "argo_core_boosts_list", &api.boosts_list) &&
                     Bind(library, "argo_core_boost_zap", &api.boost_zap) &&
                     Bind(library, "argo_core_developer_subtitle", &api.developer_subtitle) &&
                     Bind(library, "argo_core_ask_script", &api.ask_script) &&
                     Bind(library, "argo_core_ask_can_offer", &api.ask_can_offer) &&
                     Bind(library, "argo_core_ask", &api.ask) &&
                     Bind(library, "argo_core_ask_model_request", &api.ask_model_request) &&
                     Bind(library, "argo_core_ask_model_answer", &api.ask_model_answer) &&
                     Bind(library, "argo_core_tidy_title_request", &api.tidy_title_request) &&
                     Bind(library, "argo_core_tidy_title_name", &api.tidy_title_name) &&
                     Bind(library, "argo_core_tidy_download_request", &api.tidy_download_request) &&
                     Bind(library, "argo_core_tidy_download_name", &api.tidy_download_name) &&
                     Bind(library, "argo_core_downloads_move", &api.downloads_move) &&
                     Bind(library, "argo_core_tidy_tabs_offers", &api.tidy_tabs_offers) &&
                     Bind(library, "argo_core_tidy_tabs_request", &api.tidy_tabs_request) &&
                     Bind(library, "argo_core_tidy_tabs_plan", &api.tidy_tabs_plan) &&
                     Bind(library, "argo_core_instant_links_request", &api.instant_links_request) &&
                     Bind(library, "argo_core_instant_links_plan", &api.instant_links_plan) &&
                     Bind(library, "argo_core_instant_links_page", &api.instant_links_page) &&
                     Bind(library, "argo_core_instant_links_script", &api.instant_links_script) &&
                     Bind(library, "argo_core_instant_links_results", &api.instant_links_results) &&
                     Bind(library, "argo_core_link_preview_may_open", &api.link_preview_may_open) &&
                     Bind(library, "argo_core_link_preview_hover_script", &api.link_preview_hover_script) &&
                     Bind(library, "argo_core_link_preview_kind", &api.link_preview_kind) &&
                     Bind(library, "argo_core_link_preview_target", &api.link_preview_target) &&
                     Bind(library, "argo_core_link_preview_request", &api.link_preview_request) &&
                     Bind(library, "argo_core_link_preview_fake", &api.link_preview_fake) &&
                     Bind(library, "argo_core_link_preview_card", &api.link_preview_card) &&
                     Bind(library, "argo_core_link_preview_page", &api.link_preview_page) &&
                     Bind(library, "argo_core_popup_blocks", &api.popup_blocks) &&
                     Bind(library, "argo_core_popups_menu", &api.popups_menu) &&
                     Bind(library, "argo_core_popups_open", &api.popups_open) &&
                     Bind(library, "argo_core_popups_opened", &api.popups_opened) &&
                     Bind(library, "argo_core_popups_allowed", &api.popups_allowed) &&
                     Bind(library, "argo_core_engine_settings_rows", &api.engine_settings_rows) &&
                     Bind(library, "argo_core_engine_setting", &api.engine_setting) &&
                     Bind(library, "argo_core_secure_dns_line", &api.secure_dns_line) &&
                     Bind(library, "argo_core_page_lens_allows", &api.page_lens_allows) &&
                     Bind(library, "argo_core_page_lens_place", &api.page_lens_place) &&
                     Bind(library, "argo_core_page_lens_key", &api.page_lens_key) &&
                     Bind(library, "argo_core_page_lens_capture", &api.page_lens_capture) &&
                     Bind(library, "argo_core_page_lens_metrics_script", &api.page_lens_metrics_script) &&
                     Bind(library, "argo_core_page_lens_page", &api.page_lens_page) &&
                     Bind(library, "argo_core_password_typed", &api.password_typed) &&
                     Bind(library, "argo_core_password_json", &api.password_json) &&
                     Bind(library, "argo_core_password_clear", &api.password_clear) &&
                     Bind(library, "argo_core_password_watch", &api.password_watch) &&
                     Bind(library, "argo_core_site_controls", &api.site_controls) &&
                     Bind(library, "argo_core_blocker_pause", &api.blocker_pause) &&
                     Bind(library, "argo_core_switcher_cards", &api.switcher_cards) &&
                     Bind(library, "argo_core_switcher_key", &api.switcher_key) &&
                     Bind(library, "argo_core_meeting_calendars", &api.meeting_calendars) &&
                     Bind(library, "argo_core_meeting_script", &api.meeting_script) &&
                     Bind(library, "argo_core_meeting_decide", &api.meeting_decide) &&
                     Bind(library, "argo_core_proof_allows", &api.proof_allows) &&
                     Bind(library, "argo_core_proof_on", &api.proof_on) &&
                     Bind(library, "argo_core_proof_automatic", &api.proof_automatic) &&
                     Bind(library, "argo_core_proof_page_script", &api.proof_page_script) &&
                     Bind(library, "argo_core_proof_request", &api.proof_request) &&
                     Bind(library, "argo_core_proof_reply", &api.proof_reply) &&
                     Bind(library, "argo_core_proof_learned", &api.proof_learned) &&
                     Bind(library, "argo_core_proof_command", &api.proof_command) &&
                     Bind(library, "argo_core_proof_notice", &api.proof_notice) &&
                     Bind(library, "argo_core_page_menu", &api.page_menu) &&
                     Bind(library, "argo_core_link_click", &api.link_click) &&
                     Bind(library, "argo_core_site_icon_file", &api.site_icon_file) &&
                     Bind(library, "argo_core_tab_icon_pick", &api.tab_icon_pick) &&
                     Bind(library, "argo_core_tab_icon_file", &api.tab_icon_file) &&
                     Bind(library, "argo_core_search_url", &api.search_url) &&
                     Bind(library, "argo_core_ask_permission", &api.ask_permission) &&
                     Bind(library, "argo_core_ask_media", &api.ask_media) &&
                     Bind(library, "argo_core_ask_sign_in", &api.ask_sign_in) &&
                     Bind(library, "argo_core_app_link", &api.app_link) &&
                     Bind(library, "argo_core_ask_app", &api.ask_app) &&
                     Bind(library, "argo_core_app_link_handed", &api.app_link_handed) &&
                     Bind(library, "argo_core_full_screen_notice", &api.full_screen_notice) &&
                     Bind(library, "argo_core_auto_picture_in_picture", &api.auto_picture_in_picture) &&
                     Bind(library, "argo_core_page_trouble", &api.page_trouble) &&
                     Bind(library, "argo_core_history_rows", &api.history_rows) &&
                     Bind(library, "argo_core_proof_desk", &api.proof_desk) &&
                     Bind(library, "argo_core_proof_desk_message", &api.proof_desk_message) &&
                     Bind(library, "argo_core_proof_instruction_page", &api.proof_instruction_page) &&
                     Bind(library, "argo_core_proof_instruction_token", &api.proof_instruction_token) &&
                     Bind(library, "argo_core_proof_instruction_script", &api.proof_instruction_script) &&
                     Bind(library, "argo_core_proof_instruction_speech", &api.proof_instruction_speech) &&
                     Bind(library, "argo_core_speak_key", &api.speak_key) &&
                     Bind(library, "argo_core_speak_hold_delay", &api.speak_hold_delay) &&
                     Bind(library, "argo_core_speak_allows", &api.speak_allows) &&
                     Bind(library, "argo_core_speak_script", &api.speak_script) &&
                     Bind(library, "argo_core_speak_target", &api.speak_target) &&
                     Bind(library, "argo_core_speak_tidy", &api.speak_tidy) &&
                     Bind(library, "argo_core_speak_piece", &api.speak_piece) &&
                     Bind(library, "argo_core_speak_outcome", &api.speak_outcome) &&
                     Bind(library, "argo_core_speak_message", &api.speak_message) &&
                     Bind(library, "argo_core_speak_settings_rows", &api.speak_settings_rows) &&
                     Bind(library, "argo_core_speak_page", &api.speak_page) &&
                     Bind(library, "argo_core_speak_show", &api.speak_show) &&
                     Bind(library, "argo_core_blocked_savings", &api.blocked_savings) &&
                     Bind(library, "argo_core_sidebar_set_tabs", &api.sidebar_set_tabs);
  if (!found) {
    state.status = "ArgoCore not loaded from " + PathToUtf8(path) + ": a function is missing";
    return;
  }
  if (api.abi() != kAbi) {
    state.status = "ArgoCore not loaded from " + PathToUtf8(path) + ": ABI " +
                   std::to_string(api.abi()) + ", expected " + std::to_string(kAbi);
    return;
  }
  // The library stays loaded for the life of the process.
  state.api = api;
  state.loaded = true;
  state.data_dir = data_dir;
  ReadSettings(state);
  const std::optional<std::string> history = ReadFile(data_dir / "history.json");
  api.history_load(history ? history->c_str() : nullptr);
  const std::optional<std::string> learned = ReadFile(data_dir / "commandbar.json");
  api.ranking_load(learned ? learned->c_str() : nullptr);
  const std::optional<std::string> archive = ReadFile(data_dir / "archive.json");
  api.archive_load(archive ? archive->c_str() : nullptr);
  // The shield's visit log; the first launch with it seeds it from history.
  const std::optional<std::string> visits = ReadFile(data_dir / "site-visits.json");
  const bool seeded = api.shield_load(visits ? visits->c_str() : nullptr) == 1;
  state.status = "ArgoCore " + Take(api, api.upstream()) + " (ABI " + std::to_string(kAbi) +
                 "), search engine " + state.engine_name;
  if (seeded) SaveSiteVisits(state);
  const std::optional<std::string> checks = ReadFile(data_dir / "password-checks.json");
  api.password_load(checks ? checks->c_str() : nullptr);
}

// "id\turl\ttitle" lines, as argo_core_sidebar_today_tabs returns them.
std::vector<SavedTab> ParseTabs(const std::string& text) {
  std::vector<SavedTab> tabs;
  std::istringstream lines(text);
  std::string line;
  while (std::getline(lines, line)) {
    const size_t first = line.find('\t');
    if (first == std::string::npos) continue;
    const size_t second = line.find('\t', first + 1);
    SavedTab tab;
    tab.id = line.substr(0, first);
    tab.url = line.substr(first + 1, second == std::string::npos ? std::string::npos : second - first - 1);
    if (second != std::string::npos) tab.title = line.substr(second + 1);
    if (!tab.url.empty()) tabs.push_back(std::move(tab));
  }
  return tabs;
}

// Writes `text` beside `path`, then moves it over `path`, so a crash never leaves
// half a file. Adds why it failed to `note`.
bool WriteAtomically(const std::filesystem::path& path, const std::string& text, std::string* note) {
  std::filesystem::path temporary = path;
  temporary += ".tmp";
  {
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    if (!out) {
      *note += ", can't open the .tmp file";
      return false;
    }
    out << text;
    if (!out.flush()) {
      *note += ", can't write the .tmp file";
      return false;
    }
  }
  std::error_code error;
  std::filesystem::rename(temporary, path, error);
  if (error) {
    *note += ", rename failed: " + error.message();
    std::filesystem::remove(temporary, error);
    return false;
  }
  return true;
}

std::vector<std::string> Split(const std::string& line, char separator) {
  std::vector<std::string> parts;
  size_t start = 0;
  while (true) {
    const size_t end = line.find(separator, start);
    parts.push_back(line.substr(start, end == std::string::npos ? std::string::npos : end - start));
    if (end == std::string::npos) return parts;
    start = end + 1;
  }
}

std::string OneLine(std::string text) {
  for (char& c : text)
    if (c == '\t' || c == '\n' || c == '\r') c = ' ';
  return text;
}

}  // namespace

const char* ArgoCoreLibraryName() {
#if defined(_WIN32)
  return "ArgoCoreC.dll";
#else
  return "libArgoCoreC.so";
#endif
}

void LoadArgoCore(const std::filesystem::path& folder,
                  const std::optional<std::string>& override_path,
                  const std::filesystem::path& data_dir) {
  State& state = Shared();
  std::call_once(state.once, [&] {
    Load(state, folder, override_path, data_dir);
    if (state.loaded) LoadBlocker(folder / "blocklist");
  });
}

namespace {

// Argo's own lists, settings.json and, with `lists`, the downloaded lists kept in
// the data folder, loaded into one blocker that replaces the one in use.
std::string Reload(State& state, bool lists) {
  std::lock_guard<std::mutex> lock(state.blocker_mutex);
  const std::filesystem::path& folder = state.blocklist_folder;
  const std::optional<std::string> domains = ReadFile(folder / "domains.txt");
  const std::optional<std::string> filters = ReadFile(folder / "filters.txt");
  if (!domains) {
    state.blocker = "blocker off: no list at " + PathToUtf8(folder / "domains.txt");
    state.blocking = false;
    return state.blocker;
  }
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  const std::string kept = lists ? PathToUtf8(BlockListFolder()) : std::string();
  state.blocker = "blocker: " + Take(state.api, state.api.blocker_load(
      domains->c_str(), filters ? filters->c_str() : "", settings ? settings->c_str() : nullptr, kept.c_str()));
  state.blocking = true;
  return state.blocker;
}

}  // namespace

std::string LoadBlocker(const std::filesystem::path& folder) {
  State& state = Shared();
  if (!state.loaded) return state.blocker;
  {
    std::lock_guard<std::mutex> lock(state.blocker_mutex);
    state.blocklist_folder = folder;
  }
  return Reload(state, false);
}

std::string ReloadBlockerWithLists() {
  State& state = Shared();
  if (!state.loaded) return BlockerStatus();
  return Reload(state, true);
}

std::string BlockerStatus() {
  State& state = Shared();
  std::lock_guard<std::mutex> lock(state.blocker_mutex);
  return state.blocker;
}

std::string PageFilterScript(const std::string& url) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.page_filter(url.c_str()));
}

std::string KeepBlockedSavings(const std::map<int, int>& stopped) {
  const State& state = Shared();
  if (!state.loaded || state.data_dir.empty()) return std::string();
  const std::filesystem::path file = state.data_dir / "blocking-savings.json";
  std::string counts;
  for (const auto& [type, count] : stopped) counts += std::to_string(type) + "=" + std::to_string(count) + " ";
  const std::optional<std::string> saved = ReadFile(file);
  const std::string answer = Take(state.api, state.api.blocked_savings(saved ? saved->c_str() : nullptr, counts.c_str(),
                                                                       static_cast<double>(std::time(nullptr))));
  const size_t end = answer.find('\n');
  if (end == std::string::npos) return answer;
  std::string note;
  if (end + 1 < answer.size()) WriteAtomically(file, answer.substr(end + 1), &note);
  return answer.substr(0, end);
}

std::filesystem::path DataFolder() { return Shared().data_dir; }

std::filesystem::path BlockListFolder() { return Shared().data_dir / "Blocklists"; }

std::vector<std::string> BlockListsDue(ListsDue when) {
  State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  const std::string folder = PathToUtf8(BlockListFolder());
  std::vector<std::string> due;
  for (std::string& address : Split(Take(state.api, state.api.block_lists_due(
           settings ? settings->c_str() : nullptr, folder.c_str(), static_cast<int>(when))), '\n')) {
    if (!address.empty()) due.push_back(std::move(address));
  }
  return due;
}

std::string StoreBlockList(const std::string& address, const std::string& text) {
  State& state = Shared();
  if (!state.loaded) return "not kept: ArgoCore isn't loaded";
  const std::string folder = PathToUtf8(BlockListFolder());
  return Take(state.api, state.api.block_list_store(folder.c_str(), address.c_str(), text.c_str()));
}

bool HttpsOnly() { return Shared().https_only; }

bool BlockCookieBanners() { return Shared().block_cookie_banners; }

std::string CookieBannerScript() { return Shared().cookie_banner_script; }

Verdict BlockVerdict(const std::string& url, const std::string& page, const char* type) {
  const State& state = Shared();
  if (!state.loaded || !state.blocking) return Verdict::kAllow;
  switch (state.api.blocker_verdict(url.c_str(), page.c_str(), type)) {
    case 1: return Verdict::kDomain;
    case 2: return Verdict::kFilter;
    default: return Verdict::kAllow;
  }
}

bool ArgoCoreLoaded() { return Shared().loaded; }

std::string ArgoCoreStatus() { return Shared().status; }

SearchEngine SettingsSearchEngine() { return Shared().engine; }

std::string NavigationForTyped(std::string_view typed) {
  const State& state = Shared();
  if (!state.loaded) return NavigationFor(typed, state.engine);
  const std::string text(typed);
  return Take(state.api, state.api.navigation_for(text.c_str(), EngineName(state).c_str()));
}

std::optional<size_t> CloseSuccessorIndex(size_t closing, std::optional<size_t> previous,
                                          size_t count) {
  const State& state = Shared();
  if (!state.loaded) {
    std::vector<size_t> list;
    for (size_t i = 0; i < count; ++i) list.push_back(i);
    return CloseSuccessor<size_t>(closing, previous, list);
  }
  const std::ptrdiff_t next = state.api.close_successor(
      static_cast<std::ptrdiff_t>(closing),
      previous ? static_cast<std::ptrdiff_t>(*previous) : -1, static_cast<std::ptrdiff_t>(count));
  if (next < 0) return std::nullopt;
  return static_cast<size_t>(next);
}

namespace {

// argo_core_shortcut_target's answer, or `fallback`'s without ArgoCore.
std::optional<size_t> ShortcutTarget(int kind, int number, size_t index, size_t count,
                                     const std::optional<size_t>& fallback) {
  const State& state = Shared();
  if (!state.loaded) return fallback;
  const std::ptrdiff_t target = state.api.shortcut_target(kind, number, static_cast<std::ptrdiff_t>(index),
                                                          static_cast<std::ptrdiff_t>(count));
  if (target < 0 || static_cast<size_t>(target) >= count) return std::nullopt;
  return static_cast<size_t>(target);
}

}  // namespace

std::optional<size_t> NumberedTabIndex(int number, size_t count) {
  return ShortcutTarget(0, number, 0, count, NumberedTab(number, count));
}

std::optional<size_t> NumberedSpaceIndex(int number, size_t count) {
  return ShortcutTarget(1, number, 0, count, NumberedSpace(number, count));
}

std::optional<size_t> SteppedSpaceIndex(int step, size_t index, size_t count) {
  return ShortcutTarget(2, step, index, count, SteppedSpace(step, index, count));
}

std::optional<size_t> RecentTabIndex(const std::vector<RecentTab>& tabs, size_t current, int step) {
  const State& state = Shared();
  if (!state.loaded) return RecentTabFor(tabs, current, step);
  std::string rows;
  for (size_t i = 0; i < tabs.size(); ++i) {
    if (i) rows += '\n';
    const long long age = tabs[i].age < 0 ? -1 : static_cast<long long>(tabs[i].age * 1000);
    rows += std::to_string(age) + '\t' + std::to_string(tabs[i].split) + '\t' + (tabs[i].pinned ? "1" : "0") + '\t' +
            (tabs[i].loaded ? "1" : "0");
  }
  const std::ptrdiff_t target = state.api.recent_tab(rows.c_str(), static_cast<std::ptrdiff_t>(current), step);
  if (target < 0 || static_cast<size_t>(target) >= tabs.size()) return std::nullopt;
  return static_cast<size_t>(target);
}

namespace {
std::string RecentRows(const std::vector<RecentTab>& tabs) {
  std::string rows;
  for (size_t i = 0; i < tabs.size(); ++i) {
    if (i) rows += '\n';
    const long long age = tabs[i].age < 0 ? -1 : static_cast<long long>(tabs[i].age * 1000);
    rows += std::to_string(age) + '\t' + std::to_string(tabs[i].split) + '\t' + (tabs[i].pinned ? "1" : "0") + '\t' +
            (tabs[i].loaded ? "1" : "0");
  }
  return rows;
}
}  // namespace

std::vector<size_t> SwitcherCards(const std::vector<RecentTab>& tabs, size_t current) {
  std::vector<size_t> cards;
  const State& state = Shared();
  if (!state.loaded) return cards;
  const std::string text =
      Take(state.api, state.api.switcher_cards(RecentRows(tabs).c_str(), static_cast<std::ptrdiff_t>(current)));
  for (const std::string& part : Split(text, ',')) {
    if (part.empty()) continue;
    const long long at = std::atoll(part.c_str());
    if (at >= 0 && static_cast<size_t>(at) < tabs.size()) cards.push_back(static_cast<size_t>(at));
  }
  return cards;
}

int SwitcherKey(int code, bool shift) {
  const State& state = Shared();
  if (!state.loaded) return code == 0x1B ? 3 : code == 0x0D ? 2 : 0;
  return state.api.switcher_key(code, shift ? 1 : 0);
}

std::optional<LookoutStart> LookoutRest(const std::string& page, const std::string& link, const LookoutPC& pc) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;  // Lookout decides only in ArgoCore
  const int flags = (pc.incognito ? 1 : 0) | (pc.battery_saver ? 2 : 0) | (pc.metered ? 4 : 0);
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  const std::vector<std::string> parts =
      Split(Take(state.api, state.api.lookout_rest(settings, page.c_str(), link.c_str(), flags, pc.memory_load)), '\t');
  if (parts.size() != 2 || parts[0].empty()) return std::nullopt;
  return LookoutStart{parts[0], std::atoi(parts[1].c_str())};
}

std::optional<LookoutStart> LookoutPress(const std::string& page, const std::string& link, const LookoutPC& pc) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  const int flags = (pc.incognito ? 1 : 0) | (pc.battery_saver ? 2 : 0) | (pc.metered ? 4 : 0);
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  const std::vector<std::string> parts =
      Split(Take(state.api, state.api.lookout_press(settings, page.c_str(), link.c_str(), flags, pc.memory_load)), '\t');
  if (parts.size() != 2 || parts[0].empty()) return std::nullopt;
  return LookoutStart{parts[0], std::atoi(parts[1].c_str())};
}

std::optional<LookoutAheadPage> LookoutAhead(const std::string& typed, const std::string& row_kind,
                                             const std::string& row_url, const LookoutPC& pc) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  const int flags = (pc.incognito ? 1 : 0) | (pc.battery_saver ? 2 : 0) | (pc.metered ? 4 : 0);
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  const std::vector<std::string> parts = Split(
      Take(state.api, state.api.lookout_ahead(settings, typed.c_str(), row_kind.c_str(), row_url.c_str(), flags,
                                              pc.memory_load)),
      '\t');
  if (parts.size() != 2 || parts[0].empty()) return std::nullopt;
  return LookoutAheadPage{parts[0], std::atoi(parts[1].c_str())};
}

bool PeekOpens(const std::string& url, const std::string& page, int click) {
  const State& state = Shared();
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  return state.loaded && state.api.peek_opens(settings, url.c_str(), page.c_str(), click) != 0;
}

PeekCard PeekCardIn(int width, int height) {
  const State& state = Shared();
  PeekCard card{0, 0, width, height};
  if (!state.loaded) return card;
  const std::vector<std::string> parts = Split(Take(state.api, state.api.peek_card(width, height)), '\t');
  if (parts.size() == 4) {
    card = {std::atoi(parts[0].c_str()), std::atoi(parts[1].c_str()), std::atoi(parts[2].c_str()), std::atoi(parts[3].c_str())};
  }
  return card;
}

SleepPass TabSleepPass(const std::vector<SleepPage>& pages, int memory_load, double since_sweep, double test_after) {
  const State& state = Shared();
  SleepPass pass;
  if (!state.loaded) return pass;
  std::string lines;
  for (const SleepPage& page : pages) {
    lines += (lines.empty() ? "" : "\n") + std::to_string(page.hidden) + "\t" + page.flags + "\t" + OneLine(page.url);
  }
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  std::istringstream in(Take(state.api, state.api.tab_sleep(settings, lines.c_str(), memory_load, since_sweep, test_after)));
  std::string line;
  std::getline(in, line);
  pass.swept = line == "1";
  while (std::getline(in, line)) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() != 2) continue;
    const size_t index = std::strtoul(parts[0].c_str(), nullptr, 10);
    if (index < pages.size()) pass.asked.push_back({index, parts[1]});
  }
  return pass;
}

std::string TabSleepProbe(const std::string& mark, int frame) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.tab_sleep_probe(mark.c_str(), frame)) : std::string();
}

std::string TabSleepRefusal(const std::string& metrics) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.tab_sleep_refusal(metrics.c_str())) : std::string("no reply");
}

bool KeepsActive(const std::string& url) {
  const State& state = Shared();
  return state.loaded && state.api.keeps_active(state.settings_text ? state.settings_text->c_str() : nullptr, url.c_str()) != 0;
}

std::string LookoutPlanWith(const std::string& plan, const std::string& kind, const std::string& url, int limit) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.lookout_plan(plan.c_str(), kind.c_str(), url.c_str(), limit));
}

std::string LookoutScript(const std::string& plan, const std::string& attribute) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.lookout_script(plan.c_str(), attribute.c_str()));
}

bool LookoutOn(const std::string& page) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  return state.api.lookout_site_on(settings, page.c_str()) == 1;
}

std::vector<SavedTab> LoadTodayTabs(const std::string& space) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  if (!json) return {};
  return ParseTabs(Take(state.api, state.api.sidebar_today_tabs(json->c_str(), space.c_str())));
}

namespace {

// The spaces that are dark now, by id, and the Blank Window as "blank": {sidebar, shown, ink, secondary, divider}.
std::map<std::string, std::vector<std::string>> DarkLooks(const State& state, const char* json) {
  std::map<std::string, std::vector<std::string>> looks;
  for (const std::string& line : Split(Take(state.api, state.api.dark_spaces(json, state.system_dark ? 1 : 0)), '\n')) {
    std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() != 6) continue;
    const std::string id = parts[0];
    parts.erase(parts.begin());
    looks[id] = std::move(parts);
  }
  return looks;
}

}  // namespace

void SetSystemDark(bool dark) { Shared().system_dark = dark; }
bool SystemDark() { return Shared().system_dark; }

std::vector<SpaceInfo> LoadSpaces() {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  std::vector<SpaceInfo> spaces;
  const auto dark = DarkLooks(state, json ? json->c_str() : nullptr);
  for (const std::string& line :
       Split(Take(state.api, state.api.sidebar_spaces(json ? json->c_str() : nullptr)), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() < 2 || parts[0].empty()) continue;
    SpaceInfo space{parts[0], parts[1]};
    if (parts.size() >= 6) {
      space.emoji = parts[2];
      space.sidebar = parts[3];
      space.shown = parts[4];
      space.swatch = std::atoi(parts[5].c_str());
    }
    if (parts.size() >= 7) space.engine = parts[6];
    if (parts.size() >= 8) space.profile = parts[7];
    if (parts.size() >= 11) {
      space.symbol = parts[8];
      space.glyph = parts[9];
      space.picture = parts[10] == "1";
    }
    if (const auto look = dark.find(space.id); look != dark.end()) {
      space.dark = true;
      space.sidebar = look->second[0];
      space.shown = look->second[1];
      space.ink = look->second[2];
      space.secondary = look->second[3];
      space.divider = look->second[4];
    }
    spaces.push_back(std::move(space));
  }
  return spaces;
}

namespace {

// Writes what `change` makes of sidebar.json (a fresh one when there's none).
bool ChangeSidebar(State& state, const std::function<char*(const char*)>& change) {
  const std::filesystem::path path = state.data_dir / "sidebar.json";
  const std::optional<std::string> json = ReadFile(path);
  const std::string written = Take(state.api, change(json ? json->c_str() : nullptr));
  std::string note;
  return !written.empty() && WriteAtomically(path, written, &note);
}

void SaveArchive(State& state) {
  std::string note;
  if (!WriteAtomically(state.data_dir / "archive.json", Take(state.api, state.api.archive_json()), &note)) {
    state.last_save = "archive.json" + note;
  }
}

bool SharingOn(const State& state) {
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  return state.api.settings_shared_favorites(settings ? settings->c_str() : nullptr) != 0;
}

// sidebar.json shaped for the setting, as the Mac does after a change that can need it.
bool Shape(State& state, bool on) {
  return ChangeSidebar(state, [&](const char* json) { return state.api.sidebar_share_favorites(json, on ? 1 : 0); });
}

}  // namespace

bool SharedFavoritesOn() {
  const State& state = Shared();
  return state.loaded && SharingOn(state);
}

bool SetSharedFavorites(bool on) {
  State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path path = state.data_dir / "settings.json";
  const std::optional<std::string> settings = ReadFile(path);
  const std::string written =
      Take(state.api, state.api.settings_set_shared_favorites(settings ? settings->c_str() : nullptr, on ? 1 : 0));
  std::string note;
  if (written.empty() || !WriteAtomically(path, written, &note)) return false;
  return Shape(state, on);
}

bool ShapeFavorites() {
  State& state = Shared();
  if (!state.loaded) return false;
  std::error_code error;
  if (!std::filesystem::exists(state.data_dir / "sidebar.json", error)) return true;
  return Shape(state, SharingOn(state));
}

bool EnsureSidebar() {
  State& state = Shared();
  if (!state.loaded) return false;
  std::error_code error;
  if (std::filesystem::exists(state.data_dir / "sidebar.json", error)) return true;
  // A fresh sidebar, written once: until then each read makes up new ids.
  return ChangeSidebar(state, [&](const char* json) { return state.api.sidebar_set_tabs(json, "", ""); });
}

std::string AddSpace() {
  State& state = Shared();
  if (!state.loaded) return {};
  if (!ChangeSidebar(state, [&](const char* json) { return state.api.sidebar_add_space(json); })) return {};
  // With shared favorites on, the new space shows its profile's list (SidebarStore.addSpace).
  if (SharingOn(state)) Shape(state, true);
  const std::vector<SpaceInfo> spaces = LoadSpaces();
  return spaces.empty() ? std::string() : spaces.back().id;
}

bool MoveSpace(const std::string& space, int index) {
  State& state = Shared();
  if (!state.loaded) return false;
  return ChangeSidebar(state, [&](const char* json) {
    return state.api.sidebar_move_space(json, space.c_str(), index);
  });
}

bool RenameSpace(const std::string& space, const std::string& title) {
  State& state = Shared();
  if (!state.loaded) return false;
  return ChangeSidebar(state, [&](const char* json) {
    return state.api.sidebar_rename_space(json, space.c_str(), title.c_str());
  });
}

bool StyleSpace(const std::string& space, const std::string& emoji, int swatch) {
  State& state = Shared();
  if (!state.loaded) return false;
  return ChangeSidebar(state, [&](const char* json) {
    return state.api.sidebar_style_space(json, space.c_str(), emoji.c_str(), swatch);
  });
}

std::string SpaceThemeState(const std::string& space) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  return json ? Take(state.api, state.api.space_theme(json->c_str(), space.c_str())) : std::string();
}

bool ChangeSpaceTheme(const std::string& space, const std::string& key, const std::string& value) {
  State& state = Shared();
  if (!state.loaded) return false;
  return ChangeSidebar(state, [&](const char* json) {
    return state.api.sidebar_space_theme(json, space.c_str(), key.c_str(), value.c_str());
  });
}

bool WelcomeDue() {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  const std::optional<std::string> sidebar = ReadFile(state.data_dir / "sidebar.json");
  return state.api.welcome_due(settings ? settings->c_str() : nullptr, sidebar ? sidebar->c_str() : nullptr) != 0;
}

std::string WelcomeState(const std::vector<ImportSource>& browsers, bool offers_default) {
  const State& state = Shared();
  if (!state.loaded) return {};
  std::string lines;
  for (const ImportSource& browser : browsers) lines += browser.name + '\t' + std::to_string(browser.profiles.size()) + '\n';
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  return Take(state.api, state.api.welcome_state(settings ? settings->c_str() : nullptr, lines.c_str(), offers_default ? 1 : 0));
}

bool WelcomeMayChange(const std::string& key, const std::string& value) {
  const State& state = Shared();
  return state.loaded && state.api.welcome_may_change(key.c_str(), value.c_str()) != 0;
}

std::string WelcomeImported(int bookmarks, int tabs, const std::string& browser) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.welcome_imported(bookmarks, tabs, browser.c_str())) : std::string();
}

std::vector<WelcomeSite> WelcomeSites(const ImportSource& source) {
  const State& state = Shared();
  std::vector<WelcomeSite> sites;
  if (!state.loaded) return sites;
  // Arc's and Zen's favorites come over themselves.
  if (source.has_spaces()) return sites;
  std::string visited;
  for (const ImportSource::Profile& profile : source.profiles) {
    const std::string rows =
        source.kind == ImportSource::Kind::kFirefox
            ? QueryCopy(profile.folder / "places.sqlite",
                                   "SELECT url, title, visit_count FROM moz_places WHERE hidden = 0 AND visit_count > 0 "
                                   "ORDER BY frecency DESC LIMIT 400")
                       : QueryCopy(profile.folder / "History",
                                   "SELECT url, title, visit_count FROM urls WHERE hidden = 0 ORDER BY visit_count DESC LIMIT 400");
    if (!rows.empty()) visited += (visited.empty() ? "" : "\x1E") + rows;
  }
  for (const std::string& line : Split(Take(state.api, state.api.welcome_sites(visited.c_str())), '\n')) {
    if (const std::vector<std::string> parts = Split(line, '\t'); parts.size() == 3) {
      sites.push_back({parts[0], parts[1], parts[2] == "1"});
    }
  }
  return sites;
}

bool AddWelcomeFavorites(const std::string& space, const std::string& picked, const std::vector<WelcomeSite>& offered) {
  State& state = Shared();
  if (!state.loaded) return false;
  std::string lines;
  for (const WelcomeSite& site : offered) lines += site.name + '\t' + site.url + '\n';
  if (!ChangeSidebar(state, [&](const char* json) {
        return state.api.sidebar_welcome_favorites(json, space.c_str(), picked.c_str(), lines.c_str());
      })) {
    return false;
  }
  if (SharingOn(state)) Shape(state, true);
  return true;
}

bool SetSpaceEngine(const std::string& space, const std::string& engine) {
  State& state = Shared();
  if (!state.loaded) return false;
  return ChangeSidebar(state, [&](const char* json) {
    return state.api.sidebar_space_engine(json, space.c_str(), engine.c_str());
  });
}

std::vector<ProfileInfo> LoadProfiles() {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  std::vector<ProfileInfo> profiles;
  for (const std::string& line :
       Split(Take(state.api, state.api.sidebar_profiles(json ? json->c_str() : nullptr)), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() >= 3) profiles.push_back({parts[0], parts[1], parts[2]});
  }
  return profiles;
}

bool SetSpaceProfile(const std::string& space, const std::string& profile, const std::string& new_name) {
  State& state = Shared();
  if (!state.loaded) return false;
  if (!ChangeSidebar(state, [&](const char* json) {
        return state.api.sidebar_space_profile(json, space.c_str(), profile.c_str(), new_name.c_str());
      })) {
    return false;
  }
  // Favorites belong to the profile: with sharing on, the space shows its new profile's list.
  if (SharingOn(state)) Shape(state, true);
  return true;
}

void UseSpaceEngine(const std::string& engine) { Shared().space_engine = engine; }

std::string SearchEngineName() { return EngineName(Shared()); }

std::vector<DueTab> AutoArchiveDue(const std::vector<std::string>& selected) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  if (!json) return {};
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  std::string shown;
  for (const std::string& id : selected) shown += id + '\n';
  std::vector<DueTab> due;
  for (const std::string& line : Split(Take(state.api, state.api.auto_archive_due(
           json->c_str(), settings ? settings->c_str() : nullptr, shown.c_str(), 0)), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() >= 4 && !parts[1].empty()) due.push_back({parts[0], parts[1], parts[2], parts[3]});
  }
  return due;
}

std::string AutoArchiveNotice(int count) {
  const State& state = Shared();
  if (!state.loaded || count <= 0) return std::string();
  return Take(state.api, state.api.auto_archive_notice(count));
}

bool RemoveFromSidebar(const std::vector<std::string>& ids) {
  State& state = Shared();
  if (!state.loaded || ids.empty()) return false;
  std::string lines;
  for (const std::string& id : ids) lines += id + '\n';
  return ChangeSidebar(state, [&](const char* json) { return state.api.sidebar_remove(json, lines.c_str()); });
}

std::set<std::string> LoadExpandedFolders() {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "windows.json");
  std::set<std::string> open;
  for (const std::string& id : Split(Take(state.api, state.api.windows_expanded_folders(json ? json->c_str() : nullptr)), '\n')) {
    if (!id.empty()) open.insert(id);
  }
  return open;
}

bool SaveExpandedFolders(const std::set<std::string>& open) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path path = state.data_dir / "windows.json";
  const std::optional<std::string> json = ReadFile(path);
  std::string ids;
  for (const std::string& id : open) ids += id + '\n';
  const std::string written =
      Take(state.api, state.api.windows_set_expanded_folders(json ? json->c_str() : nullptr, ids.c_str()));
  std::string note;
  return !written.empty() && WriteAtomically(path, written, &note);
}

std::optional<std::pair<std::string, std::string>> SplitReferences(const std::vector<SplitPane>& panes) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  std::string lines;
  for (const SplitPane& pane : panes) lines += OneLine(pane.name) + '\t' + OneLine(pane.title) + '\t' + OneLine(pane.url) + '\n';
  const std::string answer = Take(state.api, state.api.split_references(lines.c_str()));
  const size_t newline = answer.find('\n');
  if (answer.empty() || newline == std::string::npos) return std::nullopt;
  return std::make_pair(answer.substr(0, newline), answer.substr(newline + 1));
}

std::optional<PinnedHomePage> PinnedHome(const std::string& item) {
  const State& state = Shared();
  if (!state.loaded || item.empty()) return std::nullopt;
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  if (!json) return std::nullopt;
  const std::string line = Take(state.api, state.api.sidebar_pinned_home(json->c_str(), item.c_str()));
  const size_t tab = line.find('\t');
  if (line.empty() || tab == std::string::npos || tab == 0) return std::nullopt;
  return PinnedHomePage{line.substr(0, tab), line.substr(tab + 1)};
}

bool SetPinnedHome(const std::string& item, const std::string* typed) {
  State& state = Shared();
  if (!state.loaded || item.empty()) return false;
  return ChangeSidebar(state, [&](const char* json) {
    return state.api.sidebar_set_pinned_home(json, item.c_str(), typed ? typed->c_str() : nullptr);
  });
}

std::map<std::string, FolderIcon> FolderIcons() {
  const State& state = Shared();
  std::map<std::string, FolderIcon> icons;
  if (!state.loaded) return icons;
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  for (const std::string& line : Split(Take(state.api, state.api.sidebar_folder_icons(json ? json->c_str() : nullptr)), '\n')) {
    if (const std::vector<std::string> parts = Split(line, '\t'); parts.size() == 3) icons[parts[0]] = {parts[1], parts[2]};
  }
  return icons;
}

bool SetFolderIcon(const std::string& folder, const std::string& symbol) {
  State& state = Shared();
  if (!state.loaded) return false;
  return ChangeSidebar(state, [&](const char* json) {
    return state.api.sidebar_set_folder_icon(json, folder.c_str(), symbol.c_str());
  });
}

std::set<std::string> LoadCollapsedPinned() {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "windows.json");
  std::set<std::string> spaces;
  for (const std::string& id : Split(Take(state.api, state.api.windows_collapsed_pinned(json ? json->c_str() : nullptr)), '\n')) {
    if (!id.empty()) spaces.insert(id);
  }
  return spaces;
}

bool SaveCollapsedPinned(const std::set<std::string>& spaces) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path path = state.data_dir / "windows.json";
  const std::optional<std::string> json = ReadFile(path);
  std::string ids;
  for (const std::string& id : spaces) ids += id + '\n';
  const std::string written =
      Take(state.api, state.api.windows_set_collapsed_pinned(json ? json->c_str() : nullptr, ids.c_str()));
  std::string note;
  return !written.empty() && WriteAtomically(path, written, &note);
}

std::optional<std::pair<int, int>> LoadLittleSize() {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  const std::optional<std::string> json = ReadFile(state.data_dir / "windows.json");
  const std::vector<std::string> parts =
      Split(Take(state.api, state.api.windows_little_size(json ? json->c_str() : nullptr)), '\t');
  if (parts.size() != 2) return std::nullopt;
  const int width = std::atoi(parts[0].c_str()), height = std::atoi(parts[1].c_str());
  if (width <= 0 || height <= 0) return std::nullopt;
  return std::make_pair(width, height);
}

namespace {

long long Now() { return static_cast<long long>(std::time(nullptr)); }

std::string Utf8Path(const std::filesystem::path& path) {
  const std::u8string text = path.u8string();
  return std::string(text.begin(), text.end());
}

// `ask` of sidebar.json; empty without ArgoCore or the file.
std::string AskSidebar(const std::function<char*(const char*)>& ask) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  return json ? Take(state.api, ask(json->c_str())) : std::string();
}

}  // namespace

std::vector<LiveFolderInfo> LoadLiveFolders(const std::string& space) {
  const State& state = Shared();
  std::vector<LiveFolderInfo> folders;
  for (const std::string& line :
       Split(AskSidebar([&](const char* json) { return state.api.live_folders(json, space.c_str(), Now()); }), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() >= 3) folders.push_back({parts[0], parts[1] == "1", parts[2]});
  }
  return folders;
}

std::string LiveServices(const std::filesystem::path& plugins) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.live_services(Utf8Path(plugins).c_str())) : std::string();
}

LiveRun LiveRefresh(const std::string& folder, const std::filesystem::path& plugins, const std::string& mark) {
  const State& state = Shared();
  const std::string said = AskSidebar([&](const char* json) {
    return state.api.live_refresh(json, folder.c_str(), Utf8Path(plugins).c_str(), mark.c_str());
  });
  const size_t line = said.find('\n');
  return line == std::string::npos ? LiveRun() : LiveRun{said.substr(line + 1), said.substr(0, line)};
}

bool LivePermits(const std::string& folder, const std::string& ask, std::string& url, std::vector<std::string>& headers) {
  const State& state = Shared();
  std::vector<std::string> lines = Split(AskSidebar([&](const char* json) {
    return state.api.live_permits(json, folder.c_str(), ask.c_str(), url.c_str());
  }), '\n');
  if (lines.size() < 2 || lines[0] != "ok") return false;
  url = lines[1];
  headers.assign(lines.begin() + 2, lines.end());
  return true;
}

bool ApplyLiveRefresh(const std::string& folder, const std::string& context, const std::string& answer) {
  State& state = Shared();
  return state.loaded && ChangeSidebar(state, [&](const char* json) {
    return state.api.live_apply(json, folder.c_str(), context.c_str(), answer.c_str(), Now());
  });
}

bool ExpireLiveTabs(const std::string& space, const std::vector<std::string>& open) {
  State& state = Shared();
  std::string ids;
  for (const std::string& id : open) ids += id + '\n';
  return state.loaded && ChangeSidebar(state, [&](const char* json) {
    return state.api.live_expire(json, space.c_str(), ids.c_str(), Now());
  });
}

std::string LiveAddScript(const std::filesystem::path& plugins, const std::string& service, const std::string& address,
                          const std::string& mark) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.live_add_script(Utf8Path(plugins).c_str(), service.c_str(),
                                                                  address.c_str(), mark.c_str()))
                      : std::string();
}

std::string AddLiveFolder(const std::string& space, const std::filesystem::path& plugins, const std::string& service,
                          const std::string& answer, std::string* error) {
  State& state = Shared();
  std::string id;
  const std::string said = AskSidebar([&](const char* json) {
    return state.api.live_add(json, space.c_str(), Utf8Path(plugins).c_str(), service.c_str(), answer.c_str());
  });
  const size_t line = said.find('\n');
  if (line != std::string::npos) id = said.substr(0, line);
  std::string note;
  if (id.empty() || !WriteAtomically(state.data_dir / "sidebar.json", said.substr(line + 1), &note)) {
    if (error) *error = id.empty() && line != std::string::npos ? said.substr(1) : "The folder couldn\xE2\x80\x99t be added.";
    return {};
  }
  return id;
}

std::string LiveFolderState(const std::string& folder) {
  const State& state = Shared();
  return AskSidebar([&](const char* json) { return state.api.live_state(json, folder.c_str(), Now()); });
}

bool ChangeLiveFolder(const std::string& folder, const std::string& key, const std::string& value) {
  State& state = Shared();
  return state.loaded && ChangeSidebar(state, [&](const char* json) {
    return state.api.live_change(json, folder.c_str(), key.c_str(), value.c_str());
  });
}

bool StartAgents(const std::string& command, const std::string& pipe, AgentsCall call) {
  const State& state = Shared();
  if (!state.loaded) return false;
  state.api.agents_start(PathToUtf8(state.data_dir).c_str(), command.c_str(), pipe.c_str(), call);
  return true;
}

void AgentConnected(long long client, const std::string& signer, const std::string& via) {
  if (const State& state = Shared(); state.loaded) state.api.agents_connected(client, signer.c_str(), via.c_str());
}

void AgentSaid(long long client, const std::string& line) {
  if (const State& state = Shared(); state.loaded) state.api.agents_received(client, line.c_str());
}

void AgentLeft(long long client) {
  if (const State& state = Shared(); state.loaded) state.api.agents_disconnected(client);
}

void AnswerAgents(long long id, bool ok, const std::string& json) {
  if (const State& state = Shared(); state.loaded) state.api.agents_answer(id, ok ? 1 : 0, json.c_str());
}

void AgentsPageEvent(long long page, const std::string& method, const std::string& params) {
  if (const State& state = Shared(); state.loaded) state.api.agents_event(page, method.c_str(), params.c_str());
}

void ChangeAgents(const std::string& key, const std::string& value) {
  if (const State& state = Shared(); state.loaded) state.api.agents_change(key.c_str(), value.c_str());
}

std::string ShortcutLines(const std::string& shell) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "shortcuts.json");
  return Take(state.api, state.api.shortcuts(shell.c_str(), json ? json->c_str() : nullptr));
}

std::string ShortcutsState(const std::string& shell, const std::string& note) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "shortcuts.json");
  return Take(state.api, state.api.shortcuts_state(shell.c_str(), json ? json->c_str() : nullptr, note.c_str()));
}

bool ChangeShortcuts(const std::string& shell, const std::string& key, const std::string& value, std::string* note) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path path = state.data_dir / "shortcuts.json";
  const std::optional<std::string> json = ReadFile(path);
  const std::string answer = Take(state.api, state.api.shortcuts_change(shell.c_str(), json ? json->c_str() : nullptr,
                                                                       key.c_str(), value.c_str()));
  const size_t end = answer.find('\n');
  *note = answer.substr(0, end);
  if (end == std::string::npos || end + 1 >= answer.size()) return false;
  std::string failure;
  if (WriteAtomically(path, answer.substr(end + 1), &failure)) return true;
  *note = "The shortcuts could not be saved.";
  return false;
}

DownloadPlace DownloadPlaceOf(const std::string& profile) {
  const State& state = Shared();
  DownloadPlace place;
  if (!state.loaded) return place;
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  const std::string answer = Take(state.api, state.api.download_location(settings, profile.c_str()));
  place.ask = !answer.empty() && answer[0] == '1';
  if (answer.size() > 2) place.folder = answer.substr(2);
  return place;
}

std::optional<DocumentApp> NewDocumentOf(const std::string& profile) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  const std::vector<std::string> parts = Split(Take(state.api, state.api.new_document(settings, profile.c_str())), '\t');
  if (parts.size() < 3) return std::nullopt;
  return DocumentApp{parts[0], parts[1], parts[2]};
}

std::optional<PageQuestion> QuitQuestion(bool downloads_running) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  const std::vector<std::string> parts = Split(Take(state.api, state.api.quit_question(settings, downloads_running ? 1 : 0)), '\t');
  if (parts.size() < 4) return std::nullopt;
  return PageQuestion{parts[0], parts[1], parts[2], parts[3]};
}

bool SettingOn(const std::string& key) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  return Take(state.api, state.api.setting_value(settings, key.c_str())) == "1";
}

std::string BlockListsState(const std::string& note, bool busy) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  return Take(state.api, state.api.block_lists_state(settings ? settings->c_str() : nullptr, PathToUtf8(BlockListFolder()).c_str(),
                                                     note.c_str(), busy ? 1 : 0));
}

bool ChangeBlockLists(const std::string& key, const std::string& value, std::string* note) {
  State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path path = state.data_dir / "settings.json";
  const std::optional<std::string> settings = ReadFile(path);
  const std::string answer = Take(state.api, state.api.block_lists_change(settings ? settings->c_str() : nullptr,
                                                                         PathToUtf8(BlockListFolder()).c_str(), key.c_str(), value.c_str()));
  const size_t end = answer.find('\n');
  *note = answer.substr(0, end);
  if (end == std::string::npos || end + 1 >= answer.size()) return false;
  std::string failure;
  if (!WriteAtomically(path, answer.substr(end + 1), &failure)) {
    *note = "The change could not be saved.";
    return false;
  }
  ReadSettings(state);
  return true;
}

std::string LinkRoutesState() {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  const std::optional<std::string> sidebar = ReadFile(state.data_dir / "sidebar.json");
  return Take(state.api, state.api.link_routes(settings ? settings->c_str() : nullptr, sidebar ? sidebar->c_str() : nullptr));
}

LinkDestination LinkDestinationFor(const std::string& url) {
  LinkDestination destination;  // without ArgoCore: the Mac's default, a Little Window
  const State& state = Shared();
  if (!state.loaded) return destination;
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  const std::vector<std::string> parts =
      Split(Take(state.api, state.api.link_destination(settings ? settings->c_str() : nullptr, url.c_str())), '\t');
  if (parts.empty()) return destination;
  if (parts[0] == "recent") destination.kind = LinkDestination::kRecentSpace;
  if (parts[0] == "space" && parts.size() > 1) destination.kind = LinkDestination::kSpace;
  if (parts.size() > 1) destination.space = parts[1];
  return destination;
}

std::string TypedSpaceFor(const std::string& url) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  const std::optional<std::string> sidebar = ReadFile(state.data_dir / "sidebar.json");
  return Take(state.api, state.api.typed_space(settings ? settings->c_str() : nullptr,
                                               sidebar ? sidebar->c_str() : nullptr, url.c_str()));
}

std::optional<Lookalike> LookalikeFor(const std::string& host) {
  const State& state = Shared();
  if (!state.loaded || host.empty()) return std::nullopt;
  const std::vector<std::string> parts = Split(Take(state.api, state.api.signin_lookalike(host.c_str())), '\t');
  if (parts.size() != 5) return std::nullopt;
  return Lookalike{parts[0], parts[1], parts[2], parts[3], parts[4]};
}

std::string SignInWatchScript() {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.signin_watch());
}

bool ThirdPartiesWaitOn(const std::string& page) {
  State& state = Shared();
  if (!state.loaded) return false;
  std::optional<std::string> settings;
  {
    std::lock_guard<std::mutex> lock(state.third_mutex);
    settings = state.third_settings;
  }
  return state.api.third_parties_on(settings ? settings->c_str() : nullptr, page.c_str()) == 1;
}

std::string HeldEmbed(const std::string& address, const std::string& page) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.third_parties_held(address.c_str(), page.c_str()));
}

std::string ReleasedEmbed(const std::string& address) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.third_parties_released(address.c_str()));
}

std::string DevToolsScript(const std::string& action, bool frontend_up) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.devtools_script(action.c_str(), frontend_up ? 1 : 0));
}

DefaultBrowserStep DefaultBrowserFor(bool registered, bool is_default) {
  DefaultBrowserStep step;
  const State& state = Shared();
  if (!state.loaded) {
    step.step = is_default ? "already" : registered ? "choose" : "install";
    return step;
  }
  const std::vector<std::string> parts =
      Split(Take(state.api, state.api.default_browser(registered ? 1 : 0, is_default ? 1 : 0)), '\t');
  if (parts.size() > 0) step.step = parts[0];
  if (parts.size() > 1) step.notice = parts[1];
  if (parts.size() > 2) step.settings = parts[2];
  return step;
}

UpdateCheck CheckUpdateFeed(const std::string& feed, const std::string& feed_address, const std::string& current) {
  UpdateCheck check;
  const State& state = Shared();
  if (!state.loaded) {
    check.step = "unreadable";
    return check;
  }
  const std::vector<std::string> parts =
      Split(Take(state.api, state.api.update_check(feed.c_str(), feed_address.c_str(), current.c_str())), '\t');
  if (parts.size() > 0) check.step = parts[0];
  if (parts.size() > 1) check.version = parts[1];
  if (parts.size() > 2) check.setup = parts[2];
  if (parts.size() > 3) check.sha256 = parts[3];
  if (parts.size() > 4) check.notice = parts[4];
  return check;
}

UpdateDownload UpdateDownloaded(const std::string& version, const std::string& expected, const std::string& actual) {
  UpdateDownload download;
  const State& state = Shared();
  if (!state.loaded) {
    download.step = "failed";
    return download;
  }
  const std::vector<std::string> parts =
      Split(Take(state.api, state.api.update_downloaded(version.c_str(), expected.c_str(), actual.c_str())), '\t');
  if (parts.size() > 0) download.step = parts[0];
  if (parts.size() > 1) download.notice = parts[1];
  return download;
}

std::string CleanLanguages(const std::string& typed) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.languages_clean(typed.c_str()));
}

std::string LanguagesSummary(const std::string& codes) {
  const State& state = Shared();
  if (!state.loaded) return codes;
  return Take(state.api, state.api.languages_summary(codes.c_str()));
}

BlankLook BlankWindowLook() {
  BlankLook look;
  look.title = "This Window";
  const State& state = Shared();
  if (!state.loaded) return look;
  const std::vector<std::string> parts = Split(Take(state.api, state.api.blank_window_look()), '\t');
  if (parts.size() > 0 && !parts[0].empty()) look.title = parts[0];
  if (parts.size() > 1) look.sidebar = parts[1];
  if (parts.size() > 2) look.shown = parts[2];
  const auto looks = DarkLooks(state, nullptr);
  if (const auto dark = looks.find("blank"); dark != looks.end()) {
    look.dark = true;
    look.sidebar = dark->second[0];
    look.shown = dark->second[1];
    look.ink = dark->second[2];
    look.secondary = dark->second[3];
    look.divider = dark->second[4];
  }
  return look;
}

bool UpdateDue(int64_t last_checked, int64_t now) {
  const State& state = Shared();
  if (!state.loaded) return false;
  return state.api.update_due(static_cast<long long>(last_checked), static_cast<long long>(now)) != 0;
}

std::string ThirdPartiesScript() {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.third_parties_script());
}

std::string PasswordWatchScript(bool watch_focus) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.password_watch(watch_focus ? 1 : 0));
}

PasswordAnswer PasswordTyped(const std::string& url, const std::string& password, bool familiar) {
  PasswordAnswer answer;
  State& state = Shared();
  if (!state.loaded) return answer;
  const std::string text = Take(state.api, state.api.password_typed(url.c_str(), password.c_str(), familiar ? 1 : 0));
  if (text == "saved") {
    answer.saved = true;
    std::lock_guard<std::mutex> lock(state.password_mutex);
    std::string note;
    if (!WriteAtomically(state.data_dir / "password-checks.json", Take(state.api, state.api.password_json()), &note)) {
      answer.save_failed = "password-checks.json" + note;
    }
    return answer;
  }
  const std::vector<std::string> parts = Split(text, '\t');
  if (parts.size() == 5 && parts[0] == "reuse") {
    answer.reused = true;
    answer.other_site = parts[1];
    answer.title = parts[2];
    answer.detail = parts[3];
    answer.ok = parts[4];
  }
  return answer;
}

PrivacySnapshotRows PrivacySnapshotFor(const std::string& address, bool is_private) {
  PrivacySnapshotRows rows;
  const State& state = Shared();
  if (!state.loaded) {
    const std::string host = HostOf(address);
    const bool https = address.rfind("https://", 0) == 0, http = address.rfind("http://", 0) == 0;
    const bool file = address.rfind("file:", 0) == 0;
    rows.host = !host.empty() ? host : file ? "Local file" : "Browser page";
    rows.details = {{"Address scheme", https ? "HTTPS" : http ? "HTTP" : file ? "Local file" : "No web transport"},
                    {"Page engine", "Chromium"},
                    {"Browsing mode", is_private ? "Private" : "Standard"}};
    return rows;
  }
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  const std::vector<std::string> lines = Split(
      Take(state.api, state.api.privacy_snapshot(settings ? settings->c_str() : nullptr, address.c_str(), is_private)),
      '\n');
  for (size_t i = 0; i < lines.size(); ++i) {
    if (i == 0) {
      rows.host = lines[i];
      continue;
    }
    const std::vector<std::string> parts = Split(lines[i], '\t');
    if (parts.size() != 3) continue;
    (parts[0] == "p" ? rows.preferences : rows.details).emplace_back(parts[1], parts[2]);
  }
  return rows;
}

bool SaveLittleSize(int width, int height) {
  const State& state = Shared();
  if (!state.loaded || width <= 0 || height <= 0) return false;
  const std::filesystem::path path = state.data_dir / "windows.json";
  const std::optional<std::string> json = ReadFile(path);
  const std::string written = Take(state.api, state.api.windows_set_little_size(json ? json->c_str() : nullptr, width, height));
  std::string note;
  return !written.empty() && WriteAtomically(path, written, &note);
}

std::string LittleSpaceFor(const std::string& url, const std::string& last_used) {
  const State& state = Shared();
  if (!state.loaded) return last_used;
  const std::optional<std::string> sidebar = ReadFile(state.data_dir / "sidebar.json");
  const std::optional<std::string> windows = ReadFile(state.data_dir / "windows.json");
  if (!sidebar || !windows) return last_used;
  const std::string space = Take(state.api, state.api.little_space(sidebar->c_str(), windows->c_str(), url.c_str(), last_used.c_str()));
  return space.empty() ? last_used : space;
}

bool RememberLittleProfile(const std::string& url, const std::string& profile) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path path = state.data_dir / "windows.json";
  const std::optional<std::string> windows = ReadFile(path);
  const std::string written = Take(state.api, state.api.little_remember(windows ? windows->c_str() : nullptr, url.c_str(), profile.c_str()));
  std::string note;
  return !written.empty() && WriteAtomically(path, written, &note);
}

std::string LittleReload(const std::string& opened, const std::string& shown, bool went_on) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.little_reload(opened.c_str(), shown.c_str(), went_on ? 1 : 0)) : shown;
}

std::vector<std::string> PinnedListed(const std::string& open, const std::string& peek,
                                      const std::vector<std::string>& rows) {
  const State& state = Shared();
  if (!state.loaded) {
    // The C++ stand-in: the same rows, in order.
    std::vector<std::string> listed;
    for (const std::string& row : rows) {
      if ((!open.empty() && row == open) || (!peek.empty() && row == peek)) listed.push_back(row);
    }
    return listed;
  }
  std::string lines;
  for (const std::string& row : rows) lines += row + '\n';
  std::vector<std::string> listed;
  for (const std::string& row : Split(Take(state.api, state.api.pinned_listed(open.c_str(), peek.c_str(), lines.c_str())), '\n')) {
    if (!row.empty()) listed.push_back(row);
  }
  return listed;
}

std::vector<HistoryRow> VisitedPages(int limit) {
  const State& state = Shared();
  if (!state.loaded) return {};
  std::vector<HistoryRow> rows;
  for (const std::string& line : Split(Take(state.api, state.api.history_list(limit)), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() < 3 || parts[0].empty()) continue;
    rows.push_back({parts[0], parts[1], std::atoll(parts[2].c_str())});
  }
  return rows;
}

namespace {
void SaveArchive(State& state);
}  // namespace

std::vector<std::pair<int, std::string>> ClearHistoryChoices() {
  const State& state = Shared();
  if (!state.loaded) return {};
  std::vector<std::pair<int, std::string>> choices;
  for (const std::string& line : Split(Take(state.api, state.api.clear_history_choices()), '\n')) {
    const size_t tab = line.find('\t');
    if (tab == std::string::npos) continue;
    choices.emplace_back(std::atoi(line.substr(0, tab).c_str()), line.substr(tab + 1));
  }
  return choices;
}

namespace {

void SaveRanking() {
  State& state = Shared();
  std::string note;
  if (!WriteAtomically(state.data_dir / "commandbar.json", Take(state.api, state.api.ranking_json()), &note)) {
    state.last_save = "commandbar.json" + note;
  }
}

}  // namespace

void RecordPicked(const std::string& query, const std::string& url) {
  const State& state = Shared();
  if (!state.loaded || Trim(query).empty() || url.empty()) return;
  state.api.ranking_record(query.c_str(), url.c_str());
  SaveRanking();
}

void RecordCommand(const std::string& id) {
  const State& state = Shared();
  if (!state.loaded) return;
  state.api.ranking_record(nullptr, id.c_str());
  SaveRanking();
}

void RecordShown(const std::string& tab) {
  const State& state = Shared();
  if (!state.loaded || tab.empty()) return;
  state.api.ranking_shown(tab.c_str());
  SaveRanking();
}

bool DeleteFromHistory(const std::string& url) {
  const State& state = Shared();
  if (!state.loaded || !state.api.history_delete(url.c_str())) return false;
  SaveHistory();
  SaveRanking();
  return true;
}

std::string LinkPlace(const std::string& url, int disposition, bool ctrl_alt, int panes, double middle_age) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  return Take(state.api, state.api.link_place(settings, url.c_str(), disposition, ctrl_alt ? 1 : 0, panes, middle_age));
}

bool LittleWindowExpired(double idle) {
  const State& state = Shared();
  return state.loaded && state.api.little_window_expired(state.settings_text ? state.settings_text->c_str() : nullptr, idle) == 1;
}

int ClearHistory(int period) {
  State& state = Shared();
  if (!state.loaded) return -1;
  const std::ptrdiff_t removed = state.api.clear_history(period);
  if (removed < 0) return -1;
  SaveHistory();
  SaveRanking();
  SaveArchive(state);
  SaveSiteVisits(state);  // the shield's log forgot as much
  if (period == 4) {
    // All time: the password hashes went too.
    std::error_code ignored;
    std::filesystem::remove(state.data_dir / "password-checks.json", ignored);
  }
  return static_cast<int>(removed);
}

bool SidebarShown() {
  const State& state = Shared();
  if (!state.loaded) return true;
  const std::optional<std::string> json = ReadFile(state.data_dir / "windows.json");
  return state.api.windows_sidebar_shown(json ? json->c_str() : nullptr) != 0;
}

bool SaveSidebarShown(bool shown) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path path = state.data_dir / "windows.json";
  const std::optional<std::string> json = ReadFile(path);
  const std::string written =
      Take(state.api, state.api.windows_set_sidebar_shown(json ? json->c_str() : nullptr, shown ? 1 : 0));
  std::string note;
  return !written.empty() && WriteAtomically(path, written, &note);
}

int KeptSidebarWidth() {
  const State& state = Shared();
  if (!state.loaded) return 0;
  const std::optional<std::string> json = ReadFile(state.data_dir / "windows.json");
  return static_cast<int>(state.api.windows_sidebar_width(json ? json->c_str() : nullptr));
}

bool SaveSidebarWidth(int width) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path path = state.data_dir / "windows.json";
  const std::optional<std::string> json = ReadFile(path);
  const std::string written = Take(state.api, state.api.windows_set_sidebar_width(json ? json->c_str() : nullptr, width));
  std::string note;
  return !written.empty() && WriteAtomically(path, written, &note);
}

void BeginSidebarResize(int width) {
  if (Shared().loaded) Shared().api.sidebar_resize_begin(width);
}

int SidebarResizedTo(int translation, double speed) {
  const State& state = Shared();
  return state.loaded ? static_cast<int>(state.api.sidebar_resize_move(translation, speed)) : 0;
}

std::vector<SidebarMenuRow> SidebarMenuRows(const std::string& place) {
  const State& state = Shared();
  std::vector<SidebarMenuRow> rows;
  if (!state.loaded) return rows;
  for (const std::string& line : Split(Take(state.api, state.api.sidebar_menu(place.c_str())), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() < 3) continue;
    rows.push_back({parts[0], parts[1], parts[2].find('d') == std::string::npos, parts[2].find('c') != std::string::npos});
  }
  return rows;
}

std::string FolderPreviewState(const std::string& asked) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.folder_preview(asked.c_str())) : std::string();
}

std::string RecentPagesState(const std::string& asked) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.recent_pages(state.settings_text ? state.settings_text->c_str() : nullptr, asked.c_str()));
}

namespace {
std::optional<SiteCardSource> ReadSource(const std::string& found) {
  const size_t kind = found.find('\t');
  if (kind == std::string::npos) return std::nullopt;
  const size_t address = found.find('\t', kind + 1);
  SiteCardSource source;
  source.outlook = found.compare(0, kind, "outlook") == 0;
  source.url = found.substr(kind + 1, address == std::string::npos ? address : address - kind - 1);
  if (address != std::string::npos) source.script = found.substr(address + 1);
  return source;
}
}  // namespace

std::optional<SiteCardSource> SiteCardSourceFor(const std::string& url) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  return ReadSource(
      Take(state.api, state.api.site_card_source(state.settings_text ? state.settings_text->c_str() : nullptr, url.c_str())));
}

std::optional<SiteCardSource> WatchedCalendar(const std::string& url) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  return ReadSource(
      Take(state.api, state.api.calendar_watched(state.settings_text ? state.settings_text->c_str() : nullptr, url.c_str())));
}

std::string CalendarCountdown(const std::string& answer) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.calendar_countdown(answer.c_str())) : std::string();
}

std::string OutlookScript(const std::string& params) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.outlook_script(params.c_str())) : std::string();
}

bool OutlookSignedOut(const std::string& url) {
  const State& state = Shared();
  return state.loaded && state.api.outlook_signed_out(url.c_str()) == 1;
}

std::string SiteCardState(const std::string& asked) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.site_card(state.settings_text ? state.settings_text->c_str() : nullptr, asked.c_str()));
}

std::string ExportedSpaces(const std::string& date) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  return json ? Take(state.api, state.api.sidebar_export(json->c_str(), date.c_str())) : std::string();
}

std::vector<int> PickTab(int id, bool range, const std::vector<int>& rows, const std::vector<int>& picked, int open, int anchor) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const auto lines = [](const std::vector<int>& ids) {
    std::string text;
    for (const int each : ids) text += std::to_string(each) + '\n';
    return text;
  };
  std::vector<int> picks;
  const std::string answer = Take(state.api, state.api.sidebar_pick(std::to_string(id).c_str(), range ? 1 : 0, lines(rows).c_str(),
                                                                    lines(picked).c_str(), std::to_string(open).c_str(),
                                                                    std::to_string(anchor).c_str()));
  for (const std::string& line : Split(answer, '\n')) {
    if (!line.empty()) picks.push_back(std::atoi(line.c_str()));
  }
  return picks;
}

std::optional<SidebarLanding> SidebarDrop(const std::vector<SidebarRowPlace>& rows, const std::string& dragged, int y) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  std::string text;
  for (const SidebarRowPlace& row : rows) {
    text += row.key + '\t' + row.kind + '\t' + row.section + '\t' + row.parent + '\t' + row.group + '\t' +
            std::to_string(row.depth) + '\t' + (row.open ? '1' : '0') + '\t' + std::to_string(row.top) + '\t' +
            std::to_string(row.height) + '\n';
  }
  const std::vector<std::string> parts = Split(Take(state.api, state.api.sidebar_drop(text.c_str(), dragged.c_str(), y)), '\t');
  if (parts.size() < 6) return std::nullopt;
  return SidebarLanding{parts[0], parts[1], parts[2], parts[3], std::atoi(parts[4].c_str()), std::atoi(parts[5].c_str())};
}

std::vector<WindowPlace> WindowsToRestore(const std::vector<std::string>& spaces, int primary_height) {
  const State& state = Shared();
  std::vector<WindowPlace> windows;
  if (state.loaded) {
    const std::optional<std::string> json = ReadFile(state.data_dir / "windows.json");
    const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
    std::string ids;
    for (const std::string& id : spaces) ids += id + '\n';
    for (const std::string& line : Split(Take(state.api, state.api.windows_restore(
             json ? json->c_str() : nullptr, settings ? settings->c_str() : nullptr, ids.c_str(),
             static_cast<double>(primary_height))), '\n')) {
      const std::vector<std::string> parts = Split(line, '\t');
      if (parts.size() < 8 || parts[0].empty()) continue;
      WindowPlace window;
      window.id = parts[0];
      window.space = parts[1];
      if (!parts[2].empty() && !parts[4].empty()) {
        window.frame = std::array<int, 4>{std::atoi(parts[2].c_str()), std::atoi(parts[3].c_str()),
                                          std::atoi(parts[4].c_str()), std::atoi(parts[5].c_str())};
      }
      window.sidebar = parts[6] != "0";
      window.maximized = parts[7] == "1";
      windows.push_back(std::move(window));
    }
  }
  if (windows.empty()) {
    WindowPlace window;
    if (!spaces.empty()) window.space = spaces.front();
    window.sidebar = SidebarShown();
    windows.push_back(std::move(window));
  }
  return windows;
}

bool SaveOpenWindows(const std::vector<WindowPlace>& windows, int primary_height) {
  const State& state = Shared();
  if (!state.loaded || windows.empty()) return false;
  std::string lines;
  for (const WindowPlace& w : windows) {
    lines += w.id + '\t' + w.space + '\t';
    if (w.frame) {
      lines += std::to_string((*w.frame)[0]) + '\t' + std::to_string((*w.frame)[1]) + '\t' +
               std::to_string((*w.frame)[2]) + '\t' + std::to_string((*w.frame)[3]) + '\t';
    } else {
      lines += "\t\t\t\t";
    }
    lines += std::string(w.sidebar ? "1" : "0") + '\t' + (w.maximized ? "1" : "0") + '\n';
  }
  const std::filesystem::path path = state.data_dir / "windows.json";
  const std::optional<std::string> json = ReadFile(path);
  const std::string written = Take(state.api, state.api.windows_set_open(json ? json->c_str() : nullptr, lines.c_str(),
                                                                         static_cast<double>(primary_height)));
  std::string note;
  return !written.empty() && WriteAtomically(path, written, &note);
}

bool AddDownload(const std::string& path, const std::string& profile) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path file = state.data_dir / "downloads.json";
  const std::optional<std::string> json = ReadFile(file);
  const std::string written =
      Take(state.api, state.api.downloads_add(json ? json->c_str() : nullptr, path.c_str(), profile.c_str()));
  std::string note;
  return !written.empty() && WriteAtomically(file, written, &note);
}

bool MoveDownload(const std::string& from, const std::string& to) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path file = state.data_dir / "downloads.json";
  const std::optional<std::string> json = ReadFile(file);
  if (!json) return false;
  const std::string written = Take(state.api, state.api.downloads_move(json->c_str(), from.c_str(), to.c_str()));
  std::string note;
  return !written.empty() && written != *json && WriteAtomically(file, written, &note);
}

bool HideDownload(const std::string& id) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path file = state.data_dir / "downloads.json";
  const std::optional<std::string> json = ReadFile(file);
  if (!json) return false;
  const std::string written = Take(state.api, state.api.downloads_hide(json->c_str(), id.c_str()));
  std::string note;
  return !written.empty() && WriteAtomically(file, written, &note);
}

std::vector<FinishedDownload> DownloadTray(int limit) {
  const State& state = Shared();
  if (!state.loaded || limit <= 0) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "downloads.json");
  if (!json) return {};
  std::vector<FinishedDownload> rows;
  for (const std::string& line : Split(Take(state.api, state.api.downloads_tray(json->c_str(), limit)), '\n')) {
    const std::vector<std::string> fields = Split(line, '\t');
    if (fields.size() < 3) continue;
    rows.push_back({fields[0], fields[1], fields[2]});
  }
  return rows;
}

std::string DownloadSubtitle(DownloadState state_now, long long received, long long total, double bytes_per_second) {
  const State& state = Shared();
  if (state.loaded) {
    return Take(state.api, state.api.download_subtitle(static_cast<int>(state_now), received, total, bytes_per_second));
  }
  switch (state_now) {
    case DownloadState::kPaused: return "Paused";
    case DownloadState::kFailed: return "Failed to Download";
    case DownloadState::kCancelled: return "Cancelled";
    case DownloadState::kRunning: break;
  }
  std::string text = DownloadBytes(received);
  if (total > 0) text += " of " + DownloadBytes(total);
  if (bytes_per_second > 0) text += " \xE2\x80\x94 " + DownloadBytes(static_cast<long long>(bytes_per_second)) + "/s";
  return text;
}

std::vector<std::string> SpaceSwatches() {
  const State& state = Shared();
  if (!state.loaded) return {};
  std::vector<std::string> swatches;
  for (const std::string& hex : Split(Take(state.api, state.api.space_swatches()), '\n')) {
    if (!hex.empty()) swatches.push_back(hex);
  }
  return swatches;
}

std::vector<std::pair<std::string, std::string>> SpaceSymbols() {
  const State& state = Shared();
  if (!state.loaded) return {};
  std::vector<std::pair<std::string, std::string>> symbols;
  for (const std::string& line : Split(Take(state.api, state.api.space_symbols()), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() >= 2 && !parts[1].empty()) symbols.emplace_back(parts[0], parts[1]);
  }
  return symbols;
}

bool SetSpaceSymbol(const std::string& space, const std::string& symbol) {
  State& state = Shared();
  if (!state.loaded) return false;
  return ChangeSidebar(state, [&](const char* json) {
    return state.api.sidebar_space_symbol(json, space.c_str(), symbol.c_str());
  });
}

std::string SpacePicture(const std::string& space) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  if (!json) return {};
  return Take(state.api, state.api.sidebar_space_picture(json->c_str(), space.c_str()));
}

bool SetSpacePicture(const std::string& space, const std::string& base64) {
  State& state = Shared();
  if (!state.loaded) return false;
  return ChangeSidebar(state, [&](const char* json) {
    return state.api.sidebar_set_space_picture(json, space.c_str(), base64.c_str());
  });
}

std::vector<SavedTab> SpaceTabs(const std::string& space) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  return ParseTabs(Take(state.api, state.api.sidebar_space_tabs(json ? json->c_str() : nullptr, space.c_str())));
}

bool DeleteSpace(const std::string& space) {
  State& state = Shared();
  if (!state.loaded) return false;
  return ChangeSidebar(state, [&](const char* json) { return state.api.sidebar_delete_space(json, space.c_str()); });
}

bool AddTodayTab(const std::string& space, const std::string& url, const std::string& title) {
  State& state = Shared();
  if (!state.loaded) return false;
  return ChangeSidebar(state, [&](const char* json) {
    return state.api.sidebar_add_today_tab(json, space.c_str(), url.c_str(), title.c_str());
  });
}

bool SaveTodayTabs(std::vector<SavedTab>& tabs, const std::string& space) {
  State& state = Shared();
  std::string& note = state.last_save;
  note = "not loaded";
  if (!state.loaded) return false;
  std::string lines;
  for (const SavedTab& tab : tabs) {
    if (!lines.empty()) lines += '\n';
    lines += OneLine(tab.id) + '\t' + OneLine(tab.url) + '\t' + OneLine(tab.title);
  }
  const std::filesystem::path path = state.data_dir / "sidebar.json";
  const std::optional<std::string> json = ReadFile(path);
  note = json ? "read " + std::to_string(json->size()) + " bytes" : "no file";
  const std::string written =
      Take(state.api, state.api.sidebar_set_today_tabs(json ? json->c_str() : nullptr, space.c_str(), lines.c_str()));
  note += ", made " + std::to_string(written.size()) + " bytes";
  if (written.empty()) return false;
  if (!WriteAtomically(path, written, &note)) return false;
  note += ", renamed";
  // The new tabs' ids, in the same order.
  const std::vector<SavedTab> saved =
      ParseTabs(Take(state.api, state.api.sidebar_today_tabs(written.c_str(), space.c_str())));
  note += ", " + std::to_string(saved.size()) + " tabs read back";
  if (saved.size() == tabs.size())
    for (size_t i = 0; i < tabs.size(); ++i) tabs[i].id = saved[i].id;
  return true;
}

namespace {
// "section\tid\turl\ttitle" lines, as argo_core_sidebar_tabs returns them.
std::vector<SavedTab> ParseSidebarTabs(const std::string& text) {
  // "section<TAB>id<TAB>url<TAB>title<TAB>kind<TAB>folder", a folder before what it holds.
  std::vector<SavedTab> tabs;
  for (std::string line : Split(text, '\n')) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() < 3) continue;
    SavedTab tab;
    tab.section = parts[0];
    tab.id = parts[1];
    tab.url = parts[2];
    if (parts.size() > 3) tab.title = parts[3];
    tab.folder = parts.size() > 4 && parts[4] == "folder";
    if (parts.size() > 5) tab.parent = parts[5];
    if (parts.size() > 6 && !parts[6].empty()) tab.last_active = std::atoll(parts[6].c_str());
    if (parts.size() > 7) tab.name = parts[7];
    tab.muted = parts.size() > 8 && parts[8] == "1";
    tab.split = parts.size() > 4 && parts[4] == "split";
    if (!tab.folder && !tab.split && parts.size() > 9) tab.icon = parts[9];
    tab.live = tab.folder && parts.size() > 9 && parts[9] == "live";
    tab.vertical = tab.split && parts.size() > 9 && parts[9] == "vertical";
    if (tab.split && parts.size() > 10) tab.focus = std::atoi(parts[10].c_str());
    if (tab.split && parts.size() > 11 && !parts[11].empty()) {
      for (const std::string& width : Split(parts[11], ',')) {
        char* end = nullptr;
        const double value = std::strtod(width.c_str(), &end);
        tab.widths.push_back(!width.empty() && end && *end == '\0' && value >= 0 ? value : -1);
      }
    }
    if (tab.folder || tab.split) tab.url.clear();
    if (!tab.folder && !tab.split && tab.url.empty()) continue;
    tabs.push_back(std::move(tab));
  }
  return tabs;
}
}  // namespace

std::vector<SavedTab> LoadSidebarTabs(const std::string& space) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> json = ReadFile(state.data_dir / "sidebar.json");
  if (!json) return {};
  return ParseSidebarTabs(Take(state.api, state.api.sidebar_tabs(json->c_str(), space.c_str())));
}

bool SaveSidebarTabs(std::vector<SavedTab>& tabs, const std::string& space) {
  State& state = Shared();
  std::string& note = state.last_save;
  note = "not loaded";
  if (!state.loaded) return false;
  std::string lines;
  for (const SavedTab& tab : tabs) {
    if (!lines.empty()) lines += '\n';
    lines += OneLine(tab.section) + '\t' + OneLine(tab.id) + '\t' + OneLine(tab.url) + '\t' + OneLine(tab.title) +
             (tab.folder ? "\tfolder\t" : tab.split ? "\tsplit\t" : "\ttab\t") + OneLine(tab.parent) + '\t' +
             (tab.last_active > 0 ? std::to_string(tab.last_active) : std::string()) + '\t' + OneLine(tab.name) +
             (tab.muted ? "\t1" : "\t");
    if (!tab.folder && !tab.split && !tab.icon.empty()) lines += '\t' + OneLine(tab.icon);
    if (tab.split) {
      lines += std::string(tab.vertical ? "\tvertical\t" : "\thorizontal\t") + std::to_string(tab.focus) + '\t';
      for (size_t i = 0; i < tab.widths.size(); ++i) {
        if (i) lines += ',';
        if (tab.widths[i] >= 0) {
          char number[32];
          std::snprintf(number, sizeof(number), "%.17g", tab.widths[i]);
          lines += number;
        }
      }
    }
  }
  const std::filesystem::path path = state.data_dir / "sidebar.json";
  const std::optional<std::string> json = ReadFile(path);
  note = json ? "read " + std::to_string(json->size()) + " bytes" : "no file";
  const std::string written =
      Take(state.api, state.api.sidebar_set_tabs(json ? json->c_str() : nullptr, space.c_str(), lines.c_str()));
  note += ", made " + std::to_string(written.size()) + " bytes";
  if (written.empty()) return false;
  if (!WriteAtomically(path, written, &note)) return false;
  note += ", renamed";
  // The tabs come back favorites, pinned, Today, each folder before what it holds:
  // match the ids by section and place.
  const std::vector<SavedTab> saved = ParseSidebarTabs(Take(state.api, state.api.sidebar_tabs(written.c_str(), space.c_str())));
  note += ", " + std::to_string(saved.size()) + " tabs read back";
  for (const char* section : {"favorite", "pinned", "today"}) {
    std::vector<SavedTab*> mine;
    std::vector<const SavedTab*> back;
    for (SavedTab& tab : tabs) if (tab.section == section) mine.push_back(&tab);
    for (const SavedTab& tab : saved) if (tab.section == section) back.push_back(&tab);
    if (mine.size() == back.size())
      for (size_t i = 0; i < mine.size(); ++i) mine[i]->id = back[i]->id;
  }
  return true;
}

std::string ArgoCoreLastSave() { return Shared().last_save; }

int SplitPaneLimit() { return Shared().split_panes; }

int WebsiteAppearance() { return Shared().website_appearance; }

bool SidebarOnRight() { return Shared().sidebar_right; }

bool LinksOpenInFront() { return Shared().links_in_front; }

std::vector<PageMenuRow> PageMenuRows(const PageMenuPlace& place) {
  const State& state = Shared();
  std::vector<PageMenuRow> rows;
  if (!state.loaded) return rows;
  const int flags = (place.field ? 1 : 0) | (place.can_go_back ? 2 : 0) | (place.can_go_forward ? 4 : 0) |
                    (place.is_private ? 8 : 0) | (place.shown_tab ? 16 : 0) | (place.pins ? 32 : 0) |
                    (place.pinned ? 64 : 0) | (place.favorite ? 128 : 0);
  const std::string engine = EngineName(state);
  for (const std::string& line :
       Split(Take(state.api, state.api.page_menu(engine.c_str(), place.page.c_str(), place.link.c_str(),
                                                 place.source.c_str(), place.media, place.selection.c_str(), flags)),
             '\n')) {
    PageMenuRow row;
    if (const std::vector<std::string> parts = Split(line, '\t'); parts.size() == 3) {
      row.id = parts[0];
      row.enabled = parts[1] == "1";
      row.title = parts[2];
    }
    rows.push_back(row);
  }
  return rows;
}

std::string LinkClick(int disposition, bool user_gesture, bool is_private) {
  const State& state = Shared();
  if (!state.loaded) return disposition == 4 && user_gesture ? "behind" : "page";
  return Take(state.api, state.api.link_click(disposition, user_gesture ? 1 : 0, is_private ? 1 : 0));
}

std::string SiteIconFile(const std::string& url) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.site_icon_file(url.c_str())) : std::string();
}

TabIconPick PickTabIcon(const std::string& typed, bool picture) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::vector<std::string> parts = Split(Take(state.api, state.api.tab_icon_pick(typed.c_str(), picture ? 1 : 0)), '\t');
  return parts.size() == 2 ? TabIconPick{parts[0], parts[1]} : TabIconPick{};
}

std::string TabIconFile(const std::string& key) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.tab_icon_file(key.c_str())) : std::string();
}

std::string SearchFor(const std::string& words) {
  const State& state = Shared();
  if (!state.loaded) return SearchUrl(SearchEngine::kGoogle, words);
  return Take(state.api, state.api.search_url(EngineName(state).c_str(), words.c_str()));
}

std::vector<ImportSource> BookmarkSources(const std::filesystem::path& local_app_data,
                                          const std::filesystem::path& app_data) {
  const State& state = Shared();
  if (!state.loaded) return {};
  std::vector<ImportSource> sources;
  const std::string local = PathToUtf8(local_app_data);
  const std::string roaming = PathToUtf8(app_data);
  std::error_code error;
  // A profile with bookmarks or a last session to bring over.
  auto has_bookmarks = [&](const std::filesystem::path& folder) {
    return std::filesystem::is_regular_file(folder / "Bookmarks", error) ||
           std::filesystem::is_regular_file(folder / "AccountBookmarks", error) ||
           !LastSession(folder).empty();
  };
  for (const std::string& line : Split(Take(state.api, state.api.import_sources(local.c_str(), roaming.c_str())), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() < 2 || parts[1].empty()) continue;
    std::string folder_text = parts[1];
#if !defined(_WIN32)
    std::replace(folder_text.begin(), folder_text.end(), '\\', '/');
#endif
    std::filesystem::path root = PathFromUtf8(folder_text);
    if (parts.size() > 2 && parts[2] == "arc") {
      // Windows adds a mark of its own to an installed app's folder: Packages\TheBrowserCompany.Arc_<mark>.
      const size_t star = folder_text.find('*');
      if (star == std::string::npos) continue;
      const std::filesystem::path start = PathFromUtf8(folder_text.substr(0, star));
      const std::string name = PathToUtf8(start.filename());
      for (const auto& entry : std::filesystem::directory_iterator(start.parent_path(), error)) {
        if (PathToUtf8(entry.path().filename()).rfind(name, 0) != 0) continue;
        root = entry.path() / PathFromUtf8(folder_text.substr(star + 2));
        if (!std::filesystem::is_regular_file(root / "StorableSidebar.json", error)) continue;
        ImportSource arc;
        arc.name = parts[0];
        arc.kind = ImportSource::Kind::kArc;
        arc.profiles.push_back({root, parts[0]});
        sources.push_back(std::move(arc));
        break;
      }
      continue;
    }
    if (!std::filesystem::is_directory(root, error)) continue;
    if (parts.size() > 2 && (parts[2] == "firefox" || parts[2] == "zen")) {
      // The profile Firefox starts with: the first that is there, as the Mac takes it.
      const std::optional<std::string> ini = ReadFile(root / "profiles.ini");
      for (const std::string& place : Split(Take(state.api, state.api.firefox_profiles(ini ? ini->c_str() : "")), '\n')) {
        const std::vector<std::string> p = Split(place, '\t');
        if (p.size() < 2 || p[0].empty()) continue;
        const std::filesystem::path folder = p[1] == "1" ? root / PathFromUtf8(p[0]) : PathFromUtf8(p[0]);
        if (!std::filesystem::is_regular_file(folder / "places.sqlite", error)) continue;
        ImportSource firefox;
        firefox.name = parts[0];
        firefox.kind = parts[2] == "zen" ? ImportSource::Kind::kZen : ImportSource::Kind::kFirefox;
        firefox.profiles.push_back({folder, parts[0]});
        sources.push_back(std::move(firefox));
        break;
      }
      continue;
    }
    // The profile folders that hold bookmarks; Opera keeps its one profile in the folder itself.
    std::string folders;
    for (const auto& entry : std::filesystem::directory_iterator(root, error)) {
      if (entry.is_directory(error) && has_bookmarks(entry.path())) folders += PathToUtf8(entry.path().filename()) + '\n';
    }
    const bool own_folder = folders.empty() && has_bookmarks(root);
    if (own_folder) folders = "Default\n";
    if (folders.empty()) continue;
    const std::optional<std::string> local_state = ReadFile(root / "Local State");
    ImportSource source;
    source.name = parts[0];
    for (const std::string& profile : Split(Take(state.api, state.api.import_profiles(
             parts[0].c_str(), folders.c_str(), local_state ? local_state->c_str() : nullptr)), '\n')) {
      const std::vector<std::string> p = Split(profile, '\t');
      if (p.size() < 2 || p[0].empty()) continue;
      source.profiles.push_back({own_folder ? root : root / PathFromUtf8(p[0]), p[1]});
    }
    if (!source.profiles.empty()) sources.push_back(std::move(source));
  }
  return sources;
}

std::filesystem::path LastSession(const std::filesystem::path& profile) {
  std::error_code error;
  std::filesystem::path newest;
  std::filesystem::file_time_type newest_time{};
  for (const auto& entry : std::filesystem::directory_iterator(profile / "Sessions", error)) {
    if (PathToUtf8(entry.path().filename()).rfind("Session_", 0) != 0 || !entry.is_regular_file(error)) continue;
    const auto time = entry.last_write_time(error);
    if (error) continue;
    if (newest.empty() || time > newest_time) {
      newest = entry.path();
      newest_time = time;
    }
  }
  if (!newest.empty()) return newest;
  const std::filesystem::path current = profile / "Current Session";
  return std::filesystem::is_regular_file(current, error) ? current : std::filesystem::path();
}

// Firefox's session store: the one it keeps while it runs, else the one it left.
std::filesystem::path FirefoxSession(const std::filesystem::path& profile) {
  std::error_code error;
  for (const char* name : {"sessionstore-backups/recovery.jsonlz4", "sessionstore.jsonlz4", "sessionstore-backups/previous.jsonlz4"}) {
    if (const std::filesystem::path file = profile / name; std::filesystem::is_regular_file(file, error)) return file;
  }
  return {};
}

namespace {

// The icons the other browser holds for the sites in `spaces`, copied for those Argo has none of, so the tabs that came
// over have theirs before they load. A site's own pages give its icon, "www." or not; never a sibling's.
void CopySiteIcons(const State& state, const ImportSource& source, const std::filesystem::path& folder,
                   const std::vector<std::string>& spaces) {
  std::error_code error;
  const std::filesystem::path icons = state.data_dir / "Favicons";
  std::map<std::string, std::string> wanted;  // by host: the file its icon is kept in
  for (const std::string& space : spaces) {
    for (const SavedTab& tab : SpaceTabs(space)) {
      const std::string file = SiteIconFile(tab.url);
      const size_t start = tab.url.find("://");
      if (file.empty() || start == std::string::npos || tab.url.rfind("http", 0) != 0) continue;
      std::string host = tab.url.substr(start + 3);
      host = host.substr(0, host.find_first_of("/:?#"));
      std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      // Only what a host's name is made of goes in the question below.
      const bool plain = !host.empty() && std::all_of(host.begin(), host.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '.' || c == '-' || c == '_';
      });
      if (plain && !std::filesystem::exists(icons / PathFromUtf8(file), error)) wanted[host] = file;
    }
  }
  if (wanted.empty()) return;
  const bool firefox = source.kind == ImportSource::Kind::kFirefox || source.kind == ImportSource::Kind::kZen;
  std::vector<std::filesystem::path> stores;
  if (firefox) {
    stores.push_back(folder / "favicons.sqlite");
  } else if (source.kind == ImportSource::Kind::kArc) {
    for (const auto& entry : std::filesystem::directory_iterator(folder / "User Data", error)) stores.push_back(entry.path() / "Favicons");
    std::sort(stores.begin(), stores.end());
  } else {
    stores.push_back(folder / "Favicons");
  }
  for (const std::filesystem::path& store : stores) {
    if (wanted.empty() || !std::filesystem::is_regular_file(store, error)) continue;
    // Every address of a host lies between "https://host/" and "https://host0", which the browser's index serves.
    std::string hosts;
    for (const auto& [host, file] : wanted) {
      const std::string other = host.rfind("www.", 0) == 0 ? host.substr(4) : "www." + host;
      for (const std::string& name : {host, other}) {
        for (const char* scheme : {"https://", "http://"}) {
          for (const auto& [end, next] : {std::pair<char, char>{'/', '0'}, {':', ';'}}) {
            hosts += (hosts.empty() ? "('" : ",('") + host + "','" + scheme + name + end + "','" + scheme + name + next + "')";
          }
        }
      }
    }
    // The smallest that is sharp at twice sixteen points, else the largest under it.
    const std::string best = "min(CASE WHEN i.width >= 32 THEN i.width ELSE 1000 - i.width END)";
    const std::string sql =
        "WITH h(host, a, b) AS (VALUES " + hosts + ") SELECT h.host, hex(" +
        (firefox ? "i.data), " + best +
                       " FROM h JOIN moz_pages_w_icons p ON p.page_url >= h.a AND p.page_url < h.b JOIN moz_icons_to_pages m "
                       "ON m.page_id = p.id JOIN moz_icons i ON i.id = m.icon_id WHERE hex(substr(i.data, 1, 4)) = '89504E47'"
                 : "i.image_data), " + best +
                       " FROM h JOIN icon_mapping p ON p.page_url >= h.a AND p.page_url < h.b JOIN favicon_bitmaps i "
                       "ON i.icon_id = p.icon_id WHERE hex(substr(i.image_data, 1, 4)) = '89504E47'") +
        " AND i.width BETWEEN 16 AND 256 GROUP BY h.host";
    for (const std::string& row : Split(QueryCopy(store, sql.c_str()), '\x1E')) {
      const std::vector<std::string> parts = Split(row, '\x1F');
      const auto found = parts.size() == 3 ? wanted.find(parts[0]) : wanted.end();
      if (found == wanted.end() || parts[1].size() < 48 || parts[1].size() > 1024 * 1024) continue;
      std::string png;
      const auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'A' + 10; };
      for (size_t i = 0; i + 1 < parts[1].size(); i += 2) png += static_cast<char>(digit(parts[1][i]) * 16 + digit(parts[1][i + 1]));
      std::filesystem::create_directories(icons, error);
      std::string note;
      if (WriteAtomically(icons / PathFromUtf8(found->second), png, &note)) wanted.erase(found);
    }
  }
}

}  // namespace

int ImportBookmarks(const ImportSource& source, std::vector<std::string>* spaces, int* open_tabs) {
  State& state = Shared();
  if (open_tabs) *open_tabs = 0;
  if (!state.loaded) return -1;
  using Kind = ImportSource::Kind;
  struct Bytes {
    std::optional<std::string> held;
    const unsigned char* data() const { return held ? reinterpret_cast<const unsigned char*>(held->data()) : nullptr; }
    int size() const { return held ? static_cast<int>(std::min<size_t>(held->size(), 0x7FFFFFFF)) : 0; }
  };
  const auto read = [](const std::filesystem::path& file) { return Bytes{file.empty() ? std::nullopt : ReadFile(file)}; };
  const auto text = [](const std::optional<std::string>& held) { return held ? held->c_str() : nullptr; };
  int total = 0;
  for (const ImportSource::Profile& profile : source.profiles) {
    const std::vector<SpaceInfo> before = LoadSpaces();
    const std::filesystem::path path = state.data_dir / "sidebar.json";
    const std::optional<std::string> json = ReadFile(path);
    const std::filesystem::path places = profile.folder / "places.sqlite";
    std::string bookmarks;
    if (source.kind == Kind::kFirefox || source.kind == Kind::kZen) {
      bookmarks = QueryCopy(places, "SELECT b.id, b.type, b.parent, b.title, b.guid, b.dateAdded, p.url, p.title "
                                    "FROM moz_bookmarks b LEFT JOIN moz_places p ON b.fk = p.id ORDER BY b.parent, b.position");
    }
    int count = 0;
    int tabs = 0;
    std::optional<std::string> arc;
    std::string written;
    switch (source.kind) {
      case Kind::kArc: {
        arc = ReadFile(profile.folder / "StorableSidebar.json");
        const std::optional<std::string> names = ReadFile(profile.folder / "User Data" / "Local State");
        written = Take(state.api, state.api.import_arc(text(json), text(arc), text(names), &count, &tabs));
        break;
      }
      case Kind::kFirefox: {
        const Bytes open = read(FirefoxSession(profile.folder));
        written = Take(state.api, state.api.import_firefox(text(json), profile.space.c_str(), bookmarks.c_str(), open.data(),
                                                           open.size(), &count, &tabs));
        break;
      }
      case Kind::kZen: {
        for (const char* name : {"zen-sessions.jsonlz4", "zen-sessions-backup/clean.jsonlz4"}) {
          const Bytes session = read(profile.folder / name);
          if (!written.empty() || !session.held) continue;
          written = Take(state.api, state.api.import_zen(text(json), session.data(), session.size(), nullptr, 0, nullptr,
                                                         bookmarks.c_str(), &count, &tabs));
        }
        if (!written.empty()) break;
        // Before Zen 1.15; the oldest had no colours.
        const Bytes store = read(FirefoxSession(profile.folder));
        std::string workspaces = QueryCopy(places, "SELECT uuid, name, icon, theme_colors, theme_opacity, theme_texture "
                                                   "FROM zen_workspaces ORDER BY position");
        if (workspaces.empty()) workspaces = QueryCopy(places, "SELECT uuid, name, icon FROM zen_workspaces ORDER BY position");
        written = Take(state.api, state.api.import_zen(text(json), nullptr, 0, store.data(), store.size(), workspaces.c_str(),
                                                       bookmarks.c_str(), &count, &tabs));
        break;
      }
      case Kind::kChromium: {
        const std::optional<std::string> local = ReadFile(profile.folder / "Bookmarks");
        const std::optional<std::string> account = ReadFile(profile.folder / "AccountBookmarks");
        const Bytes open = read(LastSession(profile.folder));
        written = Take(state.api, state.api.import_profile(text(json), profile.space.c_str(), text(local), text(account),
                                                           open.data(), open.size(), &count, &tabs));
        break;
      }
    }
    if (written.empty()) continue;  // nothing in this profile
    std::string note;
    if (!WriteAtomically(path, written, &note)) return -1;
    total += count;
    if (open_tabs) *open_tabs += tabs;
    const std::vector<SpaceInfo> after = LoadSpaces();
    std::string made;
    std::vector<std::string> new_spaces;
    for (size_t i = before.size(); i < after.size(); ++i) {
      made += after[i].id + '\n';
      if (spaces) spaces->push_back(after[i].id);
      new_spaces.push_back(after[i].id);
    }
    CopySiteIcons(state, source, profile.folder, new_spaces);
    if (const std::optional<std::string> old = arc ? ReadFile(profile.folder / "StorableArchiveItems.json") : std::nullopt;
        old && state.api.archive_import_arc(old->c_str(), arc->c_str(), made.c_str()) > 0) {
      SaveArchive(state);
    }
    if (const std::optional<std::string> routing = arc ? ReadFile(profile.folder / "StorableLinkRouting.json") : std::nullopt) {
      const std::filesystem::path file = state.data_dir / "settings.json";
      const std::optional<std::string> settings = ReadFile(file);
      const std::string changed =
          Take(state.api, state.api.settings_import_arc(text(settings), routing->c_str(), arc->c_str(), made.c_str()));
      if (!changed.empty() && WriteAtomically(file, changed, &note)) ReadSettings(state);
    }
  }
  // With shared favorites on, the new spaces show their profile's list (SidebarStore.addSpace).
  if (SharingOn(state)) Shape(state, true);
  return total;
}

std::string SearchSuggestURL(std::string_view query) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  const std::string text(query);
  return Take(state.api, state.api.search_suggest_url(text.c_str(), EngineName(state).c_str(),
                                                      state.search_suggestions ? 1 : 0));
}

int SearchSuggestionsAnswered(std::string_view query, const std::string* body) {
  const State& state = Shared();
  if (!state.loaded) return 0;
  const std::string text(query);
  return state.api.search_suggestions_answered(text.c_str(), EngineName(state).c_str(),
                                               body ? body->c_str() : nullptr);
}

void ResetSearchSuggestions() {
  const State& state = Shared();
  if (state.loaded) state.api.search_suggestions_reset();
}

BarResult CommandBarRows(std::string_view query, const std::vector<BarTab>& tabs,
                         std::optional<size_t> shown, const std::vector<SpaceInfo>& spaces,
                         const std::string& shown_space, const std::string& scope) {
  const State& state = Shared();
  BarResult result;
  if (!state.loaded) {
    if (!scope.empty()) return result;
    const std::string url = NavigationForTyped(query);
    if (url.empty()) return result;
    const std::string text = Trim(query);
    const bool address = LooksLikeUrl(text);
    static const char* const kNames[] = {"Google", "DuckDuckGo", "Bing", "Kagi"};
    result.rows.push_back({address ? "navigate" : "search", std::nullopt, url, text,
                           address ? std::string("Open URL")
                                   : "Search " + std::string(kNames[static_cast<int>(state.engine)])});
    return result;
  }
  std::string lines;
  for (const BarTab& tab : tabs) {
    if (!lines.empty()) lines += '\n';
    lines += std::to_string(static_cast<long long>(tab.age)) + '\t' + tab.id + '\t' + OneLine(tab.url) + '\t' + OneLine(tab.title);
  }
  std::string space_lines;
  for (const SpaceInfo& space : spaces) {
    if (!space_lines.empty()) space_lines += '\n';
    space_lines += OneLine(space.id) + '\t' + OneLine(space.title);
  }
  const std::string text(query);
  const std::string answer = Take(state.api, state.api.command_bar(
      text.c_str(), lines.c_str(), shown ? static_cast<std::ptrdiff_t>(*shown) : -1, EngineName(state).c_str(),
      space_lines.c_str(), shown_space.c_str(), state.search_suggestions ? 1 : 0, scope.c_str()));
  std::istringstream in(answer);
  std::string line;
  std::getline(in, line);
  if (const std::vector<std::string> head = Split(line, '\t'); head.size() >= 4) {
    result.completion = head[0];
    result.scope = BarScope{head[1], head[2], head[3]};
  } else {
    result.completion = line;
  }
  while (std::getline(in, line)) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() < 5) continue;
    BarRow row{parts[0], std::nullopt, parts[2], parts[3], parts[4]};
    const long long tab = std::strtoll(parts[1].c_str(), nullptr, 10);
    if (tab >= 0 && static_cast<size_t>(tab) < tabs.size()) row.tab = static_cast<size_t>(tab);
    result.rows.push_back(std::move(row));
  }
  return result;
}

// ---- Settings sync ---------------------------------------------------------

namespace {
constexpr const char* kSyncLocal[] = {"settings.json", "keybindings.json", "sidebar.json"};

// This PC's files as they are now, for the next action.
void GiveSyncFiles(const State& state) {
  for (const char* name : kSyncLocal) {
    const std::optional<std::string> text = ReadFile(state.data_dir / name);
    state.api.sync_file((std::string("local/") + name).c_str(), text ? text->c_str() : nullptr, 0);
  }
  state.api.sync_file("local/archive.json", Take(state.api, state.api.archive_json()).c_str(), 0);
}

// Writes what the action left for this PC under `names`; what went wrong, empty for nothing.
std::string KeepSyncFiles(const State& state, std::initializer_list<const char*> names) {
  for (const char* name : names) {
    const std::string text = Take(state.api, state.api.sync_take((std::string("local/") + name).c_str()));
    std::string note = name;
    if (!text.empty() && !WriteAtomically(state.data_dir / name, text, &note)) return note;
  }
  return std::string();
}

void KeepSyncState(const State& state) {
  const std::string failure = KeepSyncFiles(state, {"sync-history.json", "sync.json"});
  if (!failure.empty()) Shared().last_save = failure;
}
}  // namespace

void LoadSync(const std::string& device, const std::string& seed) {
  const State& state = Shared();
  if (!state.loaded) return;
  const std::optional<std::string> kept = ReadFile(state.data_dir / "sync.json");
  const std::optional<std::string> history = ReadFile(state.data_dir / "sync-history.json");
  state.api.sync_load(kept ? kept->c_str() : nullptr, history ? history->c_str() : nullptr, device.c_str(), seed.c_str());
}

std::string SyncFolder() {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.sync_take("sync")) : std::string();
}

std::string SyncStatus() {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.sync_take("status")) : std::string();
}

std::string SyncShape() {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  GiveSyncFiles(state);
  return Take(state.api, state.api.sync_act("shape", "", 0));
}

SyncAnswer SyncAct(const std::string& action, const std::string& argument, const std::vector<SyncFile>& folder) {
  SyncAnswer answer;
  State& state = Shared();
  if (!state.loaded) return answer;
  GiveSyncFiles(state);
  for (const SyncFile& file : folder) {
    state.api.sync_file(("folder/" + file.name).c_str(), file.text ? file.text->c_str() : nullptr, file.arriving ? 1 : 0);
  }
  answer.does = Take(state.api, state.api.sync_act(action.c_str(), argument.c_str(), 0));
  if (answer.does == "write") {
    // The manifest last: a computer that reads it finds the files it names.
    for (const char* name : {"sidebar.json", "settings.json", "keybindings.json", "manifest.json"}) {
      answer.bundle.emplace_back(name, Take(state.api, state.api.sync_take((std::string("folder/") + name).c_str())));
    }
    KeepSyncFiles(state, {"keybindings.json"});
  } else if (answer.does == "apply") {
    // A sidebar the person replaces whole stays beside the new one, in case that was a slip.
    if (action != "poll") {
      std::error_code error;
      std::filesystem::copy_file(state.data_dir / "sidebar.json", state.data_dir / "sidebar-before-sync.json",
                                 std::filesystem::copy_options::overwrite_existing, error);
    }
    const std::string back = Take(state.api, state.api.sync_take("forget"));
    const std::string failure = KeepSyncFiles(state, {"settings.json", "keybindings.json", "sidebar.json"});
    if (!failure.empty()) {
      Take(state.api, state.api.sync_act("applied", failure.c_str(), 0));
      answer.does.clear();
      return answer;
    }
    if (!back.empty() && state.api.archive_forget(back.c_str()) > 0) SaveArchive(state);
    const std::optional<std::string> before = state.settings_text;
    ReadSettings(state);
    answer.settings = state.settings_text != before;
    return answer;
  }
  KeepSyncState(state);
  return answer;
}

void SyncApplied() {
  const State& state = Shared();
  if (!state.loaded) return;
  GiveSyncFiles(state);
  Take(state.api, state.api.sync_act("applied", "", 0));
  KeepSyncState(state);
}

void SyncWritten(const std::string& failure) {
  const State& state = Shared();
  if (!state.loaded) return;
  Take(state.api, state.api.sync_act("written", failure.c_str(), 0));
  KeepSyncState(state);
}

void ArchiveTab(const std::string& url, const std::string& title, const std::string& saved_id,
                const std::string& space, const std::string& reason) {
  State& state = Shared();
  if (!state.loaded) return;
  state.api.archive_add(url.c_str(), title.c_str(), saved_id.c_str(), space.c_str(), reason.c_str());
  SaveArchive(state);
}

std::optional<std::pair<std::string, std::string>> RestoreLastClosedTab(const std::string& space) {
  State& state = Shared();
  if (!state.loaded) return std::nullopt;
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  const std::string answer = Take(state.api, state.api.archive_restore_last(settings, space.c_str()));
  if (answer.empty()) return std::nullopt;
  SaveArchive(state);
  const size_t tab = answer.find('\t');
  if (tab == std::string::npos) return std::make_pair(answer, std::string());
  return std::make_pair(answer.substr(0, tab), answer.substr(tab + 1));
}

std::vector<HistoryRow> ArchivedTabs(int limit) {
  const State& state = Shared();
  if (!state.loaded) return {};
  std::vector<HistoryRow> rows;
  for (const std::string& line : Split(Take(state.api, state.api.archive_list(limit)), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() < 3 || parts[0].empty()) continue;
    rows.push_back({parts[0], parts[1], std::atoll(parts[2].c_str())});
  }
  return rows;
}

int ClearArchive() {
  State& state = Shared();
  if (!state.loaded) return 0;
  const int cleared = state.api.archive_clear();
  SaveArchive(state);
  return cleared;
}

bool RestoreArchived(const std::string& url) {
  State& state = Shared();
  if (!state.loaded || !state.api.archive_restore(url.c_str())) return false;
  SaveArchive(state);
  return true;
}

void SaveSiteVisits(State& state) {
  std::string note;
  if (!WriteAtomically(state.data_dir / "site-visits.json", Take(state.api, state.api.shield_json()), &note)) {
    state.last_save = "site-visits.json" + note;
  }
}

bool ShieldOn() { return Shared().loaded; }

ShieldDecision ShieldFor(const std::string& url) {
  State& state = Shared();
  if (!state.loaded) return {false, "internal", std::string()};
  std::optional<std::string> sidebar = ReadFile(state.data_dir / "sidebar.json");
  std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  if (!state.shield_read || sidebar != state.shield_sidebar || settings != state.shield_settings) {
    state.api.shield_refresh(sidebar ? sidebar->c_str() : nullptr, settings ? settings->c_str() : nullptr);
    state.shield_sidebar = std::move(sidebar);
    state.shield_settings = std::move(settings);
    state.shield_read = true;
  }
  const std::vector<std::string> f = Split(Take(state.api, state.api.shield_decide(url.c_str())), '\t');
  ShieldDecision decision;
  if (!f.empty() && f[0] == "shielded") {
    decision.shielded = true;
    if (f.size() > 1) decision.site = f[1];
  } else {
    if (f.size() > 1) decision.reason = f[1];
    if (f.size() > 2) decision.site = f[2];
  }
  return decision;
}

void SaveHistory() {
  State& state = Shared();
  if (!state.loaded) return;
  std::string note;
  if (!WriteAtomically(state.data_dir / "history.json", Take(state.api, state.api.history_json()), &note)) {
    state.last_save = "history.json" + note;
  }
}

void RecordVisit(const std::string& url, const std::string& title) {
  const State& state = Shared();
  if (!state.loaded) return;
  state.api.history_record(url.c_str(), title.c_str(), 0);
  SaveHistory();
  // A visit counts towards the shield too, as on the Mac (SiteShieldControl.visited).
  const double now = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
  if (Shared().api.shield_visit(url.c_str(), now) == 1) SaveSiteVisits(Shared());
}

void RecordTitle(const std::string& url, const std::string& title) {
  const State& state = Shared();
  if (!state.loaded) return;
  state.api.history_record(url.c_str(), title.c_str(), 1);
}

void RecordTyped(const std::string& url) {
  const State& state = Shared();
  if (!state.loaded) return;
  state.api.history_record(url.c_str(), nullptr, 2);
  SaveHistory();
}

std::string CleanUrl(std::string_view url) {
  const State& state = Shared();
  if (!state.loaded) return std::string(url);
  const std::string text(url);
  return Take(state.api, state.api.clean_url(text.c_str()));
}

PasteAndGoOutcome PasteAndGo(bool typing, const std::optional<std::string>& clipboard) {
  using Kind = PasteAndGoOutcome::Kind;
  const State& state = Shared();
  if (!state.loaded) {
    if (typing) return {Kind::kPaste, std::string()};
    const std::string line = clipboard ? PasteLine(*clipboard) : std::string();
    if (line.empty()) return {Kind::kNothing, std::string()};
    return {LooksLikeUrl(line) ? Kind::kAddress : Kind::kSearch, line};
  }
  const std::string answer = Take(state.api, state.api.paste_and_go(typing ? 1 : 0, clipboard ? clipboard->c_str() : nullptr));
  const size_t tab = answer.find('\t');
  const std::string kind = answer.substr(0, tab);
  const std::string line = tab == std::string::npos ? std::string() : answer.substr(tab + 1);
  if (kind == "paste") return {Kind::kPaste, std::string()};
  if (kind == "address" && !line.empty()) return {Kind::kAddress, line};
  if (kind == "search" && !line.empty()) return {Kind::kSearch, line};
  return {Kind::kNothing, std::string()};
}

std::string MarkdownLink(const std::string& name, const std::string& title, const std::string& url) {
  const State& state = Shared();
  if (!state.loaded) return MarkdownLinkFor(name, title, url);
  return Take(state.api, state.api.markdown_link(name.c_str(), title.c_str(), url.c_str()));
}

std::string QuoteLink(const std::string& selection, const std::string& url) {
  const State& state = Shared();
  if (!state.loaded) return QuoteLinkFor(selection, url);
  return Take(state.api, state.api.quote_link(selection.c_str(), url.c_str()));
}

std::vector<SettingRow> SettingsRows(const std::string& profile) {
  const State& state = Shared();
  if (!state.loaded) return {};
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  std::vector<SettingRow> rows;
  for (const std::string& line : Split(Take(state.api, state.api.settings_page(settings ? settings->c_str() : nullptr, profile.c_str())), '\n')) {
    const std::vector<std::string> f = Split(line, '\t');
    if (f.size() < 7 || f[1].empty()) continue;
    SettingRow row{f[0], f[1], f[2], f[3], f[4], f[5], {}};
    for (const std::string& option : Split(f[6], '|')) {
      const size_t equals = option.find('=');
      if (equals != std::string::npos) row.options.emplace_back(option.substr(0, equals), option.substr(equals + 1));
    }
    rows.push_back(std::move(row));
  }
  return rows;
}

std::vector<SettingRow> EngineSettingsRows(const EngineSettings& engine) {
  const State& state = Shared();
  if (!state.loaded) return {};
  std::vector<SettingRow> rows;
  for (const std::string& line :
       Split(Take(state.api, state.api.engine_settings_rows(engine.dns_mode.c_str(), engine.dns_templates.c_str(),
                                                            engine.dns_managed ? 1 : 0, engine.spell_check ? 1 : 0)),
             '\n')) {
    const std::vector<std::string> f = Split(line, '\t');
    if (f.size() < 7 || f[1].empty()) continue;
    SettingRow row{f[0], f[1], f[2], f[3], f[4], f[5], {}};
    for (const std::string& option : Split(f[6], '|')) {
      const size_t equals = option.find('=');
      if (equals != std::string::npos) row.options.emplace_back(option.substr(0, equals), option.substr(equals + 1));
    }
    rows.push_back(std::move(row));
  }
  return rows;
}

std::optional<std::pair<std::string, std::string>> SecureDNSChange(const std::string& value) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  const std::string text = Take(state.api, state.api.engine_setting("secureDNS", value.c_str()));
  const size_t tab = text.find('\t');
  if (text.empty() || tab == std::string::npos) return std::nullopt;
  return std::make_pair(text.substr(0, tab), text.substr(tab + 1));
}

std::optional<bool> SpellCheckChange(const std::string& value) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  const std::string text = Take(state.api, state.api.engine_setting("spellCheck", value.c_str()));
  if (text == "true") return true;
  if (text == "false") return false;
  return std::nullopt;
}

std::string SecureDNSLine(const std::string& mode, const std::string& templates) {
  const State& state = Shared();
  if (!state.loaded) return mode.empty() ? std::string("unset") : mode;
  return Take(state.api, state.api.secure_dns_line(mode.c_str(), templates.c_str()));
}

namespace {

std::optional<LensRect> ReadLensRect(const std::vector<std::string>& f, size_t from) {
  if (f.size() < from + 4) return std::nullopt;
  try {
    return LensRect{std::stod(f[from]), std::stod(f[from + 1]), std::stod(f[from + 2]), std::stod(f[from + 3])};
  } catch (...) {
    return std::nullopt;
  }
}

std::string LensText(const LensRect& r) {
  std::ostringstream out;
  out << r.x << '\t' << r.y << '\t' << r.width << '\t' << r.height;
  return out.str();
}

}  // namespace

bool PageLensAllows(const std::string& url, bool is_private) {
  const State& state = Shared();
  return state.loaded && state.api.page_lens_allows(url.c_str(), is_private ? 1 : 0) != 0;
}

std::optional<LensRect> PageLensPlace(double x, double y, double width, double height) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  return ReadLensRect(Split(Take(state.api, state.api.page_lens_place(x, y, width, height)), '\t'), 0);
}

std::optional<LensRect> PageLensKey(const LensRect& lens, const std::string& key, bool shift, double width,
                                    double height) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  return ReadLensRect(
      Split(Take(state.api, state.api.page_lens_key(LensText(lens).c_str(), key.c_str(), shift ? 1 : 0, width, height)),
            '\t'),
      0);
}

std::optional<LensCapture> PageLensCapture(const LensRect& lens, double width, double height,
                                           const std::string& metrics, double backing_scale) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  const std::vector<std::string> f = Split(
      Take(state.api, state.api.page_lens_capture(LensText(lens).c_str(), width, height, metrics.c_str(), backing_scale)),
      '\t');
  const std::optional<LensRect> sample = ReadLensRect(f, 0);
  const std::optional<LensRect> clip = ReadLensRect(f, 4);
  if (!sample || !clip || f.size() < 9) return std::nullopt;
  try {
    return LensCapture{*sample, *clip, std::stod(f[8])};
  } catch (...) {
    return std::nullopt;
  }
}

std::string PageLensMetricsScript() {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.page_lens_metrics_script()) : std::string();
}

std::string PageLensPage(int width, int height, const std::string& mark) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.page_lens_page(width, height, mark.c_str())) : std::string();
}

bool ChangeSetting(const std::string& key, const std::string& value) {
  State& state = Shared();
  if (!state.loaded) return false;
  // Sharing favorites reshapes sidebar.json as well, as the bar's command does.
  if (key == "sharedFavorites") {
    if (value != "0" && value != "1") return false;
    return SetSharedFavorites(value == "1");
  }
  const std::filesystem::path path = state.data_dir / "settings.json";
  const std::optional<std::string> settings = ReadFile(path);
  const std::string written =
      Take(state.api, state.api.settings_set(settings ? settings->c_str() : nullptr, key.c_str(), value.c_str()));
  std::string note;
  if (written.empty() || !WriteAtomically(path, written, &note)) return false;
  ReadSettings(state);
  return true;
}

std::string PictureInPictureScript() {
  const State& state = Shared();
  if (!state.loaded) return kPictureInPictureScript;
  return Take(state.api, state.api.picture_in_picture_script());
}

std::string AutoPictureInPictureScript(const std::string& url) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  const char* settings = state.settings_text ? state.settings_text->c_str() : nullptr;
  return Take(state.api, state.api.auto_picture_in_picture(settings, url.c_str()));
}

std::string PictureInPictureNote(const std::string* answer) {
  const State& state = Shared();
  if (!state.loaded) return PictureInPictureNoteFor(answer);
  return Take(state.api, state.api.picture_in_picture_note(answer ? answer->c_str() : nullptr));
}

std::string PauseMediaScript() {
  const State& state = Shared();
  if (!state.loaded) return kPauseMediaScript;
  return Take(state.api, state.api.pause_media_script());
}

std::string PauseMediaToast(const std::string& answers) {
  const State& state = Shared();
  if (!state.loaded) return PauseMediaToastFor(answers);
  return Take(state.api, state.api.pause_media_toast(answers.c_str()));
}

std::string SavePageName(const std::string& title) {
  const State& state = Shared();
  if (!state.loaded) return SavePageNameFor(title);
  return Take(state.api, state.api.save_page_name(title.c_str()));
}

bool SavePageSingleFile(const std::string& path) {
  const State& state = Shared();
  if (!state.loaded) return SavePageSingleFileFor(path);
  return state.api.save_page_single_file(path.c_str()) != 0;
}

bool IncognitoAllows(const std::string& command) {
  const State& state = Shared();
  if (!state.loaded) return IncognitoAllowsFor(command);
  return state.api.incognito_allows(command.c_str()) != 0;
}

IncognitoLook StrongholdWindowLook() {
  const State& state = Shared();
  // Midnight, as ArgoCore's StrongholdWindow.look works it out.
  IncognitoLook look{"Stronghold", "#1C2541", "#373F58", "#F4F4F6", "#A9ACB7", "#3C445C"};
  if (!state.loaded) return look;
  const std::vector<std::string> parts = Split(Take(state.api, state.api.stronghold_look()), '\t');
  if (parts.size() == 6) look = IncognitoLook{parts[0], parts[1], parts[2], parts[3], parts[4], parts[5]};
  return look;
}

bool StrongholdShields(const std::string& url) {
  const State& state = Shared();
  // Without ArgoCore, every http(s) page: Stronghold never gets weaker.
  if (!state.loaded) return url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0;
  return state.api.stronghold_shields(url.c_str()) != 0;
}

std::vector<LibraryPageInfo> LibraryPages() {
  const State& state = Shared();
  std::vector<LibraryPageInfo> pages;
  if (state.loaded) {
    for (const std::string& line : Split(Take(state.api, state.api.library_pages()), '\n')) {
      const std::vector<std::string> parts = Split(line, '\t');
      if (parts.size() == 5) pages.push_back({parts[0], parts[1], parts[2], parts[3], parts[4]});
    }
  }
  if (pages.empty()) {
    // As ArgoCore's LibraryPage words them.
    pages = {{"downloads", "Downloads", "download", "downloads", "Search downloads"},
             {"media", "Media", "file", "files", "Search media"},
             {"archive", "Archived tabs", "tab", "tabs", "Search archived tabs"},
             {"spaces", "Spaces", "space", "spaces", "Search spaces"}};
  }
  return pages;
}

std::vector<std::string> LibraryFolders() {
  const State& state = Shared();
  const std::vector<std::string> every = {"documents", "desktop", "screenshots", "downloads"};
  if (!state.loaded) return every;
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  std::vector<std::string> folders;
  for (const std::string& line : Split(Take(state.api, state.api.library_folders(settings ? settings->c_str() : nullptr)), '\n')) {
    if (!line.empty()) folders.push_back(line);
  }
  return folders;
}

std::vector<MediaFile> LibraryMedia(const std::vector<MediaFile>& files, int limit) {
  const State& state = Shared();
  std::vector<MediaFile> shown;
  if (!state.loaded) {
    // Without ArgoCore: pictures and videos by their extension, newest first (nothing is hidden: none can be).
    auto lower = [](std::string s) {
      for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
      return s;
    };
    static const std::vector<std::string> pictures = {"png", "jpg", "jpeg", "gif", "heic", "heif", "webp",
                                                      "tiff", "tif", "bmp", "avif"};
    static const std::vector<std::string> videos = {"mov", "mp4", "m4v"};
    std::set<std::string> seen;
    for (const MediaFile& file : files) {
      const size_t slash = file.path.find_last_of("/\\");
      const std::string name = file.path.substr(slash == std::string::npos ? 0 : slash + 1);
      const size_t dot = name.rfind('.');
      if (name.empty() || name[0] == '.' || dot == std::string::npos) continue;
      const std::string extension = lower(name.substr(dot + 1));
      const bool video = std::find(videos.begin(), videos.end(), extension) != videos.end();
      if (!video && std::find(pictures.begin(), pictures.end(), extension) == pictures.end()) continue;
      if (!seen.insert(file.path).second) continue;
      shown.push_back({file.path, file.date, video});
    }
    std::sort(shown.begin(), shown.end(), [](const MediaFile& a, const MediaFile& b) {
      return a.date != b.date ? a.date > b.date : a.path < b.path;
    });
    if (shown.size() > static_cast<size_t>((std::max)(0, limit))) shown.resize((std::max)(0, limit));
    return shown;
  }
  std::string lines;
  for (const MediaFile& file : files) {
    if (file.path.find_first_of("\t\n") != std::string::npos) continue;
    lines += file.path + '\t' + std::to_string(file.date) + '\n';
  }
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  for (const std::string& line :
       Split(Take(state.api, state.api.library_media(lines.c_str(), settings ? settings->c_str() : nullptr, limit)), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() != 3) continue;
    shown.push_back({parts[0], std::atoll(parts[1].c_str()), parts[2] == "1"});
  }
  return shown;
}

std::pair<std::string, std::vector<TaskRow>> TaskManagerRows(const std::vector<EngineTask>& tasks) {
  const State& state = Shared();
  std::pair<std::string, std::vector<TaskRow>> page;
  auto clean = [](std::string s) {
    for (char& c : s) {
      if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    }
    return s;
  };
  if (!state.loaded) {
    // Without ArgoCore: the engine's own titles, in its order, memory in MB.
    long long total = 0;
    for (const EngineTask& task : tasks) {
      total += (std::max)(0LL, task.memory);
      char memory[32], cpu[32];
      std::snprintf(memory, sizeof memory, "%.1f MB", (std::max)(0LL, task.memory) / 1e6);
      std::snprintf(cpu, sizeof cpu, "%.1f%%", task.cpu);
      page.second.push_back({task.id, task.type == 1 ? "Browser" : "Process", clean(task.title), memory, cpu,
                             task.killable && task.type != 1});
    }
    char summary[64];
    std::snprintf(summary, sizeof summary, "%zu %s, %.1f MB", tasks.size(), tasks.size() == 1 ? "process" : "processes",
                  total / 1e6);
    page.first = summary;
    return page;
  }
  std::string lines;
  for (const EngineTask& task : tasks) {
    lines += std::to_string(task.id) + '\t' + std::to_string(task.type) + '\t' + clean(task.title) + '\t' +
             std::to_string(task.cpu) + '\t' + std::to_string(task.processors) + '\t' + std::to_string(task.memory) +
             '\t' + (task.killable ? "1" : "0") + '\n';
  }
  const std::vector<std::string> out = Split(Take(state.api, state.api.task_manager_rows(lines.c_str())), '\n');
  if (!out.empty()) page.first = out[0];
  for (size_t i = 1; i < out.size(); ++i) {
    const std::vector<std::string> parts = Split(out[i], '\t');
    if (parts.size() != 6) continue;
    page.second.push_back({std::atoll(parts[0].c_str()), parts[1], parts[2], parts[3], parts[4], parts[5] == "1"});
  }
  return page;
}

bool HideMedia(const std::string& path) { return !path.empty() && ChangeSetting("mediaHide", path); }

std::string DeveloperSubtitle(const std::string& url) {
  const State& state = Shared();
  if (!state.loaded || url.rfind("http", 0) != 0) return std::string();
  return Take(state.api, state.api.developer_subtitle(state.settings_text ? state.settings_text->c_str() : nullptr,
                                                      url.c_str()));
}

std::string AskScript() {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.ask_script());
}

bool AskCanOffer(const std::string& url, bool incognito) {
  const State& state = Shared();
  return state.loaded && state.api.ask_can_offer(url.c_str(), incognito ? 1 : 0) != 0;
}

std::string Ask(const std::string& evaluation, const std::string& url, const std::optional<std::string>& question,
                bool incognito) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.ask(state.settings_text ? state.settings_text->c_str() : nullptr,
                                       evaluation.empty() ? nullptr : evaluation.c_str(), url.c_str(),
                                       question ? question->c_str() : nullptr, incognito ? 1 : 0));
}

std::string AskModelRequest(const std::string& evaluation, const std::string& url,
                            const std::optional<std::string>& question, bool incognito,
                            const std::optional<std::string>& form, int input_limit) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.ask_model_request(state.settings_text ? state.settings_text->c_str() : nullptr,
                                                     evaluation.empty() ? nullptr : evaluation.c_str(), url.c_str(),
                                                     question ? question->c_str() : nullptr, incognito ? 1 : 0,
                                                     form ? form->c_str() : nullptr, input_limit));
}

std::string AskModelAnswer(const std::string& request, const std::string& output) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.ask_model_answer(request.c_str(), output.c_str()));
}

std::string TidyTitleRequest(const std::string& title, const std::string& url, const std::string& language,
                             bool compact) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.tidy_title_request(state.settings_text ? state.settings_text->c_str() : nullptr,
                                                      title.c_str(), url.c_str(), language.c_str(), compact ? 1 : 0));
}

std::string TidyTitleName(const std::string& output, const std::string& shown, int room) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.tidy_title_name(output.c_str(), shown.c_str(), room));
}

std::string TidyDownloadRequest(const std::string& file, const std::string& title, const std::string& url,
                                const std::string& download_url, const std::string& language) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.tidy_download_request(state.settings_text ? state.settings_text->c_str() : nullptr,
                                                         file.c_str(), title.c_str(), url.c_str(), download_url.c_str(),
                                                         language.c_str()));
}

std::string TidyDownloadName(const std::string& output, const std::string& original) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.tidy_download_name(output.c_str(), original.c_str()));
}

namespace {
std::string Lines(const std::vector<std::string>& lines) {
  std::string text;
  for (const std::string& line : lines) text += line + "\n";
  return text;
}
}  // namespace

bool TidyTabsOffers(int today, const std::vector<std::string>& loose,
                    const std::optional<std::vector<std::string>>& tidied) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::string tidied_text = tidied ? Lines(*tidied) : std::string();
  return state.api.tidy_tabs_offers(state.settings_text ? state.settings_text->c_str() : nullptr, today,
                                    Lines(loose).c_str(), tidied ? tidied_text.c_str() : nullptr) != 0;
}

std::string TidyTabsRequest(const std::vector<std::string>& tabs, const std::vector<std::string>& groups,
                            const std::optional<std::vector<std::string>>& tidied) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  const std::string tidied_text = tidied ? Lines(*tidied) : std::string();
  return Take(state.api, state.api.tidy_tabs_request(state.settings_text ? state.settings_text->c_str() : nullptr,
                                                     Lines(tabs).c_str(), Lines(groups).c_str(),
                                                     tidied ? tidied_text.c_str() : nullptr));
}

std::string TidyTabsPlan(const std::string& request, const std::string& output) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.tidy_tabs_plan(request.c_str(), output.c_str()));
}

std::string InstantLinksRequest(const std::string& phrase) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.instant_links_request(state.settings_text ? state.settings_text->c_str() : nullptr,
                                                         phrase.c_str()));
}

std::string InstantLinksPlan(const std::string& output, const std::string& phrase) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.instant_links_plan(output.c_str(), phrase.c_str()));
}

std::string InstantLinksPage(const std::string& query) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.instant_links_page(query.c_str()));
}

std::string InstantLinksScript(int limit) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.instant_links_script(limit));
}

std::string InstantLinksResults(const std::string& json, int limit) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.instant_links_results(json.c_str(), limit));
}

namespace {

// The shell's list as ArgoCoreC reads it: "id\turl" a line.
std::string PopupList(const std::vector<BlockedPopup>& list) {
  std::string text;
  for (const BlockedPopup& popup : list) {
    if (popup.url.find_first_of("\t\n") != std::string::npos) continue;
    text += (text.empty() ? "" : "\n") + std::to_string(popup.id) + "\t" + popup.url;
  }
  return text;
}

std::optional<int> PopupId(const std::string& text) {
  try {
    size_t used = 0;
    const int id = std::stoi(text, &used);
    if (used == text.size()) return id;
  } catch (...) {
  }
  return std::nullopt;
}

}  // namespace

bool PopupBlocked(bool user_gesture, int disposition, bool allowed) {
  const State& state = Shared();
  if (state.loaded) return state.api.popup_blocks(user_gesture ? 1 : 0, disposition, allowed ? 1 : 0) != 0;
  // Without ArgoCore, the same rule: a new tab or window (3 to 6) that no click backs.
  return !user_gesture && !allowed && disposition >= 3 && disposition <= 6;
}

PopupMenu PopupsMenu(const std::vector<BlockedPopup>& list, const std::string& page) {
  PopupMenu menu;
  const State& state = Shared();
  if (!state.loaded) {
    // Without ArgoCore: each address once, as it is.
    std::set<std::string> seen;
    for (const BlockedPopup& popup : list) {
      if (seen.insert(popup.url).second) menu.rows.push_back({popup.id, popup.url});
    }
    if (menu.rows.empty()) return menu;
    const bool one = menu.rows.size() == 1;
    menu.button = one ? "Pop-up Blocked" : "Pop-ups Blocked";
    menu.heading = std::to_string(menu.rows.size()) + (one ? " Pop-up" : " Pop-ups") + " Blocked on This Page";
    if (!one) menu.open_all = "Open All " + std::to_string(menu.rows.size()) + " Pop-ups";
    return menu;
  }
  for (const std::string& line :
       Split(Take(state.api, state.api.popups_menu(PopupList(list).c_str(), page.c_str())), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() == 2 && parts[0] == "b") menu.button = parts[1];
    if (parts.size() == 2 && parts[0] == "h") menu.heading = parts[1];
    if (parts.size() == 2 && parts[0] == "a") menu.open_all = parts[1];
    if (parts.size() == 2 && parts[0] == "s") menu.allow = parts[1];
    if (parts.size() == 3 && parts[0] == "p") {
      if (const std::optional<int> id = PopupId(parts[1])) menu.rows.push_back({*id, parts[2]});
    }
  }
  return menu;
}

std::vector<std::string> OpenPopups(std::vector<BlockedPopup>& list, std::optional<int> id) {
  std::vector<std::string> open;
  const State& state = Shared();
  if (!state.loaded) {
    std::vector<BlockedPopup> left;
    for (const BlockedPopup& popup : list) {
      const bool picked = !id || popup.id == *id;
      if (picked && std::find(open.begin(), open.end(), popup.url) == open.end()) open.push_back(popup.url);
    }
    for (const BlockedPopup& popup : list) {
      if (std::find(open.begin(), open.end(), popup.url) == open.end()) left.push_back(popup);
    }
    list = left;
    return open;
  }
  std::vector<BlockedPopup> left;
  for (const std::string& line :
       Split(Take(state.api, state.api.popups_open(PopupList(list).c_str(), id ? *id : -1)), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() == 2 && parts[0] == "o") open.push_back(parts[1]);
    if (parts.size() == 3 && parts[0] == "r") {
      if (const std::optional<int> kept = PopupId(parts[1])) left.push_back({*kept, parts[2]});
    }
  }
  list = left;
  return open;
}

bool PopupsAllowed(const std::string& page) {
  const State& state = Shared();
  if (!state.loaded) return false;
  return state.api.popups_allowed(state.settings_text ? state.settings_text->c_str() : nullptr, page.c_str()) != 0;
}

bool PopupOpened(std::vector<BlockedPopup>& list, const std::string& url) {
  const size_t before = list.size();
  const State& state = Shared();
  if (!state.loaded) {
    std::erase_if(list, [&](const BlockedPopup& popup) { return popup.url == url; });
    return list.size() != before;
  }
  std::vector<BlockedPopup> left;
  for (const std::string& line :
       Split(Take(state.api, state.api.popups_opened(PopupList(list).c_str(), url.c_str())), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() != 2) continue;
    if (const std::optional<int> kept = PopupId(parts[0])) left.push_back({*kept, parts[1]});
  }
  list = left;
  return list.size() != before;
}

bool LinkPreviewMayOpen(const std::string& page, bool shift) {
  const State& state = Shared();
  if (!state.loaded) return false;
  return state.api.link_preview_may_open(state.settings_text ? state.settings_text->c_str() : nullptr, page.c_str(),
                                         shift ? 1 : 0) != 0;
}

std::string LinkPreviewHoverScript(double x, double y, const std::string& page) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.link_preview_hover_script(x, y, page.c_str()));
}

std::string LinkPreviewKind(const std::string& link, const std::string& page, bool shift, bool arc) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.link_preview_kind(link.c_str(), page.c_str(), shift ? 1 : 0, arc ? 1 : 0));
}

std::string LinkPreviewTarget(const std::string& raw, const std::string& base, bool https_only) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.link_preview_target(raw.c_str(), base.c_str(), https_only ? 1 : 0));
}

std::string LinkPreviewRequest(const std::string& url, const std::string& html, const std::string& page,
                               const std::string& language, bool compact) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.link_preview_request(state.settings_text ? state.settings_text->c_str() : nullptr,
                                                        url.c_str(), html.c_str(), page.c_str(), language.c_str(),
                                                        compact ? 1 : 0));
}

std::string LinkPreviewFake(const std::string& html) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.link_preview_fake(html.c_str()));
}

std::string LinkPreviewCard(const std::string& link, const std::string& title, const std::string& output) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.link_preview_card(link.c_str(), title.c_str(), output.c_str()));
}

std::string LinkPreviewPage(const std::string& page_state, const std::string& link, const std::string& card) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.link_preview_page(page_state.c_str(), link.c_str(), card.c_str()));
}

std::optional<BoostPage> BoostsForPage(const std::string& url) {
  const State& state = Shared();
  if (!state.loaded || url.rfind("http", 0) != 0) return std::nullopt;
  const std::optional<std::string> boosts = ReadFile(state.data_dir / "boosts.json");
  if (!boosts) return std::nullopt;
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  const std::string text = Take(state.api, state.api.boosts_page(boosts->c_str(), settings ? settings->c_str() : nullptr,
                                                                 url.c_str()));
  const size_t separator = text.find('\x1F');
  if (separator == std::string::npos) return std::nullopt;
  return BoostPage{text.substr(0, separator), text.substr(separator + 1)};
}

std::string BoostForSite(const std::string& url) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  const std::filesystem::path path = state.data_dir / "boosts.json";
  const std::optional<std::string> boosts = ReadFile(path);
  const std::string text = Take(state.api, state.api.boosts_for_site(boosts ? boosts->c_str() : nullptr, url.c_str()));
  const size_t line = text.find('\n');
  if (line == std::string::npos || line == 0) return std::string();
  const std::string written = text.substr(line + 1);
  std::string note;
  if ((!boosts || *boosts != written) && !WriteAtomically(path, written, &note)) return std::string();
  return text.substr(0, line);
}

std::string BoostEditorState(const std::string& id) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  const std::optional<std::string> boosts = ReadFile(state.data_dir / "boosts.json");
  if (!boosts) return std::string();
  return Take(state.api, state.api.boosts_editor(boosts->c_str(), id.c_str()));
}

bool ChangeBoost(const std::string& id, const std::string& key, const std::string& value) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path path = state.data_dir / "boosts.json";
  const std::optional<std::string> boosts = ReadFile(path);
  if (!boosts) return false;
  const std::string written =
      Take(state.api, state.api.boosts_change(boosts->c_str(), id.c_str(), key.c_str(), value.c_str()));
  std::string note;
  return !written.empty() && WriteAtomically(path, written, &note);
}

std::string BoostZapScript(ZapStep step) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.boost_zap(static_cast<std::int32_t>(step))) : std::string();
}

std::vector<BoostRow> BoostList() {
  const State& state = Shared();
  std::vector<BoostRow> rows;
  if (!state.loaded) return rows;
  const std::optional<std::string> boosts = ReadFile(state.data_dir / "boosts.json");
  if (!boosts) return rows;
  for (const std::string& line : Split(Take(state.api, state.api.boosts_list(boosts->c_str())), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() == 4) rows.push_back({parts[0], parts[1], parts[2], parts[3] == "1"});
  }
  return rows;
}

SiteControlsView SiteControlsFor(const std::string& address) {
  SiteControlsView view;
  const State& state = Shared();
  if (!state.loaded) {
    // Without ArgoCore: the actions and menu items the window has without settings.
    const std::string host = HostOf(address);
    const bool web = address.rfind("https://", 0) == 0 || address.rfind("http://", 0) == 0;
    view.title = !host.empty() ? host : address.rfind("file:", 0) == 0 ? "Local file" : "Browser page";
    view.secure = address.rfind("https://", 0) == 0;
    view.actions = {{"share", "Share"}, {"copyURL", "Copy URL"}, {"captureFullPage", "Capture Full Page"},
                    {"capturePortrait", "Capture in Portrait Mode"}};
    if (web) view.more = {{"clearCache", "Clear Cache"}, {"clearCookies", "Clear Cookies"}};
    view.more.emplace_back("privacySnapshot", "Privacy Snapshot");
    return view;
  }
  const ShieldDecision shield = ShieldFor(address);
  const char* decided = shield.shielded ? "shielded" : shield.reason == "siteOff" ? "siteOff" : "";
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  const std::optional<std::string> boosts = ReadFile(state.data_dir / "boosts.json");
  const std::string text = Take(state.api, state.api.site_controls(settings ? settings->c_str() : nullptr,
                                                                    boosts ? boosts->c_str() : nullptr,
                                                                    address.c_str(), decided));
  for (const std::string& line : Split(text, '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.empty()) continue;
    if (parts[0] == "title" && parts.size() == 2) view.title = parts[1];
    else if (parts[0] == "secure" && parts.size() == 2) view.secure = parts[1] == "1";
    else if (parts[0] == "action" && parts.size() == 3) view.actions.emplace_back(parts[1], parts[2]);
    else if (parts[0] == "boost" && parts.size() == 5) view.boosts.push_back({parts[1], parts[2], parts[3], parts[4] == "1"});
    else if (parts[0] == "row" && parts.size() == 5) view.rows.push_back({parts[1], parts[2], parts[3], parts[4] == "1"});
    else if (parts[0] == "more" && parts.size() == 3) view.more.emplace_back(parts[1], parts[2]);
  }
  return view;
}

bool ToggleFiltersOnSite(const std::string& page) {
  State& state = Shared();
  if (!ChangeSetting("filtersSite", page)) return false;
  const std::optional<std::string> settings = ReadFile(state.data_dir / "settings.json");
  state.api.blocker_pause(settings ? settings->c_str() : nullptr);
  return true;
}

bool FiltersOnSite(const std::string& page) {
  const SiteControlsView view = SiteControlsFor(page);
  for (const SiteSwitch& row : view.rows) {
    if (row.key == "filtersSite") return row.on;
  }
  return false;
}

std::vector<MeetingCalendar> MeetingCalendars(const std::string& shown_space) {
  std::vector<MeetingCalendar> calendars;
  const State& state = Shared();
  if (!state.loaded) return calendars;
  const std::optional<std::string> sidebar = ReadFile(state.data_dir / "sidebar.json");
  const std::string text =
      Take(state.api, state.api.meeting_calendars(sidebar ? sidebar->c_str() : nullptr, shown_space.c_str()));
  for (const std::string& line : Split(text, '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() == 2 && !parts[1].empty()) calendars.push_back({parts[0], parts[1]});
  }
  return calendars;
}

std::string MeetingScript() {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.meeting_script()) : std::string();
}

MeetingAnswer MeetingFrom(const std::string& answer) {
  MeetingAnswer decided;
  const State& state = Shared();
  if (!state.loaded) return decided;
  const std::vector<std::string> parts = Split(Take(state.api, state.api.meeting_decide(answer.c_str())), '\t');
  if (parts.empty()) return decided;
  decided.state = parts[0];
  if (parts[0] == "join" && parts.size() == 3) {
    decided.url = parts[1];
    decided.title = parts[2];
  }
  return decided;
}

bool ProofAllows(const std::string& url, bool is_private) {
  const State& state = Shared();
  return state.loaded && state.api.proof_allows(url.c_str(), is_private ? 1 : 0) != 0;
}

bool ProofOn() {
  const State& state = Shared();
  return state.loaded && state.api.proof_on(state.settings_text ? state.settings_text->c_str() : nullptr) != 0;
}

bool ProofAutomatic(const std::string& page) {
  const State& state = Shared();
  return state.loaded &&
         state.api.proof_automatic(state.settings_text ? state.settings_text->c_str() : nullptr, page.c_str()) != 0;
}

bool ToggleProofSite(const std::string& page) { return ChangeSetting("proofSite", page); }

std::string ProofPageScript(const std::filesystem::path& folder) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  const std::optional<std::string> bridge = ReadFile(folder / "bridge.js");
  const std::optional<std::string> editor = ReadFile(folder / "editor.js");
  const std::optional<std::string> rewrite = ReadFile(folder / "rewrite.js");
  return Take(state.api, state.api.proof_page_script(bridge ? bridge->c_str() : nullptr, editor ? editor->c_str() : nullptr,
                                                     rewrite ? rewrite->c_str() : nullptr));
}

ProofRequest ProofRequestFrom(const std::string& raw) {
  ProofRequest request;
  const State& state = Shared();
  if (!state.loaded) return request;
  const std::string line = Take(state.api, state.api.proof_request(raw.c_str()));
  const size_t first = line.find('\t');
  const size_t second = first == std::string::npos ? std::string::npos : line.find('\t', first + 1);
  if (second == std::string::npos) return request;
  request.kind = line.substr(0, first);
  request.id = std::atoi(line.substr(first + 1, second - first - 1).c_str());
  request.detail = line.substr(second + 1);
  return request;
}

bool ProofLearn(const std::string& word) {
  const State& state = Shared();
  if (!state.loaded) return false;
  const std::filesystem::path path = state.data_dir / "proof-words.json";
  const std::optional<std::string> file = ReadFile(path);
  const std::string written = Take(state.api, state.api.proof_learned(word.c_str(), file ? file->c_str() : nullptr));
  std::string note;
  return !written.empty() && WriteAtomically(path, written, &note);
}

ProofReply ProofReplyFor(const std::string& raw, const std::string* answer, int state_code) {
  ProofReply reply;
  const State& state = Shared();
  if (!state.loaded) return reply;
  const std::optional<std::string> words = ReadFile(state.data_dir / "proof-words.json");
  const std::string text = Take(state.api, state.api.proof_reply(raw.c_str(), answer ? answer->c_str() : nullptr,
                                                                words ? words->c_str() : nullptr, state_code));
  const size_t line = text.find('\n');
  if (line == std::string::npos) return reply;
  reply.summary = text.substr(0, line);
  reply.script = text.substr(line + 1);
  return reply;
}

std::string ProofCommandScript(const std::string& command) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.proof_command(command.c_str())) : std::string();
}

std::string ProofNotice(const std::string& command, const std::string* answer) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  return Take(state.api, state.api.proof_notice(command.c_str(), answer ? answer->c_str() : nullptr));
}

namespace {

PageQuestion QuestionFrom(const std::string& text) {
  PageQuestion question;
  const std::vector<std::string> parts = Split(text, '\n');
  if (parts.size() != 4) return question;
  question.title = parts[0];
  question.detail = parts[1];
  question.yes = parts[2];
  question.no = parts[3];
  return question;
}

}  // namespace

PageQuestion AskPermission(const std::string& origin, unsigned bits) {
  const State& state = Shared();
  return state.loaded ? QuestionFrom(Take(state.api, state.api.ask_permission(origin.c_str(), bits))) : PageQuestion();
}

PageQuestion AskMedia(const std::string& origin, unsigned bits) {
  const State& state = Shared();
  return state.loaded ? QuestionFrom(Take(state.api, state.api.ask_media(origin.c_str(), bits))) : PageQuestion();
}

PageQuestion AskSignIn(const std::string& host, int port, bool is_proxy, const std::string& navigated,
                       const std::string& origin) {
  const State& state = Shared();
  if (!state.loaded) return PageQuestion();
  return QuestionFrom(
      Take(state.api, state.api.ask_sign_in(host.c_str(), port, is_proxy ? 1 : 0, navigated.c_str(), origin.c_str())));
}

std::string AppLinkKind(const std::string& url) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.app_link(url.c_str())) : std::string("page");
}

PageQuestion AskOpenApp(const std::string& app, const std::string& page) {
  const State& state = Shared();
  return state.loaded ? QuestionFrom(Take(state.api, state.api.ask_app(app.c_str(), page.c_str()))) : PageQuestion();
}

std::string AppLinkHanded(const std::string& url) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.app_link_handed(url.c_str())) : std::string();
}

std::string FullScreenNotice(const std::string& page) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.full_screen_notice(page.c_str())) : "Press Esc to leave full screen";
}

PageQuestion AskPageTrouble(const std::string& url, int kind) {
  const State& state = Shared();
  if (state.loaded) return QuestionFrom(Take(state.api, state.api.page_trouble(url.c_str(), kind)));
  return kind == kPageHung ? PageQuestion{"This page isn\u2019t responding", "", "Reload", "Wait"}
                           : PageQuestion{"This page stopped working", "", "Reload", "Not Now"};
}

std::vector<PageBehind> PagesBehind(const std::string& history, bool forward, const std::vector<std::string>& earlier) {
  const State& state = Shared();
  std::vector<PageBehind> rows;
  if (!state.loaded) return rows;
  std::string before;
  for (const std::string& url : earlier) before += url + "\n";
  for (const std::string& line :
       Split(Take(state.api, state.api.history_rows(history.c_str(), forward ? 1 : 0, before.c_str())), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() == 3) rows.push_back({std::atoi(parts[0].c_str()), parts[1], parts[2]});
  }
  return rows;
}

std::string ProofDeskPage(const std::filesystem::path& folder) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  const std::optional<std::string> html = ReadFile(folder / "desk.html");
  const std::optional<std::string> css = ReadFile(folder / "desk.css");
  const std::optional<std::string> script = ReadFile(folder / "desk.js");
  const std::optional<std::string> bridge = ReadFile(folder / "bridge.js");
  return Take(state.api, state.api.proof_desk(html ? html->c_str() : nullptr, css ? css->c_str() : nullptr,
                                              script ? script->c_str() : nullptr, bridge ? bridge->c_str() : nullptr));
}

std::string ProofDeskMessage(const std::string& raw) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.proof_desk_message(raw.c_str())) : std::string();
}

std::string ProofInstructionPage(const std::filesystem::path& folder, const std::string& mark) {
  const State& state = Shared();
  if (!state.loaded) return std::string();
  const std::optional<std::string> rules = ReadFile(folder / "instruction.js");
  const std::optional<std::string> css = ReadFile(folder / "popup.css");
  return Take(state.api, state.api.proof_instruction_page(rules ? rules->c_str() : nullptr, css ? css->c_str() : nullptr,
                                                          mark.c_str()));
}

std::string ProofInstructionToken(const std::string& answer) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.proof_instruction_token(answer.c_str())) : std::string();
}

std::string ProofInstructionScript(const std::string& token, const std::string& style) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.proof_instruction_script(token.c_str(), style.c_str())) : std::string();
}

std::string ProofInstructionSpeech(const std::string& speech, const std::string& detail) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.proof_instruction_speech(speech.c_str(), detail.c_str())) : std::string();
}

SpeakStep SpeakKey(const std::string& state, const std::string& input) {
  SpeakStep step{state, std::string()};
  const State& shared = Shared();
  if (!shared.loaded) return step;
  const std::vector<std::string> f = Split(Take(shared.api, shared.api.speak_key(state.c_str(), input.c_str())), '\t');
  if (f.size() == 2 && !f[0].empty()) step = SpeakStep{f[0], f[1]};
  return step;
}

int SpeakHoldDelayMs() {
  const State& state = Shared();
  return state.loaded ? state.api.speak_hold_delay() : 300;
}

bool SpeakAllows(const std::string& url) {
  const State& state = Shared();
  return state.loaded && state.api.speak_allows(url.c_str()) != 0;
}

std::string SpeakScript(const std::string& kind, const std::string& token, const std::string& text) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.speak_script(kind.c_str(), token.c_str(), text.c_str())) : std::string();
}

std::optional<SpeakTarget> SpeakTargetFrom(const std::string& answer, double zoom, double width, double height) {
  const State& state = Shared();
  if (!state.loaded) return std::nullopt;
  const std::vector<std::string> f =
      Split(Take(state.api, state.api.speak_target(answer.c_str(), zoom, width, height)), '\t');
  if (f.size() != 5 || f[0].empty()) return std::nullopt;
  try {
    return SpeakTarget{f[0], std::stod(f[1]), std::stod(f[2]), std::stod(f[3]), std::stod(f[4])};
  } catch (...) {
    return std::nullopt;
  }
}

std::string SpeakTidy(const std::string& heard, bool is_private) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.speak_tidy(heard.c_str(), is_private ? 1 : 0)) : heard;
}

std::string SpeakPiece(const std::string& words, const std::string& before) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.speak_piece(words.c_str(), before.c_str())) : words;
}

SpeakOutcome SpeakOutcomeOf(const std::string& line) {
  const State& state = Shared();
  if (!state.loaded) return SpeakOutcome{false, "Argo Speak needs ArgoCore."};
  const std::string text = Take(state.api, state.api.speak_outcome(line.c_str()));
  if (text.size() < 2 || text[1] != '\t') return SpeakOutcome{false, std::string()};
  return SpeakOutcome{text[0] == '1', text.substr(2)};
}

std::string SpeakMessage(const std::string& error) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.speak_message(error.c_str())) : std::string();
}

std::vector<SettingRow> SpeakSettingsRows(const std::string& model, double progress, const std::string& error) {
  const State& state = Shared();
  if (!state.loaded) return {};
  std::vector<SettingRow> rows;
  for (const std::string& line :
       Split(Take(state.api, state.api.speak_settings_rows(model.c_str(), progress, error.c_str())), '\n')) {
    const std::vector<std::string> f = Split(line, '\t');
    if (f.size() < 7 || f[1].empty()) continue;
    SettingRow row{f[0], f[1], f[2], f[3], f[4], f[5], {}};
    for (const std::string& option : Split(f[6], '|')) {
      const size_t equals = option.find('=');
      if (equals != std::string::npos) row.options.emplace_back(option.substr(0, equals), option.substr(equals + 1));
    }
    rows.push_back(std::move(row));
  }
  return rows;
}

std::string SpeakPage(const std::string& mark) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.speak_page(mark.c_str())) : std::string();
}

std::string SpeakShow(const std::string& readout, const std::string& words, bool can_cancel, bool can_restore) {
  const State& state = Shared();
  return state.loaded ? Take(state.api, state.api.speak_show(readout.c_str(), words.c_str(), can_cancel ? 1 : 0,
                                                             can_restore ? 1 : 0))
                      : std::string();
}

IncognitoLook IncognitoWindowLook() {
  const State& state = Shared();
  IncognitoLook look{kIncognitoTitle, kIncognitoSidebar, kIncognitoShown, kIncognitoInk, kIncognitoSecondary,
                     kIncognitoDivider};
  if (!state.loaded) return look;
  const std::vector<std::string> parts = Split(Take(state.api, state.api.incognito_look()), '\t');
  if (parts.size() == 6) look = IncognitoLook{parts[0], parts[1], parts[2], parts[3], parts[4], parts[5]};
  return look;
}

}  // namespace argo::core
