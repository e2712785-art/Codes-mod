#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>

using namespace geode::prelude;

class CodesPopup : public Popup {
protected:
    TextInput* m_email = nullptr;
    TextInput* m_code = nullptr;
    async::TaskHolder<web::WebResponse> m_request;

    bool init() {
        if (!Popup::init(320.f, 220.f)) return false;
        this->setTitle("Codes");

        m_email = TextInput::create(260.f, "Tu correo");
        m_email->setCommonFilter(CommonFilter::Any);
        m_email->setMaxCharCount(80);
        m_mainLayer->addChildAtPosition(m_email, Anchor::Center, ccp(0, 45));

        auto send = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Enviar codigo"), this, menu_selector(CodesPopup::onSend));
        m_buttonMenu->addChildAtPosition(send, Anchor::Center, ccp(0, 8));

        m_code = TextInput::create(160.f, "Codigo");
        m_code->setCommonFilter(CommonFilter::Any);
        m_code->setMaxCharCount(6);
        m_mainLayer->addChildAtPosition(m_code, Anchor::Center, ccp(0, -32));

        auto check = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Comprobar"), this, menu_selector(CodesPopup::onCheck));
        m_buttonMenu->addChildAtPosition(check, Anchor::Center, ccp(0, -72));
        return true;
    }

    void request(std::string const& action) {
        auto url = Mod::get()->getSettingValue<std::string>("script-url");
        if (url.empty()) {
            Notification::create("Pon la URL del script en los ajustes del mod")->show();
            return;
        }
        auto req = web::WebRequest();
        req.param("accion", action);
        req.param("correo", std::string(m_email->getString()));
        req.param("codigo", std::string(m_code->getString()));
        m_request.spawn(req.get(url), [action](web::WebResponse res) {
            auto text = res.string().unwrapOr("");
            if (!res.ok() || text != "OK") {
                auto msg = text.starts_with("ERROR") ? text : std::string("Error de conexion");
                Notification::create(msg, NotificationIcon::Error)->show();
                return;
            }
            if (action == "enviar") {
                Notification::create("Codigo enviado, mira tu correo", NotificationIcon::Success)->show();
            } else {
                Mod::get()->setSavedValue("unlocked", true);
                Notification::create("Desbloqueado", NotificationIcon::Success)->show();
            }
        });
    }

    void onSend(CCObject*) { request("enviar"); }
    void onCheck(CCObject*) { request("comprobar"); }

public:
    static CodesPopup* create() {
        auto ret = new CodesPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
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

    void onCodes(CCObject*) {
        CodesPopup::create()->show();
    }
};
