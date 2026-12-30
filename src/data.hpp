#pragma once
#include <Geode/Geode.hpp>
#include <optional>
#include <string>
#include <vector>

namespace rc {
    struct Challenge {
        int level = 1;       // nivel oficial 1..22
        int target = 100;    // porcentaje a alcanzar
        int attempts = 0;    // limite de intentos (0 = sin limite)
        int seconds = 0;     // limite de tiempo jugando (0 = sin limite)
        bool noPause = false;
        int diff = 0;        // 0..4
        std::string kind = "random"; // random, daily, online, custom, code
        int usedAttempts = 0;
        double usedSeconds = 0;
        int day = 0;         // solo para el diario
        std::string name;    // nombre opcional (online y guardados)
        int online = 0;      // ID de un nivel online (0 = nivel oficial)
        std::string levelTitle; // nombre del nivel online
    };

    constexpr int LEVELS = 22;
    constexpr int CATEGORIES = 5;

    struct Entry {           // fila del historial
        std::string title, subtitle;
        std::string code;    // para repetir el reto (vacio en entradas antiguas)
    };
    struct Badge {
        char const* name;
        char const* detail;
        bool unlocked;
    };
    struct Stats {
        int points, won, lost, streak, bestStreak, attempts, seconds;
        int wonByDiff[5];
        char const* title;
        int nextAt;          // puntos para el siguiente titulo (0 = maximo)
        int prevAt;
    };
    char const* levelName(int id);
    char const* diffName(int diff);
    std::string title(Challenge const& c);   // nombre del nivel
    int recordKey(Challenge const& c);
    int today();

    std::optional<Challenge> active();
    void saveActive(Challenge const& c);
    void setActive(Challenge c);          // abandona el reto anterior
    void markPlayed(Challenge const& c);   // el diario cuenta al jugarlo
    void finish(Challenge c, bool won);

    Challenge generate(int diff);
    std::optional<Challenge> daily();     // nullopt si ya se jugo hoy
    std::vector<Challenge> onlineList();
    void fetchOnline(geode::Function<void(bool)> done = nullptr);

    char const* categoryName(int id);
    char const* categoryInfo(int id);
    Challenge category(int id);

    std::vector<Challenge> saved();
    void addSaved(Challenge const& c);
    void removeSaved(size_t index);

    // Modo Infinito
    struct Run {
        int diff = 0;
        int score = 0;       // retos superados seguidos
        Challenge current;
    };
    std::optional<Run> run();
    void startRun(int diff);
    void resumeRun();
    void endRun();
    int infiniteBest(int diff);
    std::vector<std::string> bestRuns(int diff);   // de mejor a peor

    int best(int level);
    void recordBest(int level, int percent);

    std::string toCode(Challenge const& c);
    std::optional<Challenge> fromCode(std::string const& code);

    std::string rules(Challenge const& c);
    Stats stats();
    std::vector<Badge> badges();
    std::vector<Entry> history();
}
