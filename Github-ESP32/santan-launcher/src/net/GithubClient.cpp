#include "GithubClient.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <utility>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Missing include/secrets.h: copy include/secrets.example.h to include/secrets.h and fill it in."
#endif

#ifndef GITHUB_USER
#define GITHUB_USER "collinskimcie"
#endif
#ifndef GITHUB_TOKEN
#define GITHUB_TOKEN ""
#endif

static constexpr uint32_t REFRESH_MS = 10UL * 60UL * 1000UL;
static constexpr uint32_t RETRY_MS = 60UL * 1000UL;
static constexpr size_t MAX_REPOS = 30;
static constexpr size_t MAX_EVENTS = 20;

static SemaphoreHandle_t s_mtx = nullptr;
static GhData s_data;
static NetStatus s_status;
static uint32_t s_version = 0;
static volatile bool s_refresh = false;

struct Lock {
    Lock() { xSemaphoreTake(s_mtx, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(s_mtx); }
};

static void setStatus(NetState st, const String &msg)
{
    Lock l;
    s_status.state = st;
    s_status.message = msg;
}

// ---------------------------------------------------------------------------
// HTTP
// ---------------------------------------------------------------------------

// NOTE: the data is public, so certificate checking is skipped to keep this simple.
// That means the connection is encrypted but the server is not authenticated.
// To verify GitHub's certificate, replace setInsecure() with setCACertBundle()
// or setCACert() with the current root CA.
static bool getJson(const String &path, JsonDocument &doc, JsonDocument &filter, String &err)
{
    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.useHTTP10(true);          // avoids chunked encoding, so the stream parses cleanly
    http.setTimeout(12000);

    if (!http.begin(client, String("https://api.github.com") + path))
    {
        err = "http begin failed";
        return false;
    }

    http.addHeader("User-Agent", "santan-launcher-esp32");
    http.addHeader("Accept", "application/vnd.github+json");
    http.addHeader("X-GitHub-Api-Version", "2022-11-28");
    if (strlen(GITHUB_TOKEN) > 0)
    {
        http.addHeader("Authorization", String("Bearer ") + GITHUB_TOKEN);
    }

    const int code = http.GET();
    if (code != 200)
    {
        err = (code == 403 || code == 429) ? String("rate limited (HTTP ") + code + ")"
                                           : String("HTTP ") + code;
        http.end();
        return false;
    }

    const DeserializationError e =
        deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();

    if (e)
    {
        err = String("json: ") + e.c_str();
        return false;
    }
    return true;
}

static String clip(const char *s, size_t maxLen)
{
    String out(s ? s : "");
    if (out.length() > maxLen)
    {
        out = out.substring(0, maxLen - 1) + "~";
    }
    return out;
}

// ---------------------------------------------------------------------------
// Fetchers
// ---------------------------------------------------------------------------

static bool fetchProfile(GhProfile &p, String &err)
{
    JsonDocument filter, doc;
    filter["login"] = true;
    filter["name"] = true;
    filter["bio"] = true;
    filter["location"] = true;
    filter["created_at"] = true;
    filter["followers"] = true;
    filter["following"] = true;
    filter["public_repos"] = true;
    filter["public_gists"] = true;

    if (!getJson(String("/users/") + GITHUB_USER, doc, filter, err))
    {
        return false;
    }

    p.login = clip(doc["login"] | "", 40);
    p.name = clip(doc["name"] | "", 40);
    p.bio = clip(doc["bio"] | "", 160);
    p.location = clip(doc["location"] | "", 40);
    p.created = String(doc["created_at"] | "").substring(0, 10);
    p.followers = doc["followers"] | 0;
    p.following = doc["following"] | 0;
    p.publicRepos = doc["public_repos"] | 0;
    p.publicGists = doc["public_gists"] | 0;
    return true;
}

static bool fetchRepos(std::vector<GhRepo> &out, String &err)
{
    JsonDocument filter, doc;
    filter[0]["name"] = true;
    filter[0]["language"] = true;
    filter[0]["description"] = true;
    filter[0]["stargazers_count"] = true;
    filter[0]["forks_count"] = true;
    filter[0]["pushed_at"] = true;
    filter[0]["fork"] = true;

    const String path = String("/users/") + GITHUB_USER + "/repos?per_page=" + MAX_REPOS + "&sort=pushed";
    if (!getJson(path, doc, filter, err))
    {
        return false;
    }

    for (JsonObject r : doc.as<JsonArray>())
    {
        GhRepo repo;
        repo.name = clip(r["name"] | "", 40);
        repo.lang = clip(r["language"] | "", 20);
        repo.desc = clip(r["description"] | "", 140);
        repo.pushed = String(r["pushed_at"] | "").substring(0, 10);
        repo.stars = r["stargazers_count"] | 0;
        repo.forks = r["forks_count"] | 0;
        repo.fork = r["fork"] | false;
        out.push_back(std::move(repo));
    }
    return true;
}

static String describeEvent(const String &type, JsonObject pl)
{
    if (type == "PushEvent")
    {
        const int n = pl["size"] | 0;
        return n > 0 ? String("push ") + n + (n == 1 ? " commit" : " commits") : String("push");
    }
    if (type == "CreateEvent")
    {
        return String("create ") + (pl["ref_type"] | "") + " " + (pl["ref"] | "");
    }
    if (type == "DeleteEvent")
    {
        return String("delete ") + (pl["ref_type"] | "");
    }
    if (type == "WatchEvent") return "starred";
    if (type == "ForkEvent") return "forked";
    if (type == "PublicEvent") return "made public";
    if (type == "ReleaseEvent") return "release";
    if (type == "IssueCommentEvent") return "commented";
    if (type == "IssuesEvent") return String(pl["action"] | "") + " issue";
    if (type == "PullRequestEvent") return String(pl["action"] | "") + " PR";

    String t = type;
    t.replace("Event", "");
    t.toLowerCase();
    return t;
}

static bool fetchEvents(std::vector<GhEvent> &out, String &err)
{
    JsonDocument filter, doc;
    filter[0]["type"] = true;
    filter[0]["repo"]["name"] = true;
    filter[0]["created_at"] = true;
    filter[0]["payload"]["size"] = true;
    filter[0]["payload"]["action"] = true;
    filter[0]["payload"]["ref_type"] = true;
    filter[0]["payload"]["ref"] = true;

    const String path = String("/users/") + GITHUB_USER + "/events/public?per_page=" + MAX_EVENTS;
    if (!getJson(path, doc, filter, err))
    {
        return false;
    }

    for (JsonObject ev : doc.as<JsonArray>())
    {
        GhEvent e;
        const String type = ev["type"] | "";
        const String created = ev["created_at"] | "";
        if (created.length() >= 16)
        {
            e.when = created.substring(5, 10) + " " + created.substring(11, 16);
        }

        String repo = ev["repo"]["name"] | "";
        const int slash = repo.indexOf('/');
        e.repo = clip((slash >= 0 ? repo.substring(slash + 1) : repo).c_str(), 30);
        e.detail = describeEvent(type, ev["payload"]);
        out.push_back(std::move(e));
    }
    return true;
}

static bool fetchAll()
{
    setStatus(NetState::Fetching, "fetching github data");

    GhData tmp;
    String err;

    if (!fetchProfile(tmp.profile, err))
    {
        setStatus(NetState::Error, "profile: " + err);
        return false;
    }
    if (!fetchRepos(tmp.repos, err))
    {
        setStatus(NetState::Error, "repos: " + err);
        return false;
    }
    if (!fetchEvents(tmp.events, err))
    {
        setStatus(NetState::Error, "activity: " + err);
        return false;
    }

    Lock l;
    s_data = std::move(tmp);
    ++s_version;
    s_status.state = NetState::Ready;
    s_status.message = "ok";
    s_status.lastOkMs = millis();
    return true;
}

// ---------------------------------------------------------------------------
// Wi-Fi + task
// ---------------------------------------------------------------------------

static bool connectWifi()
{
    setStatus(NetState::Connecting, String("connecting to ") + WIFI_SSID);

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    const uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000)
    {
        vTaskDelay(250 / portTICK_PERIOD_MS);
    }

    if (WiFi.status() != WL_CONNECTED)
    {
        WiFi.disconnect();
        setStatus(NetState::Error, "wifi connect failed");
        return false;
    }

    Lock l;
    s_status.ssid = WIFI_SSID;
    return true;
}

static void netTask(void *)
{
    uint32_t lastFetch = 0;
    uint32_t retryAt = 0;
    bool fetched = false;

    for (;;)
    {
        if (WiFi.status() != WL_CONNECTED)
        {
            if (!connectWifi())
            {
                vTaskDelay(15000 / portTICK_PERIOD_MS);
                continue;
            }
        }

        const bool due = !fetched || s_refresh || (millis() - lastFetch > REFRESH_MS);
        if (due && millis() >= retryAt)
        {
            s_refresh = false;
            if (fetchAll())
            {
                fetched = true;
                lastFetch = millis();
            }
            else
            {
                retryAt = millis() + RETRY_MS;
            }
        }

        vTaskDelay(500 / portTICK_PERIOD_MS);
    }
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void gh_begin()
{
    if (s_mtx == nullptr)
    {
        s_mtx = xSemaphoreCreateMutex();
    }
    xTaskCreatePinnedToCore(netTask, "gh_net", 20480, nullptr, 1, nullptr, 0);
}

void gh_request_refresh()
{
    s_refresh = true;
}

NetStatus gh_status()
{
    NetStatus copy;
    {
        Lock l;
        copy = s_status;
    }
    if (WiFi.status() == WL_CONNECTED)
    {
        copy.ip = WiFi.localIP().toString();
        copy.rssi = WiFi.RSSI();
    }
    return copy;
}

bool gh_take(GhData &out, uint32_t &version)
{
    Lock l;
    if (version == s_version)
    {
        return false;
    }
    out = s_data;
    version = s_version;
    return true;
}
