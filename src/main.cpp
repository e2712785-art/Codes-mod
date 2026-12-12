#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <algorithm>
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

static std::string object(int id, float x, float y, int color = 0) {
    auto s = fmt::format("1,{},2,{},3,{}", id, x, y);
    if (color) s += fmt::format(",21,{},24,-1", color);
    return s + ";";
}

// Triggers de color del tema (fondo, suelo y canales 1 y 2)
static std::string theme(std::string const& text, float x) {
    int r = 60, g = 0, b = 90, r2 = 190, g2 = 60, b2 = 255;
    if (has(text, "fuego")) { r = 90; g = 10; b = 0; r2 = 255; g2 = 90; b2 = 0; }
    else if (has(text, "hielo")) { r = 0; g = 50; b = 100; r2 = 150; g2 = 230; b2 = 255; }
    else if (has(text, "bosque")) { r = 0; g = 60; b = 20; r2 = 90; g2 = 255; b2 = 90; }
    std::string out;
    auto trigger = [&](int channel, int cr, int cg, int cb) {
        out += fmt::format("1,899,2,{},3,{},7,{},8,{},9,{},10,0.5,23,{},35,1;",
            x, 600 + channel % 7 * 30, cr, cg, cb, channel);
    };
    trigger(1000, r, g, b);
    trigger(1001, r / 2, g / 2, b / 2);
    trigger(1, r2, g2, b2);
    trigger(2, 255, 255, 255);
    return out;
}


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
        TextPopup::create("Crear nivel", "Ej: dificil fuego largo", [this](std::string input) {
            auto text = lower(input);
            int maxSpikes = 2, gap = 6, groups = 15;
            if (has(text, "facil")) { maxSpikes = 1; gap = 8; }
            if (has(text, "dificil")) { maxSpikes = 3; gap = 5; }
            if (has(text, "extrem") || has(text, "demon")) { maxSpikes = 3; gap = 4; groups = 25; }
            if (has(text, "corto")) groups = 8;
            if (has(text, "largo")) groups = 40;

            float start = 450.f;
            for (auto obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
                start = std::max(start, obj->getPositionX() + 300.f);
            }
            start = static_cast<int>(start / 30) * 30 + 15.f;

            std::string data = theme(text, start - 150);
            float x = start;
            for (int i = 0; i < groups; i++) {
                int count = 1 + (i * 7 + 3) % maxSpikes;
                for (int j = 0; j < count; j++) data += object(8, x + j * 30, 15);
                data += object(85 + i % 3, x + 60, 195 + (i % 3) * 30, 2);
                data += object(50 + i % 5, x + 150, 135 + (i % 4) * 30, 1);
                x += (count + gap) * 30;
            }
            m_editorLayer->createObjectsFromString(data, false, false);
            Notification::create("Nivel creado. Pruebalo", NotificationIcon::Success)->show();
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
            std::string data = theme(text, minX - 60);
            int i = 0;
            for (auto const& p : points) {
                if (i % 2 == 0) data += object(50 + i % 5, p.x, p.y + 30, 1);
                if (i % 5 == 0) data += object(85 + i % 3, p.x, p.y + 90, 2);
                i++;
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
