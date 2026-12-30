#pragma once
#include <Geode/Geode.hpp>
#include <optional>
#include <string>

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
    };

    constexpr int LEVELS = 22;
    char const* levelName(int id);
    char const* diffName(int diff);
    int today();

    std::optional<Challenge> active();
    void saveActive(Challenge const& c);
    void setActive(Challenge c);          // abandona el reto anterior
    void markPlayed(Challenge const& c);   // el diario cuenta al jugarlo
    void finish(Challenge c, bool won);

    Challenge generate(int diff);
    std::optional<Challenge> daily();     // nullopt si ya se jugo hoy
    std::optional<Challenge> online();    // reto de la lista en internet
    void fetchOnline();

    std::string toCode(Challenge const& c);
    std::optional<Challenge> fromCode(std::string const& code);

    std::string describe(Challenge const& c);
    std::string statsText();
    std::string historyText();
}
