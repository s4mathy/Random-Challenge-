#include "data.hpp"
#include "ui.hpp"
#include "update.hpp"
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

class $modify(RCMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        rc::checkUpdate(false);

        auto sprite = CCSprite::create("rc-button.png"_spr);
        if (!sprite) return true;

        // Junto a ajustes, logros y Geode
        if (auto bottom = this->getChildByID("bottom-menu")) {
            float size = 50.f;
            if (auto other = bottom->getChildByID("settings-button")) size = other->getContentSize().width;
            sprite->setScale(size / sprite->getContentSize().width);
            auto item = CCMenuItemExt::createSpriteExtra(
                sprite, [](CCMenuItemSpriteExtra*) { rc::openMenu(); }
            );
            item->setID("random-challenge-button"_spr);
            bottom->addChild(item);
            bottom->updateLayout();
        }
        return true;
    }
};

class $modify(RCPlayLayer, PlayLayer) {
    struct Fields {
        std::optional<rc::Challenge> challenge;
        bool ready = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto c = rc::active();
        bool same = false;
        if (c) {
            same = c->online
                ? level->m_levelType != GJLevelType::Editor && level->m_levelID.value() == c->online
                : level->m_levelType == GJLevelType::Main && level->m_levelID.value() == c->level;
        }
        if (same && !m_isTestMode && !level->isPlatformer()) {
            // Recordar el nombre del nivel online
            if (c->online) c->levelTitle = std::string(level->m_levelName);
            if (c->attempts > 0 && c->usedAttempts >= c->attempts) {
                m_fields->challenge = c;
                this->endChallenge(false, "Reto fallado: sin intentos");
                return true;
            }
            c->usedAttempts++;
            rc::saveActive(*c);
            rc::markPlayed(*c);
            m_fields->challenge = c;
            m_fields->ready = true;
            Notification::create(
                fmt::format("Reto: llega al {}%", c->target), NotificationIcon::Info, 2.f
            )->show();
        }
        return true;
    }

    void endChallenge(bool won, char const* message) {
        auto fields = m_fields.self();
        if (!fields->challenge) return;
        bool infinite = fields->challenge->kind == "infinite";
        int before = 0;
        if (auto r = rc::run()) before = r->score;
        rc::finish(*fields->challenge, won);
        fields->challenge.reset();
        std::string text = message;
        if (infinite) {
            text = won
                ? fmt::format("Superado! Llevas {}. Sal y abre RC para el siguiente", before + 1)
                : fmt::format("Fin de la partida: {} retos", before);
        }
        Notification::create(
            text, won ? NotificationIcon::Success : NotificationIcon::Error, 3.f
        )->show();
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto fields = m_fields.self();
        if (!fields->ready || !fields->challenge || m_isPracticeMode) return;
        auto& c = *fields->challenge;
        if (c.attempts > 0 && c.usedAttempts >= c.attempts) {
            this->endChallenge(false, "Reto fallado: sin intentos");
            return;
        }
        c.usedAttempts++;
        rc::saveActive(c);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto fields = m_fields.self();
        if (!fields->challenge || m_isPracticeMode || m_isTestMode) return;
        if (!m_player1 || m_player1->m_isDead) return;

        auto& c = *fields->challenge;
        rc::recordBest(rc::recordKey(c), this->getCurrentPercentInt());
        c.usedSeconds += dt;
        if (c.seconds > 0 && c.usedSeconds > c.seconds) {
            this->endChallenge(false, "Reto fallado: sin tiempo");
            return;
        }
        if (c.target < 100 && this->getCurrentPercentInt() >= c.target) {
            this->endChallenge(true, "Reto completado!");
        }
    }

    void levelComplete() {
        bool normal = !m_isPracticeMode && !m_isTestMode;
        PlayLayer::levelComplete();
        if (normal && m_fields->challenge) rc::recordBest(rc::recordKey(*m_fields->challenge), 100);
        if (normal) this->endChallenge(true, "Reto completado!");
    }

    void pauseGame(bool unfocused) {
        auto fields = m_fields.self();
        // Salir de la app no cuenta como pausa
        if (!unfocused && fields->challenge && fields->challenge->noPause && !m_isPracticeMode) {
            this->endChallenge(false, "Reto fallado: pausaste");
        }
        PlayLayer::pauseGame(unfocused);
    }

    void onQuit() {
        if (m_fields->challenge) {
            // En Infinito, salir del nivel cuenta como perder
            if (m_fields->challenge->kind == "infinite") this->endChallenge(false, "");
            else rc::saveActive(*m_fields->challenge);
        }
        PlayLayer::onQuit();
    }
};
