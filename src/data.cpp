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
        "https://raw.githubusercontent.com/s4mathy/Random-Challenge-/main/online/challenges.json";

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

    std::string title(Challenge const& c) {
        if (c.online == 0) return levelName(c.level);
        return c.levelTitle.empty() ? fmt::format("Nivel ID {}", c.online) : c.levelTitle;
    }

    int recordKey(Challenge const& c) {
        return c.online ? c.online : c.level;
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
        bool level = c.online ? c.online >= 128 : c.level >= 1 && c.level <= LEVELS;
        return level && c.target >= 1 && c.target <= 100 &&
            c.attempts >= 0 && c.attempts <= 9999 && c.seconds >= 0 && c.seconds <= 36000 &&
            c.diff >= 0 && c.diff <= 4;
    }

    static Challenge fromJson(matjson::Value const& v) {
        Challenge c;
        c.level = getInt(v, "level", 0);
        c.online = getInt(v, "id", 0);
        c.levelTitle = v["levelName"].asString().unwrapOr("");
        if (c.levelTitle.size() > 28) c.levelTitle.resize(28);
        c.target = getInt(v, "target", 100);
        c.attempts = getInt(v, "attempts", 0);
        c.seconds = getInt(v, "time", 0);
        c.noPause = v["nopause"].asBool().unwrapOr(false);
        c.diff = getInt(v, "diff", 1);
        c.kind = v["kind"].asString().unwrapOr("random");
        c.usedAttempts = getInt(v, "usedAttempts", 0);
        c.usedSeconds = v["usedSeconds"].asDouble().unwrapOr(0);
        c.day = getInt(v, "day", 0);
        c.name = v["name"].asString().unwrapOr("");
        if (c.name.size() > 28) c.name.resize(28);
        return c;
    }

    static matjson::Value toJson(Challenge const& c) {
        matjson::Value v;
        v["level"] = c.level;
        v["id"] = c.online;
        v["levelName"] = c.levelTitle;
        v["target"] = c.target;
        v["attempts"] = c.attempts;
        v["time"] = c.seconds;
        v["nopause"] = c.noPause;
        v["diff"] = c.diff;
        v["kind"] = c.kind;
        v["usedAttempts"] = c.usedAttempts;
        v["usedSeconds"] = c.usedSeconds;
        v["day"] = c.day;
        v["name"] = c.name;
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

    static void advanceRun(bool won);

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
            auto diffKey = fmt::format("won{}", c.diff);
            setStat(diffKey.c_str(), stat(diffKey.c_str()) + 1);
            if (c.usedAttempts == 1) setStat("firstTry", 1);
            if (c.noPause) setStat("noPauseWon", 1);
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
        setStat("totalAttempts", stat("totalAttempts") + c.usedAttempts);
        setStat("totalSeconds", stat("totalSeconds") + static_cast<int>(c.usedSeconds));
        pushList("log", fmt::format(
            "{}|{}|{} {}%|{} - {}",
            won ? "OK" : "X", toCode(c), title(c), c.target, dateText(), diffName(c.diff)
        ), 30);
        clearActive();
        if (c.kind == "infinite") advanceRun(won);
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

    // Niveles online de respaldo (la lista de internet los reemplaza)
    static std::vector<std::pair<int, char const*>> const BUILTIN[5] = {
        { { 6508283, "ReTraY" }, { 4454123, "Sonar" }, { 67661363, "Geometry Dash" }, { 3404898, "Iceberg" } },
        { { 215705, "End Of Line" }, { 18533341, "Infernal Arena" }, { 26248615, "Highscore" }, { 60699482, "Take Three" }, { 102341401, "Cosmic Dolphin" }, { 93386564, "GD10" }, { 98726490, "Fire in the Hole" } },
        { { 1820303, "Far North" }, { 1823479, "Terminal" }, { 2042728, "" }, { 3828181, "Rainbow Road" }, { 2694781, "" }, { 3663907, "" }, { 107952578, "" } },
        { { 1988547, "Jailed" }, { 3744926, "Factory Mayhem" }, { 103316681, "AKRILE" }, { 76930517, "" }, { 113541263, "Ghost House" } },
        { { 13519, "The Nightmare" }, { 55520, "The Lightning Road" }, { 10109, "Demon Park" }, { 89886591, "" }, { 90475473, "Change of Scene" }, { 566659, "Demon Mixed" }, { 450920, "Clubstep v2" }, { 341613, "Xstep v2" }, { 34085027, "B" }, { 20511156, "Takeoff" }, { 21337579, "" }, { 4284013, "Nine Circles" }, { 7075386, "Jawbreaker" }, { 8660411, "Death Moon" }, { 4192768, "" }, { 513137, "pg clubstep" }, { 5310094, "Fairydust" } },
    };

    static matjson::Value onlineData();

    static std::vector<std::pair<int, std::string>> onlinePool(int diff) {
        static char const* keys[5] = { "easy", "normal", "hard", "extreme", "chaos" };
        std::vector<std::pair<int, std::string>> out;
        auto data = onlineData();
        auto items = data["pool"][keys[diff]].asArray();
        if (items.isOk()) {
            for (auto const& item : items.unwrap()) {
                int id = getInt(item, "id", 0);
                if (id >= 128) out.emplace_back(id, item["name"].asString().unwrapOr(""));
            }
        }
        if (out.empty()) for (auto const& [id, name] : BUILTIN[diff]) out.emplace_back(id, name);
        return out;
    }

    // rng determinista: mismo resultado en Windows y Android
    static Challenge roll(int diff, std::mt19937& rng) {
        auto range = [&](int lo, int hi) { return lo + static_cast<int>(rng() % (hi - lo + 1)); };
        // Niveles oficiales agrupados por su dificultad real (maximo: demon)
        static std::vector<int> const pools[5] = {
            { 1, 2 },
            { 3, 4 },
            { 5, 6, 7, 8, 9, 17, 19 },
            { 10, 11, 12, 13, 15, 16, 21, 22 },
            { 14, 18, 20 }
        };
        Challenge c;
        c.diff = diff;
        // Mitad niveles de RobTop, mitad niveles online
        if (rng() % 2 == 0) {
            c.level = pools[diff][rng() % pools[diff].size()];
        }
        else {
            auto levels = onlinePool(diff);
            auto const& pick = levels[rng() % levels.size()];
            c.level = 0;
            c.online = pick.first;
            c.levelTitle = pick.second;
        }
        switch (diff) {
            case 0: c.target = range(10, 16) * 5; break;
            case 1: c.target = range(14, 18) * 5; c.attempts = range(4, 6) * 10; break;
            case 2: c.target = range(18, 20) * 5; c.attempts = range(4, 6) * 10; break;
            case 3: c.target = 100; c.attempts = range(5, 8) * 10; c.seconds = range(15, 20) * 60; break;
            default:
                c.target = 100;
                c.attempts = range(10, 15) * 10;
                c.seconds = range(20, 30) * 60;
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
            auto key = fmt::format("{}", recordKey(c));
            if (std::find(recent.begin(), recent.end(), key) == recent.end()) break;
        }
        pushList("recent", fmt::format("{}", recordKey(c)), 6);
        return c;
    }

    static matjson::Value onlineData() {
        return Mod::get()->getSavedValue<matjson::Value>("online", matjson::Value());
    }

    void fetchOnline(geode::Function<void(bool)> done) {
        static async::TaskHolder<web::WebResponse> holder;
        holder.spawn(web::WebRequest().get(ONLINE_URL), [done = std::move(done)](web::WebResponse res) mutable {
            bool ok = false;
            if (res.ok()) {
                auto json = res.json();
                if (json.isOk()) {
                    Mod::get()->setSavedValue("online", json.unwrap());
                    ok = true;
                }
            }
            if (done) done(ok);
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

    std::vector<Challenge> onlineList() {
        std::vector<Challenge> out;
        auto data = onlineData();
        auto items = data["challenges"].asArray();
        if (items.isErr()) return out;
        for (auto const& item : items.unwrap()) {
            auto c = fromJson(item);
            if (!valid(c)) continue;
            c.kind = "online";
            c.usedAttempts = 0;
            c.usedSeconds = 0;
            out.push_back(c);
        }
        return out;
    }

    char const* categoryName(int id) {
        static char const* names[CATEGORIES] = { "Sin fallos", "Contrarreloj", "Sin pausa", "Maraton", "Coloso" };
        return names[std::clamp(id, 0, CATEGORIES - 1)];
    }

    char const* categoryInfo(int id) {
        static char const* info[CATEGORIES] = {
            "Un solo intento", "Completa el nivel contra el reloj", "Si pausas, pierdes",
            "Completa un nivel con intentos justos", "Solo demons"
        };
        return info[std::clamp(id, 0, CATEGORIES - 1)];
    }

    Challenge category(int id) {
        static std::mt19937 rng(std::random_device{}());
        auto range = [&](int lo, int hi) { return lo + static_cast<int>(rng() % (hi - lo + 1)); };
        Challenge c;
        switch (id) {
            case 0: c = roll(2, rng); c.target = range(8, 14) * 5; c.attempts = 1; break;
            case 1: c = roll(2, rng); c.target = 100; c.attempts = 0; c.seconds = range(6, 10) * 60; break;
            case 2: c = roll(2, rng); c.noPause = true; break;
            case 3: c = roll(2, rng); c.target = 100; c.attempts = range(3, 5) * 10; break;
            default: c = roll(4, rng); c.target = range(12, 16) * 5; c.attempts = range(6, 8) * 10; c.seconds = 0; c.noPause = false;
        }
        return c;
    }

    std::vector<Challenge> saved() {
        std::vector<Challenge> out;
        auto v = Mod::get()->getSavedValue<std::vector<matjson::Value>>("saved", {});
        for (auto const& item : v) {
            auto c = fromJson(item);
            if (valid(c)) out.push_back(c);
        }
        return out;
    }

    static void storeSaved(std::vector<Challenge> const& items) {
        std::vector<matjson::Value> v;
        for (auto const& c : items) v.push_back(toJson(c));
        Mod::get()->setSavedValue("saved", v);
    }

    void addSaved(Challenge const& c) {
        auto items = saved();
        items.insert(items.begin(), c);
        if (items.size() > 15) items.resize(15);
        storeSaved(items);
    }

    void removeSaved(size_t index) {
        auto items = saved();
        if (index < items.size()) items.erase(items.begin() + index);
        storeSaved(items);
    }

    std::optional<Run> run() {
        auto v = Mod::get()->getSavedValue<matjson::Value>("run", matjson::Value());
        if (!v.isObject()) return std::nullopt;
        Run r;
        r.diff = std::clamp(getInt(v, "diff", 0), 0, 4);
        r.score = std::max(0, getInt(v, "score", 0));
        r.current = fromJson(v["current"]);
        if (!valid(r.current)) return std::nullopt;
        return r;
    }

    static void saveRun(Run const& r) {
        matjson::Value v;
        v["diff"] = r.diff;
        v["score"] = r.score;
        v["current"] = toJson(r.current);
        Mod::get()->setSavedValue("run", v);
    }

    // Un reto de la partida: siempre un solo intento
    static Challenge infiniteChallenge(int diff) {
        static std::mt19937 rng(std::random_device{}());
        static int const low[5] = { 30, 30, 30, 25, 20 };
        static int const high[5] = { 60, 60, 60, 50, 40 };
        Challenge c = generate(diff);
        c.kind = "infinite";
        c.attempts = 1;
        c.seconds = 0;
        c.noPause = false;
        c.target = low[diff] + 5 * static_cast<int>(rng() % ((high[diff] - low[diff]) / 5 + 1));
        return c;
    }

    int infiniteBest(int diff) {
        return stat(fmt::format("infBest{}", diff).c_str());
    }

    // Cada entrada: "puntuacion|fecha"
    static std::vector<std::pair<int, std::string>> runTable(int diff) {
        std::vector<std::pair<int, std::string>> out;
        for (auto const& line : list(fmt::format("infRuns{}", diff).c_str())) {
            auto p = utils::string::split(line, "|");
            if (p.size() != 2) continue;
            out.emplace_back(utils::numFromString<int>(p[0]).unwrapOr(0), p[1]);
        }
        return out;
    }

    std::vector<std::string> bestRuns(int diff) {
        std::vector<std::string> out;
        for (auto const& [score, date] : runTable(diff)) {
            out.push_back(fmt::format("{}. {} retos - {}", out.size() + 1, score, date));
        }
        return out;
    }

    void endRun() {
        auto r = run();
        if (!r) return;
        if (r->score > 0) {
            auto table = runTable(r->diff);
            table.emplace_back(r->score, dateText());
            std::stable_sort(table.begin(), table.end(), [](auto const& a, auto const& b) { return a.first > b.first; });
            if (table.size() > 5) table.resize(5);
            std::vector<std::string> lines;
            for (auto const& [score, date] : table) lines.push_back(fmt::format("{}|{}", score, date));
            Mod::get()->setSavedValue(fmt::format("infRuns{}", r->diff), lines);
        }
        Mod::get()->setSavedValue("run", matjson::Value());
    }

    static void advanceRun(bool won) {
        auto r = run();
        if (!r) return;
        if (!won) return endRun();
        r->score++;
        auto key = fmt::format("infBest{}", r->diff);
        if (r->score > stat(key.c_str())) setStat(key.c_str(), r->score);
        r->current = infiniteChallenge(r->diff);
        saveRun(*r);
        saveActive(r->current);
    }

    void startRun(int diff) {
        endRun();
        Run r;
        r.diff = std::clamp(diff, 0, 4);
        r.current = infiniteChallenge(r.diff);
        setActive(r.current);
        saveRun(r);
    }

    void resumeRun() {
        auto r = run();
        if (!r) return;
        auto now = active();
        if (now && now->kind == "infinite") return;
        setActive(r->current);
    }

    int best(int level) {
        auto key = fmt::format("best{}", level);
        return stat(key.c_str());
    }

    void recordBest(int level, int percent) {
        auto key = fmt::format("best{}", level);
        if (percent > stat(key.c_str())) setStat(key.c_str(), percent);
    }

    std::string toCode(Challenge const& c) {
        auto code = fmt::format("RC-{}-{}-{}-{}-{}-{}",
            c.online ? 0 : c.level, c.target, c.attempts, c.seconds, c.noPause ? 1 : 0, c.diff);
        if (c.online) code += fmt::format("-{}", c.online);
        return code;
    }

    std::optional<Challenge> fromCode(std::string const& code) {
        auto parts = utils::string::split(utils::string::trim(code), "-");
        if ((parts.size() != 7 && parts.size() != 8) || parts[0] != "RC") return std::nullopt;
        int n[7] = {};
        for (size_t i = 1; i < parts.size(); i++) {
            auto num = utils::numFromString<int>(parts[i]);
            if (num.isErr()) return std::nullopt;
            n[i - 1] = num.unwrap();
        }
        Challenge c;
        c.level = n[0];
        c.target = n[1];
        c.attempts = n[2];
        c.seconds = n[3];
        c.noPause = n[4] != 0;
        c.diff = n[5];
        c.online = n[6];
        c.kind = "code";
        if (!valid(c)) return std::nullopt;
        return c;
    }

    std::string rules(Challenge const& c) {
        std::string out;
        if (c.attempts > 0) out += fmt::format("Intentos {}/{}   ", c.usedAttempts, c.attempts);
        if (c.seconds > 0) out += fmt::format("Tiempo {}/{}s   ", static_cast<int>(c.usedSeconds), c.seconds);
        if (c.noPause) out += "Sin pausa";
        return out.empty() ? "Sin restricciones" : out;
    }

    static int currentStreak() {
        return today() - stat("lastDaily") <= 1 ? stat("streak") : 0;
    }

    Stats stats() {
        Stats s{};
        s.points = stat("points");
        s.won = stat("won");
        s.lost = stat("lost");
        s.streak = currentStreak();
        s.bestStreak = stat("bestStreak");
        s.attempts = stat("totalAttempts");
        s.seconds = stat("totalSeconds");
        for (int i = 0; i < 5; i++) s.wonByDiff[i] = stat(fmt::format("won{}", i).c_str());
        static int const steps[5] = { 0, 100, 300, 700, 1500 };
        static char const* titles[5] = { "Novato", "Retador", "Experto", "Maestro", "Leyenda" };
        int rank = 0;
        while (rank < 4 && s.points >= steps[rank + 1]) rank++;
        s.title = titles[rank];
        s.prevAt = steps[rank];
        s.nextAt = rank < 4 ? steps[rank + 1] : 0;
        return s;
    }

    std::vector<Badge> badges() {
        auto s = stats();
        bool all = true;
        for (int i = 0; i < 5; i++) all = all && s.wonByDiff[i] > 0;
        int top = 0, every = 9999;
        for (int i = 0; i < 5; i++) {
            top = std::max(top, infiniteBest(i));
            every = std::min(every, infiniteBest(i));
        }
        return {
            { "Primera victoria", "Gana 1 reto", s.won >= 1 },
            { "Imparable", "Gana 10 retos", s.won >= 10 },
            { "Veterano", "Gana 50 retos", s.won >= 50 },
            { "Constante", "Racha diaria de 3", s.bestStreak >= 3 },
            { "Semana perfecta", "Racha diaria de 7", s.bestStreak >= 7 },
            { "A la primera", "Gana en un solo intento", stat("firstTry") > 0 },
            { "Sin respirar", "Gana un reto sin pausa", stat("noPauseWon") > 0 },
            { "Domador del Chaos", "Gana un reto Chaos", stat("chaosWon") > 0 },
            { "Completista", "Gana en las 5 dificultades", all },
            { "Leyenda", "Llega a 1500 puntos", s.points >= 1500 },
            { "Infinito: arranque", "3 retos seguidos en Infinito", top >= 3 },
            { "Infinito: en llamas", "5 retos seguidos en Infinito", top >= 5 },
            { "Infinito: imparable", "10 retos seguidos en Infinito", top >= 10 },
            { "Infinito: sin limites", "20 retos seguidos en Infinito", top >= 20 },
            { "Infinito: caos total", "3 seguidos en Infinito Chaos", infiniteBest(4) >= 3 },
            { "Infinito: todo terreno", "3 seguidos en cada dificultad", every >= 3 }
        };
    }

    std::vector<Entry> history() {
        std::vector<Entry> out;
        for (auto const& line : list("log")) {
            auto p = utils::string::split(line, "|");
            if (p.size() != 4) continue;
            out.push_back({ fmt::format("{} {}", p[0] == "OK" ? "[GANADO]" : "[PERDIDO]", p[2]), p[3], p[1] });
        }
        // Entradas guardadas por la version 1.0.0 (sin codigo)
        for (auto line : list("history")) {
            for (auto tag : { "<cg>", "<cr>", "</c>" }) utils::string::replaceIP(line, tag, "");
            out.push_back({ line, "Version 1.0.0", "" });
        }
        return out;
    }
}

$on_mod(Loaded) {
    rc::fetchOnline();
}
