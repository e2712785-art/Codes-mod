#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <algorithm>
#include <random>
#include <cctype>

using namespace geode::prelude;

static std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
static bool has(std::string const& text, char const* word) {
    return text.find(word) != std::string::npos;
}
static bool unlocked() {
    return Mod::get()->getSavedValue<bool>("unlocked-v2", false);
}

class TextPopup : public Popup {
protected:
    TextInput* m_input = nullptr;
    Function<void(std::string)> m_done;

    bool init(char const* title, char const* hint, Function<void(std::string)> done) {
        if (!Popup::init(340.f, 160.f)) return false;
        m_done = std::move(done);
        this->setTitle(title);
        m_input = TextInput::create(290.f, hint);
        m_input->setCommonFilter(CommonFilter::Any);
        m_input->setMaxCharCount(60);
        m_mainLayer->addChildAtPosition(m_input, Anchor::Center, ccp(0, 8));
        auto ok = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Confirmar"), this, menu_selector(TextPopup::onOk));
        m_buttonMenu->addChildAtPosition(ok, Anchor::Center, ccp(0, -45));
        return true;
    }
    void onOk(CCObject*) {
        m_done(std::string(m_input->getString()));
        this->onClose(nullptr);
    }
public:
    static TextPopup* create(char const* title, char const* hint, Function<void(std::string)> done) {
        auto ret = new TextPopup();
        if (ret->init(title, hint, std::move(done))) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

static void askCode() {
    TextPopup::create("Codes", "Escribe el codigo", [](std::string text) {
        if (lower(text) == "antibot50") {
            Mod::get()->setSavedValue("unlocked-v2", true);
            Notification::create("Desbloqueado", NotificationIcon::Success)->show();
        } else {
            Notification::create("Codigo incorrecto", NotificationIcon::Error)->show();
        }
    })->show();
}

// ---------- Generador ----------
static std::mt19937& rng() {
    static std::mt19937 gen{std::random_device{}()};
    return gen;
}
static int roll(int a, int b) {
    return std::uniform_int_distribution<int>(a, b)(rng());
}
static std::vector<std::string> words(std::string const& text) {
    std::vector<std::string> out;
    std::string current;
    for (char c : text) {
        if (std::isalpha(static_cast<unsigned char>(c))) current += c;
        else if (!current.empty()) { out.push_back(current); current.clear(); }
    }
    if (!current.empty()) out.push_back(current);
    return out;
}

static void put(std::string& out, int id, float x, float y, int color = 0, int layer = 0) {
    out += fmt::format("1,{},2,{},3,{}", id, x, y);
    if (color) out += fmt::format(",21,{}", color);
    if (layer) out += fmt::format(",24,{}", layer);
    out += ";";
}

struct Theme { int bg[3]; int main[3]; };
static constexpr Theme THEMES[] = {
    {{90, 10, 0}, {255, 90, 0}},    // fuego
    {{0, 50, 100}, {150, 230, 255}},// hielo
    {{60, 0, 90}, {190, 60, 255}},  // neon
    {{0, 60, 20}, {90, 255, 90}},   // bosque
    {{70, 0, 0}, {255, 20, 40}},    // sangre
};
static int themeFrom(std::string const& text) {
    char const* names[] = {"fuego", "hielo", "neon", "bosque", "sangre"};
    for (int i = 0; i < 5; i++) if (has(text, names[i])) return i;
    return -1;
}
static void colors(std::string& out, int t, float x) {
    auto const& th = THEMES[t];
    int i = 0;
    auto trigger = [&](int channel, int r, int g, int b) {
        out += fmt::format("1,899,2,{},3,{},7,{},8,{},9,{},10,0.5,23,{},35,1;",
            x, 600 + 30 * i++, r, g, b, channel);
    };
    trigger(1000, th.bg[0], th.bg[1], th.bg[2]);
    trigger(1001, th.bg[0] / 2, th.bg[1] / 2, th.bg[2] / 2);
    trigger(1, th.main[0], th.main[1], th.main[2]);
    trigger(2, 255, 255, 255);
    trigger(3, th.main[0] / 2, th.main[1] / 2, th.main[2] / 2);
}

// Decoracion de fondo de una columna
static void scenery(std::string& out, float x, int column) {
    if (column % 2 == 0) put(out, 50 + roll(0, 4), x, roll(1, 4) * 30 + 15.f, 3, -3);
    if (column % 3 == 0) put(out, 85 + roll(0, 2), x, roll(6, 11) * 30 + 15.f, 3, -3);
    if (column % 5 == 0) put(out, 50 + roll(0, 4), x, roll(5, 9) * 30 + 15.f, 1, -1);
    put(out, 50 + roll(0, 4), x, 345.f + (column % 2) * 30, 2, -1);
}

static void portals(std::string& out, int id, float x) {
    for (int y = 45; y <= 315; y += 90) put(out, id, x, static_cast<float>(y));
}

// level: 0 (facil) a 9 (extreme demon)
static std::string buildLevel(std::string const& text, int level, float start) {
    std::vector<int> parts; // 0 cubo, 1 nave, 2 bola, 3 wave
    for (auto const& w : words(text)) {
        if (w == "cubo" || w == "cube") parts.push_back(0);
        else if (w == "nave" || w == "ship") parts.push_back(1);
        else if (w == "bola" || w == "ball") parts.push_back(2);
        else if (w == "wave" || w == "ola") parts.push_back(3);
    }
    if (parts.empty()) {
        parts = {0, 1, 2, 3};
        std::shuffle(parts.begin(), parts.end(), rng());
    }
    if (parts.size() > 8) parts.resize(8);

    int length = 70;
    if (has(text, "corto")) length = 45;
    if (has(text, "largo")) length = 120;
    int fixedTheme = themeFrom(text);
    int theme = fixedTheme >= 0 ? fixedTheme : roll(0, 4);

    std::string out;
    float x0 = start;
    auto X = [&](int c) { return x0 + c * 30; };
    auto block = [&](int c, int row) { put(out, 1, X(c), row * 30 + 15.f, 1); };
    auto spike = [&](int c, int row, bool down) {
        out += fmt::format("1,8,2,{},3,{},21,1{};", X(c), row * 30 + 15.f, down ? ",5,1" : "");
    };

    for (int mode : parts) {
        colors(out, theme, X(0));
        int const ids[] = {12, 13, 47, 660};
        portals(out, 10, X(1));
        portals(out, ids[mode], X(2));
        for (int c = 0; c < length; c++) scenery(out, X(c), c);

        if (mode == 0) {
            int maxSpikes = level < 2 ? 1 : (level < 5 ? 2 : 3);
            int c = 12;
            while (c < length - 4) {
                int n = roll(level > 7 ? 2 : 1, maxSpikes);
                for (int j = 0; j < n; j++) spike(c + j, 0, false);
                c += n + std::max(4, 10 - level * 2 / 3) + roll(0, level > 6 ? 1 : 3);
            }
        } else if (mode == 2) {
            for (int c = 4; c < length; c++) block(c, 6);
            bool top = false;
            int c = 14;
            while (c < length - 6) {
                int n = roll(1, level < 3 ? 1 : (level < 7 ? 2 : 3));
                for (int j = 0; j < n; j++) spike(c + j, top ? 5 : 0, top);
                top = !top;
                c += n + std::max(6, 12 - level * 2 / 3) + roll(0, 2);
            }
        } else {
            bool wave = mode == 3;
            // medio ancho del pasillo
            int half = level < 3 ? 3 : (level < 7 ? 2 : 1);
            if (!wave) half += 1;
            int h = half + 1, dir = 1, run = roll(3, 5);
            for (int c = 10; c < length - 2; c++) {
                int w = c < 16 ? half + 2 : half;
                if (c >= 16) {
                    if (wave) {
                        if (run <= 0 || h + half >= 9 || h - half <= 0) {
                            if (h + half >= 9) dir = -1;
                            else if (h - half <= 0) dir = 1;
                            else dir = -dir;
                            run = roll(2, level > 6 ? 4 : 6);
                        }
                        h += dir;
                        run--;
                    } else if (c % (level > 6 ? 3 : 5) == 0) {
                        h = std::clamp(h + roll(-1, 1), half, 10 - half);
                    }
                }
                for (int row = 0; row < h - w; row++) block(c, row);
                for (int row = h + w + 1; row <= 11; row++) block(c, row);
            }
        }
        x0 += (length + 4) * 30;
        if (fixedTheme < 0) theme = (theme + 1 + roll(0, 2)) % 5;
    }
    portals(out, 10, X(0));
    portals(out, 12, X(1));
    return out;
}

class DifficultyPopup : public Popup {
protected:
    Function<void(int)> m_done;

    bool init(Function<void(int)> done) {
        if (!Popup::init(400.f, 240.f)) return false;
        m_done = std::move(done);
        this->setTitle("Dificultad");
        char const* names[] = {"Easy", "Normal", "Hard", "Harder", "Insane",
            "Easy Demon", "Medium Demon", "Hard Demon", "Insane Demon", "Extreme Demon"};
        for (int i = 0; i < 10; i++) {
            auto sprite = ButtonSprite::create(names[i]);
            sprite->setScale(0.65f);
            auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(DifficultyPopup::onPick));
            button->setTag(i);
            m_buttonMenu->addChildAtPosition(button, Anchor::Center,
                ccp(i < 5 ? -90 : 90, 65 - (i % 5) * 36));
        }
        return true;
    }
    void onPick(CCObject* sender) {
        int level = static_cast<CCNode*>(sender)->getTag();
        auto done = std::move(m_done);
        this->onClose(nullptr);
        done(level);
    }
public:
    static DifficultyPopup* create(Function<void(int)> done) {
        auto ret = new DifficultyPopup();
        if (ret->init(std::move(done))) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(CodesEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) return false;
        auto size = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({size.width / 2, size.height - 55});
        auto make = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Construir"), this, menu_selector(CodesEditorUI::onMake));
        auto deco = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Decorar"), this, menu_selector(CodesEditorUI::onDeco));
        make->setPosition({-60, 0});
        deco->setPosition({60, 0});
        menu->addChild(make);
        menu->addChild(deco);
        menu->setScale(0.7f);
        menu->setID("tools"_spr);
        this->addChild(menu, 10);
        return true;
    }

    void onMake(CCObject*) {
        if (!unlocked()) return askCode();
        DifficultyPopup::create([this](int level) {
            TextPopup::create("Crear nivel", "Ej: cubo wave nave bola fuego", [this, level](std::string input) {
                float start = 450.f;
                for (auto obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
                    start = std::max(start, obj->getPositionX() + 300.f);
                }
                start = static_cast<int>(start / 30) * 30 + 15.f;
                auto data = buildLevel(lower(input), level, start);
                m_editorLayer->createObjectsFromString(data, false, false);
                Notification::create("Nivel creado. Pruebalo", NotificationIcon::Success)->show();
            })->show();
        })->show();
    }

    void onDeco(CCObject*) {
        if (!unlocked()) return askCode();
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            Notification::create("Selecciona una estructura primero", NotificationIcon::Error)->show();
            return;
        }
        std::vector<CCPoint> points;
        for (auto obj : CCArrayExt<GameObject*>(selected)) points.push_back(obj->getPosition());

        TextPopup::create("Decorar", "Ej: fuego, hielo, neon, bosque", [this, points](std::string input) {
            auto text = lower(input);
            float minX = points[0].x;
            for (auto const& p : points) minX = std::min(minX, p.x);
            std::string data;
            int t = themeFrom(text);
            colors(data, t >= 0 ? t : roll(0, 4), minX - 60);
            int i = 0;
            for (auto const& p : points) {
                put(data, 50 + roll(0, 4), p.x, p.y + 30, 1, -1);
                if (i % 2 == 0) put(data, 50 + roll(0, 4), p.x, p.y - 30, 2, -1);
                if (i % 3 == 0) put(data, 85 + roll(0, 2), p.x, p.y + 90, 3, -3);
                if (i % 4 == 0) put(data, 50 + roll(0, 4), p.x + 30, p.y + 150, 3, -3);
                if (++i >= 600) break;
            }
            m_editorLayer->createObjectsFromString(data, false, false);
            Notification::create("Decorado", NotificationIcon::Success)->show();
        })->show();
    }
};

class $modify(CodesMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        if (auto menu = this->getChildByID("bottom-menu")) {
            auto button = CCMenuItemSpriteExtra::create(
                ButtonSprite::create("Codes"), this, menu_selector(CodesMenuLayer::onCodes));
            button->setID("codes-button"_spr);
            menu->addChild(button);
            menu->updateLayout();
        }
        return true;
    }
    void onCodes(CCObject*) { askCode(); }
};
