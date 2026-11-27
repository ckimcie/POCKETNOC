// santan-launcher: eDEX-style GitHub dashboard.
// Boot log -> swipeable tabs: ME / REPO / LOG / LANG / NET.
// Display, touch and LVGL setup come from PULSEON's DisplayManager (LVGL 9.5).
// Wi-Fi and GitHub requests run in a background task (src/net/GithubClient.cpp);
// all LVGL calls stay on this thread.

#include <Arduino.h>
#include <lvgl.h>
#include <algorithm>
#include <utility>
#include <vector>

#include "display/DisplayManager.h"
#include "net/GithubClient.h"

static DisplayManager displayManager;

// ---------------------------------------------------------------------------
// Palette and fonts
// ---------------------------------------------------------------------------
static constexpr uint32_t COL_BG     = 0x04070a;
static constexpr uint32_t COL_GREEN  = 0x00e5a0;
static constexpr uint32_t COL_SOFT   = 0x5fd6b0;
static constexpr uint32_t COL_DIM    = 0x8fb8a8;
static constexpr uint32_t COL_WHITE  = 0xe8fff6;
static constexpr uint32_t COL_BTN_BG = 0x0b2a22;
static constexpr uint32_t COL_WARN   = 0xffb347;

static const lv_font_t *FONT_TERM  = &lv_font_unscii_8;      // enabled by setup.sh
static const lv_font_t *FONT_SMALL = &lv_font_montserrat_14;
static const lv_font_t *FONT_BIG   = &lv_font_montserrat_20; // enabled by setup.sh

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
static lv_obj_t *scr_boot = nullptr;
static lv_obj_t *scr_main = nullptr;
static lv_obj_t *scr_detail = nullptr;
static lv_obj_t *boot_log = nullptr;

static lv_obj_t *tab_me = nullptr;
static lv_obj_t *tab_repos = nullptr;
static lv_obj_t *tab_log = nullptr;
static lv_obj_t *tab_lang = nullptr;
static lv_obj_t *tab_net = nullptr;
static lv_obj_t *net_label = nullptr;

static lv_obj_t *detail_name = nullptr;
static lv_obj_t *detail_meta = nullptr;
static lv_obj_t *detail_desc = nullptr;

static GhData g_data;
static uint32_t g_version = 0;

// ---------------------------------------------------------------------------
// Small UI helpers
// ---------------------------------------------------------------------------
static lv_obj_t *make_screen(bool flexColumn)
{
    lv_obj_t *s = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(s, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s, 0, 0);
    lv_obj_set_style_radius(s, 0, 0);
    lv_obj_set_scrollbar_mode(s, LV_SCROLLBAR_MODE_OFF);
    if (flexColumn)
    {
        lv_obj_set_style_pad_all(s, 8, 0);
        lv_obj_set_style_pad_row(s, 6, 0);
        lv_obj_set_flex_flow(s, LV_FLEX_FLOW_COLUMN);
    }
    else
    {
        lv_obj_set_style_pad_all(s, 0, 0);
    }
    return s;
}

static lv_obj_t *make_label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

static void style_button(lv_obj_t *b)
{
    lv_obj_set_width(b, lv_pct(100));
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_BTN_BG), 0);
    lv_obj_set_style_border_color(b, lv_color_hex(COL_GREEN), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_radius(b, 4, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
}

static lv_obj_t *make_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_button_create(parent);
    style_button(b);
    lv_obj_set_height(b, 36);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, FONT_TERM, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(COL_GREEN), 0);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    return b;
}

static lv_obj_t *add_tab(lv_obj_t *tv, const char *name)
{
    lv_obj_t *t = lv_tabview_add_tab(tv, name);
    lv_obj_set_style_bg_color(t, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(t, 8, 0);
    lv_obj_set_style_pad_row(t, 6, 0);
    lv_obj_set_flex_flow(t, LV_FLEX_FLOW_COLUMN);
    return t;
}

static void placeholder(lv_obj_t *tab, const char *text)
{
    lv_obj_clean(tab);
    make_label(tab, text, FONT_TERM, COL_DIM);
}

// ---------------------------------------------------------------------------
// Repo detail screen
// ---------------------------------------------------------------------------
static void go_main(lv_event_t *)
{
    lv_screen_load_anim(scr_main, LV_SCREEN_LOAD_ANIM_MOVE_RIGHT, 250, 0, false);
}

static void on_repo_click(lv_event_t *e)
{
    const size_t idx = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    if (idx >= g_data.repos.size())
    {
        return;
    }
    const GhRepo &r = g_data.repos[idx];

    String meta = r.lang.length() ? r.lang : String("n/a");
    meta += "  *" + String(r.stars) + "  forks " + String(r.forks);
    meta += "\npushed " + r.pushed;
    if (r.fork)
    {
        meta += "\n(fork)";
    }

    lv_label_set_text(detail_name, r.name.c_str());
    lv_label_set_text(detail_meta, meta.c_str());
    lv_label_set_text(detail_desc, r.desc.length() ? r.desc.c_str() : "(no description)");
    lv_screen_load_anim(scr_detail, LV_SCREEN_LOAD_ANIM_MOVE_LEFT, 250, 0, false);
}

static void build_detail()
{
    scr_detail = make_screen(true);
    make_label(scr_detail, "santan@lab:~$ cat repo", FONT_TERM, COL_GREEN);
    detail_name = make_label(scr_detail, "", FONT_BIG, COL_WHITE);
    detail_meta = make_label(scr_detail, "", FONT_TERM, COL_SOFT);
    detail_desc = make_label(scr_detail, "", FONT_SMALL, COL_DIM);
    make_button(scr_detail, "cd ..", go_main);
}

// ---------------------------------------------------------------------------
// Tab contents (rebuilt whenever new GitHub data arrives)
// ---------------------------------------------------------------------------
static void rebuild_me()
{
    lv_obj_clean(tab_me);
    const GhProfile &p = g_data.profile;

    make_label(tab_me, "santan@lab:~$ whoami", FONT_TERM, COL_GREEN);
    make_label(tab_me, p.name.length() ? p.name.c_str() : p.login.c_str(), FONT_BIG, COL_WHITE);
    make_label(tab_me, (String("@") + p.login).c_str(), FONT_TERM, COL_GREEN);
    if (p.bio.length())
    {
        make_label(tab_me, p.bio.c_str(), FONT_SMALL, COL_DIM);
    }
    if (p.location.length())
    {
        make_label(tab_me, (String("loc  ") + p.location).c_str(), FONT_TERM, COL_SOFT);
    }
    String stats = "followers " + String(p.followers) + "\nfollowing " + String(p.following) +
                   "\nrepos     " + String(p.publicRepos) + "\ngists     " + String(p.publicGists) +
                   "\nsince     " + p.created;
    make_label(tab_me, stats.c_str(), FONT_TERM, COL_SOFT);
    make_label(tab_me, "swipe left for repos >>", FONT_TERM, COL_DIM);
}

static void rebuild_repos()
{
    lv_obj_clean(tab_repos);
    make_label(tab_repos, "santan@lab:~$ ls repos", FONT_TERM, COL_GREEN);

    if (g_data.repos.empty())
    {
        make_label(tab_repos, "no public repos", FONT_TERM, COL_DIM);
        return;
    }

    make_label(tab_repos,
               (String(g_data.profile.publicRepos) + " public, showing latest " + String(g_data.repos.size())).c_str(),
               FONT_TERM, COL_DIM);

    for (size_t i = 0; i < g_data.repos.size(); ++i)
    {
        const GhRepo &r = g_data.repos[i];

        lv_obj_t *b = lv_button_create(tab_repos);
        style_button(b);
        lv_obj_set_height(b, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_all(b, 6, 0);

        String text = r.name + "\n" + (r.lang.length() ? r.lang : String("-")) + "  *" + String(r.stars) + "  " + r.pushed;
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, text.c_str());
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(l, lv_pct(100));
        lv_obj_set_style_text_font(l, FONT_TERM, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(COL_GREEN), 0);

        lv_obj_add_event_cb(b, on_repo_click, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
    }
}

static void rebuild_log()
{
    lv_obj_clean(tab_log);
    make_label(tab_log, "santan@lab:~$ tail activity", FONT_TERM, COL_GREEN);

    if (g_data.events.empty())
    {
        make_label(tab_log, "no recent public activity", FONT_TERM, COL_DIM);
        return;
    }

    for (const GhEvent &e : g_data.events)
    {
        String line = e.when + "\n  " + e.detail + "\n  " + e.repo;
        make_label(tab_log, line.c_str(), FONT_TERM, COL_SOFT);
    }
}

static void rebuild_lang()
{
    lv_obj_clean(tab_lang);
    make_label(tab_lang, "santan@lab:~$ langs", FONT_TERM, COL_GREEN);

    std::vector<std::pair<String, int>> counts;
    for (const GhRepo &r : g_data.repos)
    {
        const String key = r.lang.length() ? r.lang : String("other");
        bool found = false;
        for (auto &c : counts)
        {
            if (c.first == key)
            {
                ++c.second;
                found = true;
                break;
            }
        }
        if (!found)
        {
            counts.emplace_back(key, 1);
        }
    }

    if (counts.empty())
    {
        make_label(tab_lang, "no data", FONT_TERM, COL_DIM);
        return;
    }

    std::sort(counts.begin(), counts.end(),
              [](const std::pair<String, int> &a, const std::pair<String, int> &b) { return a.second > b.second; });

    const int total = static_cast<int>(g_data.repos.size());
    const size_t shown = std::min<size_t>(counts.size(), 8);

    for (size_t i = 0; i < shown; ++i)
    {
        String text = counts[i].first + "  " + String(counts[i].second) + "/" + String(total);
        make_label(tab_lang, text.c_str(), FONT_TERM, COL_SOFT);

        lv_obj_t *bar = lv_bar_create(tab_lang);
        lv_obj_set_width(bar, lv_pct(100));
        lv_obj_set_height(bar, 8);
        lv_bar_set_range(bar, 0, total);
        lv_bar_set_value(bar, counts[i].second, LV_ANIM_OFF);
        lv_obj_set_style_radius(bar, 2, LV_PART_MAIN);
        lv_obj_set_style_radius(bar, 2, LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(bar, lv_color_hex(COL_BTN_BG), LV_PART_MAIN);
        lv_obj_set_style_bg_color(bar, lv_color_hex(COL_GREEN), LV_PART_INDICATOR);
    }
}

static void rebuild_all()
{
    rebuild_me();
    rebuild_repos();
    rebuild_log();
    rebuild_lang();
}

// ---------------------------------------------------------------------------
// NET tab
// ---------------------------------------------------------------------------
static void on_refresh(lv_event_t *)
{
    gh_request_refresh();
}

static void update_net_label()
{
    if (net_label == nullptr)
    {
        return;
    }

    const NetStatus s = gh_status();

    const char *state = "idle";
    switch (s.state)
    {
    case NetState::Connecting: state = "connecting"; break;
    case NetState::Fetching:   state = "fetching";   break;
    case NetState::Ready:      state = "online";     break;
    case NetState::Error:      state = "error";      break;
    default: break;
    }

    String lastOk = "never";
    if (s.lastOkMs != 0)
    {
        lastOk = String((millis() - s.lastOkMs) / 1000) + "s ago";
    }

    const String ssid = s.ssid.length() ? s.ssid : String("-");
    const String ip = s.ip.length() ? s.ip : String("-");
    String rssi = "-";
    if (s.ip.length())
    {
        rssi = String(s.rssi) + " dBm";
    }

    String text = String("state  ") + state + "\nssid   " + ssid + "\nip     " + ip +
                  "\nrssi   " + rssi + "\nlast   " + lastOk + "\n\n" + s.message;

    lv_label_set_text(net_label, text.c_str());
    lv_obj_set_style_text_color(net_label,
                                lv_color_hex(s.state == NetState::Error ? COL_WARN : COL_SOFT), 0);
}

// ---------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------
static void build_boot()
{
    scr_boot = make_screen(true);
    boot_log = make_label(scr_boot, "", FONT_TERM, COL_GREEN);
}

static void build_main()
{
    scr_main = make_screen(false);

    lv_obj_t *tv = lv_tabview_create(scr_main);
    lv_tabview_set_tab_bar_position(tv, LV_DIR_BOTTOM);
    lv_tabview_set_tab_bar_size(tv, 34);
    lv_obj_set_size(tv, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(tv, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_border_width(tv, 0, 0);

    lv_obj_t *bar = lv_tabview_get_tab_bar(tv);
    lv_obj_set_style_bg_color(bar, lv_color_hex(COL_BTN_BG), 0);
    lv_obj_set_style_text_font(bar, FONT_TERM, LV_PART_ITEMS);
    lv_obj_set_style_text_color(bar, lv_color_hex(COL_DIM), LV_PART_ITEMS);
    lv_obj_set_style_text_color(bar, lv_color_hex(COL_GREEN), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(bar, lv_color_hex(COL_BTN_BG), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(bar, lv_color_hex(COL_BG), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(bar, lv_color_hex(COL_GREEN), LV_PART_ITEMS | LV_STATE_CHECKED);

    tab_me    = add_tab(tv, "ME");
    tab_repos = add_tab(tv, "REPO");
    tab_log   = add_tab(tv, "LOG");
    tab_lang  = add_tab(tv, "LANG");
    tab_net   = add_tab(tv, "NET");

    placeholder(tab_me, "waiting for wifi...");
    placeholder(tab_repos, "waiting for wifi...");
    placeholder(tab_log, "waiting for wifi...");
    placeholder(tab_lang, "waiting for wifi...");

    make_label(tab_net, "santan@lab:~$ ifstatus", FONT_TERM, COL_GREEN);
    net_label = make_label(tab_net, "", FONT_TERM, COL_SOFT);
    make_button(tab_net, "refresh now", on_refresh);
}

static const char *const BOOT_LINES[] = {
    "[ ok ] mount /dev/lvgl",
    "[ ok ] display panel up",
    "[ ok ] touch controller up",
    "[ .. ] bring up wifi",
    "[ .. ] sync github/collinskimcie",
    "[ ok ] login: santan",
    "",
    "welcome back, Santan_",
};
static constexpr size_t BOOT_COUNT = sizeof(BOOT_LINES) / sizeof(BOOT_LINES[0]);

static void boot_tick(lv_timer_t *t)
{
    static size_t shown = 0;
    static String text;

    if (shown < BOOT_COUNT)
    {
        text += BOOT_LINES[shown];
        text += "\n";
        lv_label_set_text(boot_log, text.c_str());
        ++shown;
    }
    else
    {
        lv_screen_load_anim(scr_main, LV_SCREEN_LOAD_ANIM_FADE_IN, 400, 500, false);
        lv_timer_delete(t);
    }
}

// ---------------------------------------------------------------------------
// Arduino entry points
// ---------------------------------------------------------------------------
void setup()
{
    Serial.begin(115200);
    delay(500);
    Serial.println("\n[LAUNCHER] santan-launcher starting");

    if (!displayManager.begin())
    {
        Serial.println("[LAUNCHER] display init failed");
        return;
    }

    displayManager.setSleepEnabled(false);   // keep the dashboard on screen

    build_boot();
    build_main();
    build_detail();

    lv_screen_load(scr_boot);
    lv_timer_create(boot_tick, 450, nullptr);

    gh_begin();   // Wi-Fi + GitHub in a background task

    Serial.printf("[LAUNCHER] ui ready, display %dx%d\n",
                  static_cast<int>(lv_display_get_horizontal_resolution(displayManager.getDisplay())),
                  static_cast<int>(lv_display_get_vertical_resolution(displayManager.getDisplay())));
}

void loop()
{
    lv_timer_handler();

    static uint32_t lastPoll = 0;
    if (millis() - lastPoll > 500)
    {
        lastPoll = millis();

        GhData fresh;
        uint32_t ver = g_version;
        if (gh_take(fresh, ver))
        {
            g_data = std::move(fresh);
            g_version = ver;
            rebuild_all();
        }
        update_net_label();
    }

    delay(5);
}
