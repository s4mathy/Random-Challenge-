#include "data.hpp"
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <algorithm>
#include <ctime>
#include <random>
#include <vector>

using namespace geode::prelude;

namespace rc {
    static constexpr auto ONLINE_URL =
        "https://raw.githubusercontent.com/s4mathy/random-challenge-/main/online/challenges.json";

    char const* levelName(int id) {
        static char const* names[LEVELS] = {
            "Stereo Madness", "Back On Track", "Polargeist", "Dry Out", "Base After Base",
            "Cant Let Go", "Jumper", "Time Machine", "Cycles", "xStep", "Clutterfunk",
            "Theory of Everything", "Electroman Adventures", "Clubstep", "Electrodynamix",
            "Hexagon Force", "Blast Processing", "Theory of Everything 2",
            "Geometrical Dominator", "Deadlocked", "Fingerdash", "Dash"
        };
        return id >= 1 && id <= LEVELS ? names[id - 1] : "?";
    }

    char const* diffName(int diff) {
        static char const* names[5] = { "Easy", "Normal", "Hard", "Extreme", "Chaos" };
        return names[std::clamp(diff, 0, 4)];
    }

    // Numero de dia segun la fecha local
    int today() {
        std::time_t now = std::time(nullptr);
        std::tm tm = *std::localtime(&now);
        int y = tm.tm_year + 1900, m = tm.tm_mon + 1, d = tm.tm_mday;
        y -= m <= 2;
        int era = y / 400, yoe = y - era * 400;
        int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
        return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    }

    static std::string dateText() {
        std::time_t now = std::time(nullptr);
        char buf[16];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d", std::localtime(&now));
        return buf;
    }

    static int getInt(matjson::Value const& v, char const* key, int def) {
        return static_cast<int>(v[key].asInt().unwrapOr(def));
    }

    static bool valid(Challenge const& c) {
        return c.level >= 1 && c.level <= LEVELS && c.target >= 1 && c.target <= 100 &&
            c.attempts >= 0 && c.attempts <= 9999 && c.seconds >= 0 && c.seconds <= 36000 &&
            c.diff >= 0 && c.diff <= 4;
    }

    static Challenge fromJson(matjson::Value const& v) {
        Challenge c;
        c.level = getInt(v, "level", 0);
        c.target = getInt(v, "target", 100);
        c.attempts = getInt(v, "attempts", 0);
        c.seconds = getInt(v, "time", 0);
        c.noPause = v["nopause"].asBool().unwrapOr(false);
        c.diff = getInt(v, "diff", 1);
        c.kind = v["kind"].asString().unwrapOr("random");
        c.usedAttempts = getInt(v, "usedAttempts", 0);
        c.usedSeconds = v["usedSeconds"].asDouble().unwrapOr(0);
        c.day = getInt(v, "day", 0);
        return c;
    }

    static matjson::Value toJson(Challenge const& c) {
        matjson::Value v;
        v["level"] = c.level;
        v["target"] = c.target;
        v["attempts"] = c.attempts;
        v["time"] = c.seconds;
        v["nopause"] = c.noPause;
        v["diff"] = c.diff;
        v["kind"] = c.kind;
        v["usedAttempts"] = c.usedAttempts;
        v["usedSeconds"] = c.usedSeconds;
        v["day"] = c.day;
        return v;
    }

    static int stat(char const* key) {
        return Mod::get()->getSavedValue<int>(key, 0);
    }
    static void setStat(char const* key, int value) {
        Mod::get()->setSavedValue<int>(key, value);
    }

    static std::vector<std::string> list(char const* key) {
        return Mod::get()->getSavedValue<std::vector<std::string>>(key, {});
    }
    static void pushList(char const* key, std::string const& item, size_t max) {
        auto items = list(key);
        items.insert(items.begin(), item);
        if (items.size() > max) items.resize(max);
        Mod::get()->setSavedValue(key, items);
    }

    std::optional<Challenge> active() {
        auto v = Mod::get()->getSavedValue<matjson::Value>("active", matjson::Value());
        if (!v.isObject()) return std::nullopt;
        auto c = fromJson(v);
        if (!valid(c)) return std::nullopt;
        return c;
    }

    void saveActive(Challenge const& c) {
        Mod::get()->setSavedValue("active", toJson(c));
    }

    static void clearActive() {
        Mod::get()->setSavedValue("active", matjson::Value());
    }

    void finish(Challenge c, bool won) {
        int points = 0;
        // Los retos personalizados y por codigo no dan puntos (evita farmear)
        if (won && c.kind != "custom" && c.kind != "code") {
            static int const table[5] = { 10, 20, 40, 80, 120 };
            points = table[c.diff];
        }
        if (won) {
            setStat("won", stat("won") + 1);
            setStat("points", stat("points") + points);
            if (c.diff == 4 && points > 0) setStat("chaosWon", stat("chaosWon") + 1);
        }
        else {
            setStat("lost", stat("lost") + 1);
        }
        if (c.kind == "daily" && won) {
            int streak = stat("lastDaily") == c.day - 1 ? stat("streak") + 1 : 1;
            setStat("streak", streak);
            setStat("lastDaily", c.day);
            setStat("bestStreak", std::max(streak, stat("bestStreak")));
        }
        pushList("history", fmt::format(
            "{} {} {} {}% {}",
            dateText(), won ? "<cg>OK</c>" : "<cr>X</c>",
            levelName(c.level), c.target, diffName(c.diff)
        ), 30);
        clearActive();
    }

    void setActive(Challenge c) {
        if (auto old = active()) {
            if (old->usedAttempts > 0) finish(*old, false);
        }
        saveActive(c);
    }

    void markPlayed(Challenge const& c) {
        if (c.kind == "daily") setStat("dailyPlayed", c.day);
    }

    // rng determinista: mismo resultado en Windows y Android
    static Challenge roll(int diff, std::mt19937& rng) {
        auto range = [&](int lo, int hi) { return lo + static_cast<int>(rng() % (hi - lo + 1)); };
        static std::vector<int> const pools[5] = {
            { 1, 2, 3, 4 },
            { 4, 5, 6, 7, 8, 9 },
            { 9, 10, 11, 12, 13, 15, 16, 17 },
            { 14, 15, 17, 18, 19, 20, 21, 22 },
            { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22 }
        };
        Challenge c;
        c.diff = diff;
        c.level = pools[diff][rng() % pools[diff].size()];
        switch (diff) {
            case 0: c.target = range(4, 8) * 5; c.attempts = range(0, 1) * 30; break;
            case 1: c.target = range(8, 12) * 5; c.attempts = range(3, 6) * 10; break;
            case 2: c.target = range(10, 16) * 5; c.attempts = range(4, 8) * 10; c.seconds = range(0, 1) * 600; break;
            case 3: c.target = range(12, 20) * 5; c.attempts = range(5, 10) * 10; c.seconds = range(8, 15) * 60; break;
            default:
                c.target = range(5, 20) * 5;
                c.attempts = range(1, 6) * 10;
                c.seconds = range(5, 12) * 60;
                c.noPause = true;
        }
        return c;
    }

    Challenge generate(int diff) {
        static std::mt19937 rng(std::random_device{}());
        auto recent = list("recent");
        Challenge c;
        for (int i = 0; i < 40; i++) {
            c = roll(std::clamp(diff, 0, 4), rng);
            // No repetir los niveles de los ultimos retos
            auto key = fmt::format("{}-{}", c.diff, c.level);
            if (std::find(recent.begin(), recent.end(), key) == recent.end()) break;
        }
        pushList("recent", fmt::format("{}-{}", c.diff, c.level), 3);
        return c;
    }

    static matjson::Value onlineData() {
        return Mod::get()->getSavedValue<matjson::Value>("online", matjson::Value());
    }

    void fetchOnline() {
        static async::TaskHolder<web::WebResponse> holder;
        holder.spawn(web::WebRequest().get(ONLINE_URL), [](web::WebResponse res) {
            if (!res.ok()) return;
            auto json = res.json();
            if (json.isOk()) Mod::get()->setSavedValue("online", json.unwrap());
        });
    }

    std::optional<Challenge> daily() {
        int day = today();
        if (stat("dailyPlayed") == day) return std::nullopt;

        std::mt19937 rng(static_cast<unsigned>(day) * 2654435761u);
        int diff = static_cast<int>(rng() % 4);
        Challenge c = roll(diff, rng);

        // La lista en internet puede fijar el reto de una fecha concreta
        auto data = onlineData();
        auto date = dateText();
        if (data["daily"].contains(date)) {
            auto custom = fromJson(data["daily"][date]);
            if (valid(custom)) c = custom;
        }
        c.kind = "daily";
        c.day = day;
        return c;
    }

    std::optional<Challenge> online() {
        auto data = onlineData();
        auto items = data["challenges"].asArray();
        if (items.isErr() || items.unwrap().empty()) return std::nullopt;
        auto const& all = items.unwrap();
        int index = stat("onlineIndex");
        setStat("onlineIndex", index + 1);
        auto c = fromJson(all[static_cast<size_t>(index) % all.size()]);
        if (!valid(c)) return std::nullopt;
        c.kind = "online";
        c.usedAttempts = 0;
        c.usedSeconds = 0;
        return c;
    }

    std::string toCode(Challenge const& c) {
        return fmt::format("RC-{}-{}-{}-{}-{}-{}",
            c.level, c.target, c.attempts, c.seconds, c.noPause ? 1 : 0, c.diff);
    }

    std::optional<Challenge> fromCode(std::string const& code) {
        auto parts = utils::string::split(utils::string::trim(code), "-");
        if (parts.size() != 7 || parts[0] != "RC") return std::nullopt;
        int n[6];
        for (int i = 0; i < 6; i++) {
            auto num = utils::numFromString<int>(parts[i + 1]);
            if (num.isErr()) return std::nullopt;
            n[i] = num.unwrap();
        }
        Challenge c;
        c.level = n[0];
        c.target = n[1];
        c.attempts = n[2];
        c.seconds = n[3];
        c.noPause = n[4] != 0;
        c.diff = n[5];
        c.kind = "code";
        if (!valid(c)) return std::nullopt;
        return c;
    }

    std::string describe(Challenge const& c) {
        std::string text = fmt::format("{}\n{} - llega al {}%", levelName(c.level), diffName(c.diff), c.target);
        std::string rules;
        if (c.attempts > 0) rules += fmt::format("Intentos {}/{}  ", c.usedAttempts, c.attempts);
        if (c.seconds > 0) rules += fmt::format("Tiempo {}/{}s  ", static_cast<int>(c.usedSeconds), c.seconds);
        if (c.noPause) rules += "Sin pausa";
        if (rules.empty()) rules = "Sin restricciones";
        return text + "\n" + rules;
    }

    std::string statsText() {
        int points = stat("points"), won = stat("won"), lost = stat("lost");
        char const* title = points >= 1500 ? "Leyenda" : points >= 700 ? "Maestro" :
            points >= 300 ? "Experto" : points >= 100 ? "Retador" : "Novato";
        std::string badges;
        if (won >= 1) badges += "Primera victoria\n";
        if (won >= 10) badges += "10 retos\n";
        if (won >= 50) badges += "50 retos\n";
        if (stat("bestStreak") >= 7) badges += "Semana perfecta\n";
        if (stat("chaosWon") >= 1) badges += "Domador del Chaos\n";
        if (badges.empty()) badges = "Ninguna todavia\n";
        int streak = today() - stat("lastDaily") <= 1 ? stat("streak") : 0;
        return fmt::format(
            "Titulo: <cy>{}</c>\nPuntos: {}\nGanados: <cg>{}</c>  Perdidos: <cr>{}</c>\n"
            "Racha diaria: {} (record {})\n\n<cl>Insignias</c>\n{}",
            title, points, won, lost, streak, stat("bestStreak"), badges
        );
    }

    std::string historyText() {
        auto items = list("history");
        if (items.empty()) return "Aun no has terminado ningun reto.";
        std::string text;
        for (size_t i = 0; i < items.size() && i < 8; i++) text += items[i] + "\n";
        return text;
    }
}

$on_mod(Loaded) {
    rc::fetchOnline();
}
