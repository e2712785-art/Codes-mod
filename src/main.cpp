#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <sstream>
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
    return Mod::get()->getSavedValue<bool>("unlocked", false);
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
            ButtonSprite::create("OK"), this, menu_selector(TextPopup::onOk));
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
        if (lower(text) == "coden/a") {
            Mod::get()->setSavedValue("unlocked", true);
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


static std::string apiKey() {
    return Mod::get()->getSettingValue<std::string>("api-key");
}

// Convierte lineas "id,columna,fila" en objetos. Ignora todo lo que no sea valido.
static std::string parseObjects(std::string const& answer, float startX, bool onlyDeco) {
    std::istringstream lines(answer);
    std::string line, out;
    int total = 0;
    while (std::getline(lines, line) && total < 2000) {
        std::istringstream parts(line);
        int id, col, row;
        char c1, c2;
        if (!(parts >> id >> c1 >> col >> c2 >> row) || c1 != ',' || c2 != ',') continue;
        bool solid = id == 1 || id == 8;
        bool deco = (id >= 50 && id <= 54) || (id >= 85 && id <= 87);
        if (!(deco || (solid && !onlyDeco))) continue;
        if (col < 0 || col > 1000 || row < 0 || row > 40) continue;
        out += object(id, startX + col * 30, row * 30 + 15.f, deco ? 1 : 0);
        total++;
    }
    return out;
}

class $modify(CodesEditorUI, EditorUI) {
    struct Fields {
        async::TaskHolder<web::WebResponse> m_request;
        bool m_busy = false;
    };

    void askClaude(std::string prompt, std::string colors, float startX, bool onlyDeco) {
        if (m_fields->m_busy) {
            Notification::create("Espera, la IA sigue trabajando")->show();
            return;
        }
        m_fields->m_busy = true;
        Notification::create("Claude esta pensando...")->show();

        matjson::Value message;
        message["role"] = "user";
        message["content"] = prompt;
        matjson::Value body;
        body["model"] = "claude-haiku-5-5";
        body["max_tokens"] = 8000;
        body["messages"] = std::vector<matjson::Value>{ message };

        auto req = web::WebRequest();
        req.header("x-api-key", apiKey());
        req.header("anthropic-version", "2023-06-01");
        req.header("content-type", "application/json");
        req.timeout(asp::Duration::fromSecs(120));
        req.bodyJSON(body);

        m_fields->m_request.spawn(req.post("https://api.anthropic.com/v1/messages"),
            [this, colors, startX, onlyDeco](web::WebResponse res) {
                m_fields->m_busy = false;
                if (!res.ok()) {
                    auto msg = fmt::format("Error de la IA ({}). Revisa tu clave y saldo", res.code());
                    Notification::create(msg, NotificationIcon::Error)->show();
                    return;
                }
                std::string answer;
                auto json = res.json().unwrapOr(matjson::Value());
                for (auto const& block : json["content"]) {
                    answer += block["text"].asString().unwrapOr("");
                }
                auto objects = parseObjects(answer, startX, onlyDeco);
                if (objects.empty()) {
                    Notification::create("La IA no devolvio objetos", NotificationIcon::Error)->show();
                    return;
                }
                m_editorLayer->createObjectsFromString(colors + objects, false, false);
                Notification::create("Listo", NotificationIcon::Success)->show();
            });
    }
    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) return false;
        auto size = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({size.width / 2, size.height - 55});
        auto make = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Crear"), this, menu_selector(CodesEditorUI::onMake));
        auto deco = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("DC"), this, menu_selector(CodesEditorUI::onDeco));
        make->setPosition({-40, 0});
        deco->setPosition({40, 0});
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

            if (!apiKey().empty()) {
                auto prompt = "Disena un nivel de Geometry Dash (solo modo cubo, velocidad normal) segun esta peticion: " + input +
                    "\nResponde SOLO lineas con formato id,columna,fila (enteros). ids: 1=bloque, 8=pincho, 50-54 y 85-87=decoracion. "
                    "Fila 0 es el suelo. Nunca mas de 3 pinchos seguidos, deja al menos 4 columnas libres entre obstaculos. "
                    "La decoracion va en filas 4 a 10. Maximo 500 lineas.";
                this->askClaude(prompt, theme(text, start - 150), start, false);
                return;
            }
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
            if (!apiKey().empty()) {
                auto prompt = "Decora una estructura de Geometry Dash con este estilo: " + input +
                    "\nBloques de la estructura (columna,fila):\n";
                for (size_t n = 0; n < points.size() && n < 400; n++) {
                    prompt += fmt::format("{},{}\n", static_cast<int>((points[n].x - minX) / 30), static_cast<int>(points[n].y / 30));
                }
                prompt += "Responde SOLO lineas con formato id,columna,fila (enteros). ids permitidos: 50-54 y 85-87 (decoracion). "
                    "Coloca la decoracion alrededor de la estructura sin tapar el camino. Maximo 400 lineas.";
                this->askClaude(prompt, theme(text, minX - 60), minX, true);
                return;
            }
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
