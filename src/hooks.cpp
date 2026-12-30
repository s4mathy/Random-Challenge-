#include "data.hpp"
#include "ui.hpp"
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

class $modify(RCMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto sprite = ButtonSprite::create("RC", "goldFont.fnt", "GJ_button_03.png", 1.f);
        auto item = CCMenuItemExt::createSpriteExtra(
            sprite, [](CCMenuItemSpriteExtra*) { rc::openMenu(); }
        );
        auto menu = CCMenu::create();
        menu->setID("random-challenge-menu"_spr);
        menu->addChild(item);
        menu->setPosition({ 30.f, CCDirector::get()->getWinSize().height / 2 });
        this->addChild(menu, 10);
        return true;
    }
};

class $modify(RCPlayLayer, PlayLayer) {
    struct Fields {
        std::optional<rc::Challenge> challenge;
        bool ready = false;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        auto c = rc::active();
        if (c && level->m_levelType == GJLevelType::Main &&
            level->m_levelID.value() == c->level && !m_isTestMode) {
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
        rc::finish(*fields->challenge, won);
        fields->challenge.reset();
        Notification::create(
            message, won ? NotificationIcon::Success : NotificationIcon::Error, 3.f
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
        if (m_fields->challenge) rc::saveActive(*m_fields->challenge);
        PlayLayer::onQuit();
    }
};
