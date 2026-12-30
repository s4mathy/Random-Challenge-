#include "ui.hpp"
#include "data.hpp"
#include "update.hpp"
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <algorithm>
#include <functional>

using namespace geode::prelude;

namespace {
    constexpr ccColor3B PANEL = { 20, 8, 45 };

    CCScale9Sprite* panel(CCNode* parent, float x, float y, float w, float h, ccColor3B color = PANEL, int opacity = 130) {
        auto bg = CCScale9Sprite::create("square02b_001.png");
        bg->setContentSize({ w * 2.f, h * 2.f });
        bg->setScale(.5f);
        bg->setColor(color);
        bg->setOpacity(opacity);
        bg->setPosition({ x, y });
        parent->addChild(bg);
        return bg;
    }

    CCLabelBMFont* label(CCNode* parent, std::string const& text, float x, float y, float width,
        float scale, char const* font = "bigFont.fnt") {
        auto l = CCLabelBMFont::create(text.c_str(), font);
        l->limitLabelWidth(width, scale, .05f);
        l->setPosition({ x, y });
        parent->addChild(l);
        return l;
    }

    CCMenu* makeMenu(CCNode* parent) {
        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        menu->setContentSize(parent->getContentSize());
        parent->addChild(menu, 2);
        return menu;
    }

    CCMenuItemSpriteExtra* item(CCMenu* menu, CCNode* sprite, float x, float y, std::function<void()> action) {
        auto it = CCMenuItemExt::createSpriteExtra(sprite, [action](CCMenuItemSpriteExtra*) {
            auto run = action; // copia: la accion puede cerrar este popup
            run();
        });
        it->setPosition({ x, y });
        menu->addChild(it);
        return it;
    }

    CCMenuItemSpriteExtra* button(CCMenu* menu, char const* text, float x, float y,
        std::function<void()> action, char const* bg = "GJ_button_01.png", float scale = .6f) {
        auto sprite = ButtonSprite::create(text, "bigFont.fnt", bg, .8f);
        sprite->setScale(scale);
        return item(menu, sprite, x, y, std::move(action));
    }

    void alert(char const* title, std::string const& text) {
        FLAlertLayer::create(title, text, "OK")->show();
    }

    void play(rc::Challenge const& c) {
        if (c.online) {
            // Busca el nivel por ID: desde ahi se descarga y se juega
            auto search = GJSearchObject::create(SearchType::Search, fmt::format("{}", c.online));
            CCDirector::get()->replaceScene(
                CCTransitionFade::create(.5f, LevelBrowserLayer::scene(search))
            );
            return;
        }
        auto level = GameLevelManager::get()->getMainLevel(c.level, false);
        if (!level) return;
        CCDirector::get()->replaceScene(
            CCTransitionFade::create(.5f, PlayLayer::scene(level, false))
        );
    }

    struct Row {
        std::string title, subtitle;
        std::string action;              // texto del boton (vacio = sin boton)
        std::function<void()> run;
        std::function<void()> remove;    // boton X opcional
        bool dim = false;
    };

    // Lista con scroll: categorias, online, historial, guardados e insignias
    class ListPopup : public Popup {
        bool init(char const* title, std::vector<Row> const& rows, std::string const& empty,
            char const* footer, std::function<void()> onFooter) {
            if (!Popup::init(360.f, 260.f, "GJ_square05.png")) return false;
            this->setTitle(title);

            constexpr float W = 320.f, H = 180.f, ROW = 45.f;
            panel(m_mainLayer, 180.f, 132.f, W + 8.f, H + 8.f);

            auto scroll = ScrollLayer::create({ W, H });
            scroll->setPosition({ 180.f, 132.f });
            float total = std::max(H, ROW * rows.size());
            scroll->m_contentLayer->setContentSize({ W, total });

            for (size_t i = 0; i < rows.size(); i++) {
                auto const& row = rows[i];
                float y = total - ROW * i - ROW / 2;
                auto content = scroll->m_contentLayer;
                panel(content, W / 2, y, W - 6.f, ROW - 4.f, { 90, 55, 160 }, row.dim ? 60 : 150);

                auto name = label(content, row.title, 12.f, y + 8.f, 200.f, .45f, "goldFont.fnt");
                name->setAnchorPoint({ 0.f, .5f });
                auto sub = label(content, row.subtitle, 12.f, y - 10.f, 200.f, .35f);
                sub->setAnchorPoint({ 0.f, .5f });
                if (row.dim) { name->setOpacity(110); sub->setOpacity(110); }

                auto menu = CCMenu::create();
                menu->setPosition({ 0.f, 0.f });
                content->addChild(menu, 3);
                if (!row.action.empty()) {
                    button(menu, row.action.c_str(), row.remove ? 250.f : 275.f, y,
                        [this, run = row.run] {
                            auto next = run;
                            this->onClose(nullptr);
                            if (next) next();
                        }, "GJ_button_01.png", .5f);
                }
                if (row.remove) {
                    button(menu, "X", 300.f, y, [this, remove = row.remove] {
                        auto next = remove;
                        this->onClose(nullptr);
                        next();
                    }, "GJ_button_06.png", .5f);
                }
            }

            scroll->scrollToTop();
            m_mainLayer->addChild(scroll);
            if (rows.empty()) label(m_mainLayer, empty, 180.f, 132.f, 290.f, .45f);

            if (footer) {
                auto menu = makeMenu(m_mainLayer);
                button(menu, footer, 180.f, 22.f, [this, onFooter] {
                    auto next = onFooter;
                    this->onClose(nullptr);
                    next();
                }, "GJ_button_02.png");
            }
            return true;
        }

    public:
        static void open(char const* title, std::vector<Row> const& rows, std::string const& empty = "",
            char const* footer = nullptr, std::function<void()> onFooter = nullptr) {
            auto ret = new ListPopup();
            if (ret->init(title, rows, empty, footer, std::move(onFooter))) {
                ret->autorelease();
                ret->show();
                return;
            }
            delete ret;
        }
    };

    class CustomPopup : public Popup {
        rc::Challenge m_c;
        CCLabelBMFont* m_values[5] = {};
        TextInput* m_id = nullptr;

        bool init(std::function<void()> onDone) {
            if (!Popup::init(300.f, 300.f, "GJ_square05.png")) return false;
            this->setTitle("Crear reto");
            m_c.kind = "custom";
            m_c.target = 50;
            auto menu = makeMenu(m_mainLayer);
            char const* names[5] = { "Nivel", "Porcentaje", "Intentos", "Minutos", "Sin pausa" };
            for (int row = 0; row < 5; row++) {
                float y = 240.f - row * 32.f;
                panel(m_mainLayer, 150.f, y, 270.f, 28.f);
                label(m_mainLayer, names[row], 65.f, y, 90.f, .5f, "goldFont.fnt");
                m_values[row] = label(m_mainLayer, "", 196.f, y, 80.f, .5f);
                button(menu, "-", 135.f, y, [this, row] { this->change(row, -1); });
                button(menu, "+", 260.f, y, [this, row] { this->change(row, 1); });
            }
            m_id = TextInput::create(250.f, "ID de nivel online (opcional)");
            m_id->setCommonFilter(CommonFilter::Uint);
            m_id->setMaxCharCount(9);
            m_id->setScale(.8f);
            m_id->setPosition({ 150.f, 72.f });
            m_mainLayer->addChild(m_id);

            button(menu, "Jugar", 90.f, 28.f, [this, onDone] {
                if (!this->readId()) return;
                auto done = onDone;
                rc::setActive(m_c);
                this->onClose(nullptr);
                done();
            }, "GJ_button_01.png", .7f);
            button(menu, "Guardar", 205.f, 28.f, [this] {
                if (!this->readId()) return;
                m_c.name = fmt::format("{} {}%", rc::title(m_c), m_c.target);
                rc::addSaved(m_c);
                Notification::create("Reto guardado", NotificationIcon::Success, 1.5f)->show();
            }, "GJ_button_02.png", .7f);
            this->refresh();
            return true;
        }

        bool readId() {
            auto text = m_id->getString();
            m_c.online = 0;
            if (text.empty()) return true;
            auto id = utils::numFromString<int>(text);
            if (id.isErr() || id.unwrap() < 128) {
                alert("ID no valido", "Escribe el ID de un nivel online, o dejalo vacio.");
                return false;
            }
            m_c.online = id.unwrap();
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
                m_values[i]->limitLabelWidth(90.f, .5f, .05f);
            }
        }

    public:
        static void open(std::function<void()> onDone) {
            auto ret = new CustomPopup();
            if (ret->init(std::move(onDone))) {
                ret->autorelease();
                ret->show();
                return;
            }
            delete ret;
        }
    };

    class StatsPopup : public Popup {
        bool init() override {
            if (!Popup::init(360.f, 260.f, "GJ_square05.png")) return false;
            this->setTitle("Estadisticas");
            auto s = rc::stats();

            label(m_mainLayer, s.title, 180.f, 212.f, 200.f, .8f, "goldFont.fnt");
            float frac = s.nextAt ? float(s.points - s.prevAt) / (s.nextAt - s.prevAt) : 1.f;
            panel(m_mainLayer, 180.f, 190.f, 260.f, 12.f, { 0, 0, 0 }, 160);
            if (frac > 0.f) {
                float w = std::max(8.f, 256.f * std::min(frac, 1.f));
                panel(m_mainLayer, 52.f + w / 2, 190.f, w, 9.f, { 255, 205, 50 }, 255);
            }
            label(m_mainLayer, s.nextAt ? fmt::format("{}/{} puntos", s.points, s.nextAt)
                : fmt::format("{} puntos (titulo maximo)", s.points), 180.f, 174.f, 250.f, .35f);

            std::pair<std::string, std::string> boxes[6] = {
                { "Ganados", fmt::format("{}", s.won) },
                { "Perdidos", fmt::format("{}", s.lost) },
                { "Acierto", fmt::format("{}%", s.won + s.lost ? s.won * 100 / (s.won + s.lost) : 0) },
                { "Racha", fmt::format("{} (max {})", s.streak, s.bestStreak) },
                { "Intentos", fmt::format("{}", s.attempts) },
                { "Minutos", fmt::format("{}", s.seconds / 60) }
            };
            for (int i = 0; i < 6; i++) {
                float x = 70.f + (i % 3) * 110.f, y = 134.f - (i / 3) * 52.f;
                panel(m_mainLayer, x, y, 100.f, 46.f);
                label(m_mainLayer, boxes[i].first, x, y + 11.f, 90.f, .4f, "goldFont.fnt");
                label(m_mainLayer, boxes[i].second, x, y - 9.f, 90.f, .55f);
            }
            std::string diffs;
            for (int i = 0; i < 5; i++) diffs += fmt::format("{} {}   ", rc::diffName(i), s.wonByDiff[i]);
            label(m_mainLayer, diffs, 180.f, 34.f, 320.f, .4f);
            return true;
        }
    public:
        static void open() {
            auto ret = new StatsPopup();
            if (ret->init()) {
                ret->autorelease();
                ret->show();
                return;
            }
            delete ret;
        }
    };

    class InfinitePopup : public Popup {
        CCNode* m_body = nullptr;
        std::function<void()> m_onChange;
        int m_diff = 0;

        static void rules() {
            FLAlertLayer::create(nullptr, "Reglas de Infinito",
                "- Cada reto tiene <cr>un solo intento</c>.\n"
                "- Si lo superas, sumas 1 y sale otro reto.\n"
                "- Si mueres, reinicias o <cr>sales del nivel</c> antes de lograrlo, termina la partida.\n"
                "- El modo practica no cuenta.\n"
                "- Al lograr el objetivo, sal y abre RC para ver el siguiente.\n"
                "- Tu meta: la racha mas larga.",
                "Entendido", nullptr, 360.f)->show();
        }

        bool init(std::function<void()> onChange) {
            if (!Popup::init(360.f, 280.f, "GJ_square05.png")) return false;
            m_onChange = std::move(onChange);
            this->setTitle("Modo Infinito");
            if (auto r = rc::run()) m_diff = r->diff;
            m_body = CCNode::create();
            m_body->setContentSize(m_mainLayer->getContentSize());
            m_mainLayer->addChild(m_body);
            this->refresh();
            return true;
        }

        void refresh() {
            m_body->removeAllChildren();
            auto menu = makeMenu(m_body);
            auto current = rc::run();

            for (int i = 0; i < 5; i++) {
                button(menu, rc::diffName(i), 44.f + i * 68.f, 232.f, [this, i] {
                    m_diff = i;
                    this->refresh();
                }, i == m_diff ? "GJ_button_02.png" : "GJ_button_04.png", .45f);
            }

            panel(m_body, 180.f, 188.f, 320.f, 50.f);
            if (current) {
                label(m_body, fmt::format("Partida {}: {} superados", rc::diffName(current->diff), current->score),
                    180.f, 199.f, 300.f, .5f, "goldFont.fnt");
                label(m_body, fmt::format("Siguiente: {} al {}%", rc::title(current->current), current->current.target),
                    180.f, 177.f, 300.f, .4f);
            }
            else {
                label(m_body, "Elige la dificultad y empieza", 180.f, 188.f, 300.f, .45f);
            }

            panel(m_body, 180.f, 105.f, 320.f, 100.f);
            label(m_body, fmt::format("Mejores partidas en {}", rc::diffName(m_diff)),
                180.f, 143.f, 300.f, .5f, "goldFont.fnt");
            auto runs = rc::bestRuns(m_diff);
            for (size_t i = 0; i < runs.size(); i++) {
                label(m_body, runs[i], 180.f, 126.f - i * 15.f, 290.f, .35f);
            }
            if (runs.empty()) label(m_body, "Todavia no hay partidas", 180.f, 100.f, 290.f, .4f);

            if (current && current->diff == m_diff) {
                button(menu, "Continuar", 95.f, 32.f, [this] { this->go(false); });
                button(menu, "Terminar", 200.f, 32.f, [this] {
                    rc::resumeRun();
                    if (auto c = rc::active(); c && c->kind == "infinite") rc::finish(*c, false);
                    m_onChange();
                    this->refresh();
                }, "GJ_button_06.png");
            }
            else {
                button(menu, "Empezar", 145.f, 32.f, [this] { this->go(true); });
            }
            button(menu, "Reglas", 310.f, 32.f, [] { rules(); }, "GJ_button_05.png", .5f);
        }

        void go(bool fresh) {
            if (fresh) rc::startRun(m_diff);
            else rc::resumeRun();
            auto done = m_onChange;
            this->onClose(nullptr);
            done();
        }

    public:
        static void open(std::function<void()> onChange) {
            auto ret = new InfinitePopup();
            if (ret->init(std::move(onChange))) {
                ret->autorelease();
                ret->show();
                rules();   // el cartel sale encima
                return;
            }
            delete ret;
        }
    };

    class MainPopup : public Popup {
        CCNode* m_card = nullptr;

        bool init() override {
            if (!Popup::init(440.f, 290.f, "GJ_square05.png")) return false;
            this->setTitle("Random Challenge");

            if (auto logo = CCSprite::create("rc-button.png"_spr)) {
                logo->setScale(36.f / logo->getContentSize().width);
                logo->setPosition({ 90.f, 270.f });
                m_mainLayer->addChild(logo);
            }
            auto menu = makeMenu(m_mainLayer);

            // Dificultades con sus caras
            panel(m_mainLayer, 220.f, 225.f, 416.f, 52.f);
            char const* faces[5] = {
                "difficulty_01_btn_001.png", "difficulty_02_btn_001.png", "difficulty_03_btn_001.png",
                "difficulty_05_btn_001.png", "difficulty_06_btn_001.png"
            };
            for (int diff = 0; diff < 5; diff++) {
                auto node = CCNode::create();
                node->setContentSize({ 76.f, 46.f });
                if (auto face = CCSprite::createWithSpriteFrameName(faces[diff])) {
                    face->setScale(.7f);
                    face->setPosition({ 38.f, 29.f });
                    node->addChild(face);
                }
                label(node, rc::diffName(diff), 38.f, 7.f, 70.f, .38f);
                item(menu, node, 56.f + diff * 82.f, 225.f, [this, diff] {
                    rc::setActive(rc::generate(diff));
                    this->refresh();
                });
            }

            // Tarjeta del reto actual
            panel(m_mainLayer, 220.f, 146.f, 416.f, 96.f);
            m_card = CCNode::create();
            m_mainLayer->addChild(m_card);

            auto playSprite = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
            playSprite->setScale(.65f);
            item(menu, playSprite, 380.f, 146.f, [] {
                if (auto c = rc::active()) play(*c);
                else alert("Sin reto", "Elige primero una dificultad.");
            });

            // Botones inferiores
            auto refresh = [this] { this->refresh(); };
            button(menu, "Infinito", 375.f, 268.f, [refresh] { InfinitePopup::open(refresh); },
                "GJ_button_03.png", .55f);
            auto use = [refresh](rc::Challenge c) {
                rc::setActive(c);
                refresh();
            };

            button(menu, "Diario", 62.f, 72.f, [use] {
                if (auto c = rc::daily()) use(*c);
                else alert("Diario", "Ya jugaste el reto de hoy. Vuelve manana.");
            }, "GJ_button_03.png");
            button(menu, "Online", 167.f, 72.f, [use] { openOnline(use); }, "GJ_button_02.png");
            button(menu, "Categorias", 280.f, 72.f, [use] {
                std::vector<Row> rows;
                for (int i = 0; i < rc::CATEGORIES; i++) {
                    rows.push_back({ rc::categoryName(i), rc::categoryInfo(i), "Elegir",
                        [use, i] { use(rc::category(i)); } });
                }
                ListPopup::open("Categorias", rows);
            }, "GJ_button_02.png");
            button(menu, "Crear", 385.f, 72.f, [refresh] { CustomPopup::open(refresh); }, "GJ_button_02.png");

            button(menu, "Mis retos", 58.f, 42.f, [use] { openSaved(use); }, "GJ_button_04.png", .5f);
            button(menu, "Pegar", 140.f, 42.f, [use] {
                if (auto c = rc::fromCode(utils::clipboard::read())) use(*c);
                else alert("Codigo", "Copia primero un codigo que empiece con RC-");
            }, "GJ_button_04.png", .5f);
            button(menu, "Compartir", 232.f, 42.f, [] {
                if (auto c = rc::active()) {
                    utils::clipboard::write(rc::toCode(*c));
                    alert("Compartir", "Codigo copiado. Tu amigo lo copia y toca Pegar.");
                }
                else alert("Sin reto", "Elige primero una dificultad.");
            }, "GJ_button_04.png", .5f);
            button(menu, "Historial", 340.f, 42.f, [use] {
                std::vector<Row> rows;
                for (auto const& e : rc::history()) {
                    Row row{ e.title, e.subtitle, "", nullptr };
                    if (auto c = rc::fromCode(e.code)) {
                        row.action = "Repetir";
                        row.run = [use, c = *c] { use(c); };
                    }
                    rows.push_back(row);
                }
                ListPopup::open("Historial", rows, "Aun no has terminado ningun reto.");
            }, "GJ_button_04.png", .5f);

            button(menu, "Estadisticas", 92.f, 15.f, [] { StatsPopup::open(); }, "GJ_button_05.png", .45f);
            button(menu, "Insignias", 213.f, 15.f, [] {
                std::vector<Row> rows;
                for (auto const& b : rc::badges()) {
                    rows.push_back({ b.name, fmt::format("{} - {}", b.detail, b.unlocked ? "Conseguida" : "Bloqueada"),
                        "", nullptr, nullptr, !b.unlocked });
                }
                ListPopup::open("Insignias", rows);
            }, "GJ_button_05.png", .45f);
            button(menu, "Actualizar", 332.f, 15.f, [] { rc::checkUpdate(true); }, "GJ_button_05.png", .45f);

            label(m_mainLayer, Mod::get()->getVersion().toVString(), 412.f, 12.f, 40.f, .3f);

            this->refresh();
            return true;
        }

        static void openOnline(std::function<void(rc::Challenge)> use) {
            std::vector<Row> rows;
            for (auto const& c : rc::onlineList()) {
                auto title = c.name.empty() ? fmt::format("{} {}%", rc::title(c), c.target) : c.name;
                auto sub = fmt::format("{}: {} {}% - {}", rc::diffName(c.diff), rc::title(c), c.target, rc::rules(c));
                rows.push_back({ title, sub, "Elegir", [use, c] { use(c); } });
            }
            ListPopup::open("Retos online", rows, "Toca Recargar (necesitas internet)", "Recargar", [use] {
                rc::fetchOnline([use](bool ok) {
                    if (ok) openOnline(use);
                    else alert("Online", "No se pudo descargar la lista.");
                });
            });
        }

        static void openSaved(std::function<void(rc::Challenge)> use) {
            std::vector<Row> rows;
            auto items = rc::saved();
            for (size_t i = 0; i < items.size(); i++) {
                auto c = items[i];
                rows.push_back({ c.name, rc::rules(c), "Jugar", [use, c] { use(c); },
                    [use, i] { rc::removeSaved(i); openSaved(use); } });
            }
            ListPopup::open("Mis retos", rows, "Guarda retos desde el boton Crear.");
        }

        void refresh() {
            m_card->removeAllChildren();
            auto c = rc::active();
            if (!c) {
                label(m_card, "Elige una dificultad", 180.f, 155.f, 280.f, .65f, "goldFont.fnt");
                label(m_card, "o prueba el reto Diario", 180.f, 130.f, 280.f, .45f);
                return;
            }
            auto title = c->name.empty() ? rc::title(*c) : c->name;
            std::string kind = c->kind == "daily" ? "DIARIO - " : "";
            if (c->kind == "infinite") {
                auto r = rc::run();
                kind = fmt::format("INFINITO (llevas {}) - ", r ? r->score : 0);
            }
            label(m_card, title, 180.f, 178.f, 300.f, .7f, "goldFont.fnt");
            label(m_card, fmt::format("{}{}  |  {}", kind, rc::diffName(c->diff), rc::title(*c)),
                180.f, 158.f, 300.f, .4f);
            label(m_card, fmt::format("Llega al {}%", c->target), 180.f, 138.f, 300.f, .65f)
                ->setColor({ 110, 255, 120 });
            label(m_card, rc::rules(*c), 180.f, 119.f, 300.f, .4f);
            label(m_card, fmt::format("Tu record en este nivel: {}%", rc::best(rc::recordKey(*c))),
                180.f, 105.f, 300.f, .3f)->setColor({ 120, 220, 255 });
        }

    public:
        static void open() {
            auto ret = new MainPopup();
            if (ret->init()) {
                ret->autorelease();
                ret->show();
                return;
            }
            delete ret;
        }
    };
}

namespace rc {
    void openMenu() {
        MainPopup::open();
    }
}
