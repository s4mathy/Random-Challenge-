#include "ui.hpp"
#include "data.hpp"
#include <algorithm>

using namespace geode::prelude;

namespace {
    CCMenuItemSpriteExtra* button(
        CCMenu* menu, char const* text, float x, float y,
        geode::Function<void()> action, char const* bg = "GJ_button_01.png", float scale = .6f
    ) {
        auto sprite = ButtonSprite::create(text, "bigFont.fnt", bg, .8f);
        sprite->setScale(scale);
        auto item = CCMenuItemExt::createSpriteExtra(
            sprite, [action = std::move(action)](CCMenuItemSpriteExtra*) mutable { action(); }
        );
        item->setPosition({ x, y });
        menu->addChild(item);
        return item;
    }

    void alert(char const* title, std::string const& text) {
        FLAlertLayer::create(title, text, "OK")->show();
    }

    void play(rc::Challenge const& c) {
        auto level = GameLevelManager::get()->getMainLevel(c.level, false);
        if (!level) return;
        CCDirector::get()->replaceScene(
            CCTransitionFade::create(.5f, PlayLayer::scene(level, false))
        );
    }

    CCMenu* makeMenu(CCNode* parent) {
        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        menu->setContentSize(parent->getContentSize());
        parent->addChild(menu);
        return menu;
    }

    class CustomPopup : public Popup {
        rc::Challenge m_c;
        CCLabelBMFont* m_values[5] = {};

        bool init(geode::Function<void()> onDone) {
            if (!Popup::init(300.f, 260.f)) return false;
            this->setTitle("Crear reto");
            m_c.kind = "custom";
            m_c.target = 50;
            auto menu = makeMenu(m_mainLayer);
            char const* names[5] = { "Nivel", "Porcentaje", "Intentos", "Tiempo (min)", "Sin pausa" };
            for (int row = 0; row < 5; row++) {
                float y = 200.f - row * 32.f;
                auto name = CCLabelBMFont::create(names[row], "goldFont.fnt");
                name->setScale(.55f);
                name->setPosition({ 70.f, y });
                m_mainLayer->addChild(name);

                m_values[row] = CCLabelBMFont::create("", "bigFont.fnt");
                m_values[row]->setPosition({ 200.f, y });
                m_mainLayer->addChild(m_values[row]);

                button(menu, "-", 145.f, y, [this, row] { this->change(row, -1); });
                button(menu, "+", 260.f, y, [this, row] { this->change(row, 1); });
            }
            button(menu, "Usar reto", 150.f, 28.f,
                [this, onDone = std::move(onDone)]() mutable {
                    rc::setActive(m_c);
                    onDone();
                    this->onClose(nullptr);
                }, "GJ_button_02.png", .8f);
            this->refresh();
            return true;
        }

        void change(int row, int dir) {
            if (row == 0) m_c.level = (m_c.level - 1 + dir + rc::LEVELS) % rc::LEVELS + 1;
            if (row == 1) m_c.target = std::clamp(m_c.target + dir * 5, 5, 100);
            if (row == 2) m_c.attempts = std::clamp(m_c.attempts + dir * 5, 0, 500);
            if (row == 3) m_c.seconds = std::clamp(m_c.seconds + dir * 60, 0, 3600);
            if (row == 4) m_c.noPause = !m_c.noPause;
            this->refresh();
        }

        void refresh() {
            std::string values[5] = {
                rc::levelName(m_c.level),
                fmt::format("{}%", m_c.target),
                m_c.attempts ? fmt::format("{}", m_c.attempts) : "Libre",
                m_c.seconds ? fmt::format("{}", m_c.seconds / 60) : "Libre",
                m_c.noPause ? "Si" : "No"
            };
            for (int i = 0; i < 5; i++) {
                m_values[i]->setString(values[i].c_str());
                m_values[i]->limitLabelWidth(90.f, .5f, .1f);
            }
        }

    public:
        static CustomPopup* create(geode::Function<void()> onDone) {
            auto ret = new CustomPopup();
            if (ret->init(std::move(onDone))) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };

    class MainPopup : public Popup {
        CCLabelBMFont* m_info = nullptr;

        bool init() override {
            if (!Popup::init(420.f, 280.f)) return false;
            this->setTitle("Random Challenge");
            auto menu = makeMenu(m_mainLayer);

            for (int diff = 0; diff < 5; diff++) {
                button(menu, rc::diffName(diff), 50.f + diff * 80.f, 225.f, [this, diff] {
                    rc::setActive(rc::generate(diff));
                    this->refresh();
                });
            }

            button(menu, "Diario", 80.f, 190.f, [this] {
                if (auto c = rc::daily()) {
                    rc::setActive(*c);
                    this->refresh();
                }
                else alert("Diario", "Ya jugaste el reto de hoy. Vuelve manana.");
            }, "GJ_button_02.png");
            button(menu, "Online", 170.f, 190.f, [this] {
                rc::fetchOnline();
                if (auto c = rc::online()) {
                    rc::setActive(*c);
                    this->refresh();
                }
                else alert("Online", "No hay retos descargados. Revisa tu internet y prueba otra vez.");
            }, "GJ_button_02.png");
            button(menu, "Crear", 260.f, 190.f, [this] {
                CustomPopup::create([this] { this->refresh(); })->show();
            }, "GJ_button_02.png");
            button(menu, "Pegar", 345.f, 190.f, [this] {
                if (auto c = rc::fromCode(utils::clipboard::read())) {
                    rc::setActive(*c);
                    this->refresh();
                }
                else alert("Codigo", "Copia primero un codigo que empiece con RC-");
            }, "GJ_button_02.png");

            m_info = CCLabelBMFont::create("", "bigFont.fnt");
            m_info->setAlignment(kCCTextAlignmentCenter);
            m_info->setPosition({ 210.f, 125.f });
            m_mainLayer->addChild(m_info);

            button(menu, "JUGAR", 210.f, 65.f, [] {
                if (auto c = rc::active()) play(*c);
                else alert("Sin reto", "Elige primero una dificultad.");
            }, "GJ_button_01.png", 1.f);

            button(menu, "Compartir", 80.f, 28.f, [] {
                if (auto c = rc::active()) {
                    utils::clipboard::write(rc::toCode(*c));
                    alert("Compartir", "Codigo copiado. Tu amigo lo copia y toca Pegar.");
                }
                else alert("Sin reto", "Elige primero una dificultad.");
            }, "GJ_button_04.png");
            button(menu, "Stats", 210.f, 28.f, [] {
                alert("Estadisticas", rc::statsText());
            }, "GJ_button_04.png");
            button(menu, "Historial", 340.f, 28.f, [] {
                alert("Historial", rc::historyText());
            }, "GJ_button_04.png");

            this->refresh();
            return true;
        }

        void refresh() {
            auto c = rc::active();
            auto text = c ? rc::describe(*c) : std::string("Elige una dificultad");
            m_info->setString(text.c_str());
            m_info->limitLabelWidth(380.f, .55f, .1f);
        }

    public:
        static MainPopup* create() {
            auto ret = new MainPopup();
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };
}

namespace rc {
    void openMenu() {
        MainPopup::create()->show();
    }
}
