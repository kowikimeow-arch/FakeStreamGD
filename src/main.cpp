#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "Overlay.hpp"

using namespace fake;

// ============================================================================ popups
class ChannelPopup : public Popup {
protected:
    TextInput* input = nullptr;
    bool first = false;

    bool init(bool isFirst) {
        if (!Popup::init(260.f, 150.f)) return false;
        first = isFirst;
        this->setTitle(first ? "Welcome! Your channel name" : "Channel name");

        input = TextInput::create(200.f, "Channel name", "chatFont.fnt");
        input->setMaxCharCount(24);
        auto cur = SS("channel_name");
        input->setString(cur.empty() ? "kbit_gd" : cur);
        input->setPosition(130.f, 85.f);
        m_mainLayer->addChild(input);

        auto menu = CCMenu::create();
        menu->setPosition(0.f, 0.f);
        m_mainLayer->addChild(menu);
        auto ok = CCMenuItemExt::createSpriteExtra(ButtonSprite::create("Save"), [this](CCMenuItemSpriteExtra*) {
            auto s = input->getString();
            if (s.empty()) s = "kbit_gd";
            Mod::get()->setSettingValue<std::string>("channel_name", s);
            Mod::get()->setSavedValue<bool>("channel-set", true);
            this->onClose(nullptr);
        });
        ok->setPosition(130.f, 32.f);
        menu->addChild(ok);
        return true;
    }

public:
    static ChannelPopup* create(bool first) {
        auto r = new ChannelPopup();
        if (r && r->init(first)) {
            r->autorelease();
            return r;
        }
        delete r;
        return nullptr;
    }
};

class FSMenuPopup : public Popup {
protected:
    bool init() {
        if (!Popup::init(280.f, 200.f)) return false;
        this->setTitle("Fake Stream");

        auto menu = CCMenu::create();
        menu->setPosition(0.f, 0.f);
        m_mainLayer->addChild(menu);

        auto add = [&](char const* txt, float y, auto cb) {
            auto b = CCMenuItemExt::createSpriteExtra(ButtonSprite::create(txt, 200, true, "bigFont.fnt", "GJ_button_01.png", 30.f, 0.7f), cb);
            b->setPosition(140.f, y);
            menu->addChild(b);
        };
        add("Edit layout", 140.f, [this](CCMenuItemSpriteExtra*) {
            this->onClose(nullptr);
            Overlay::ensure();
            if (Overlay::inst) Overlay::inst->beginEdit();
        });
        add("Settings", 105.f, [](CCMenuItemSpriteExtra*) { openSettingsPopup(Mod::get(), false); });
        add("Channel name", 70.f, [](CCMenuItemSpriteExtra*) { ChannelPopup::create(false)->show(); });
        add("Show / hide", 35.f, [](CCMenuItemSpriteExtra*) { Overlay::toggleVisible(); });
        return true;
    }

public:
    static FSMenuPopup* create() {
        auto r = new FSMenuPopup();
        if (r && r->init()) {
            r->autorelease();
            return r;
        }
        delete r;
        return nullptr;
    }
};

// ============================================================================ menu
class $modify(FSMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        Overlay::ensure();

        auto spr = CircleButtonSprite::create(CCLabelBMFont::create("FS", "bigFont.fnt"));
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [](CCMenuItemSpriteExtra*) { FSMenuPopup::create()->show(); });
        btn->setID("fakestream-button");
        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        }

        if (!Mod::get()->getSavedValue<bool>("channel-set") && SS("channel_name").empty()) {
            this->runAction(CCSequence::create(
                CCDelayTime::create(0.7f),
                CCCallFunc::create(this, callfunc_selector(FSMenu::showChannelPopup)),
                nullptr));
        }
        return true;
    }

    void showChannelPopup() { ChannelPopup::create(true)->show(); }
};

// ============================================================================ gameplay
class $modify(FSPlay, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        Overlay::ensure();
        Stream::get()->onLevelEnter(level);
        return true;
    }

    int pct() { return m_level->isPlatformer() ? 0 : (int)this->getCurrentPercent(); }

    void resetLevel() {
        PlayLayer::resetLevel();
        Stream::get()->onRespawn();
    }

    void destroyPlayer(PlayerObject* p, GameObject* o) {
        int percent = pct();
        bool before = m_player1->m_isDead || m_player2->m_isDead;
        PlayLayer::destroyPlayer(p, o);
        bool after = m_player1->m_isDead || m_player2->m_isDead;
        if (!before && after) Stream::get()->onDeath(percent);
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        Stream::get()->onComplete();
    }

    void onQuit() {
        int percent = pct();
        PlayLayer::onQuit();
        Stream::get()->onExit(percent);
    }

    void togglePracticeMode(bool on) {
        PlayLayer::togglePracticeMode(on);
        Stream::get()->onPractice(on);
    }

    void storeCheckpoint(CheckpointObject* c) {
        PlayLayer::storeCheckpoint(c);
        Stream::get()->onCheckpoint();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!m_player1) return;
        auto p = m_player1;
        Snap s;
        s.mode = p->m_isShip ? 1 : p->m_isBall ? 2 : p->m_isBird ? 3 : p->m_isDart ? 4 : p->m_isRobot ? 5 : p->m_isSpider ? 6 : p->m_isSwing ? 7 : 0;
        s.mini = p->m_vehicleSize != 1.f;
        s.flip = p->m_isUpsideDown;
        s.dual = m_gameState.m_isDualMode;
        s.speed = p->m_playerSpeed;
        Stream::get()->onFrame(pct(), s);
    }
};

class $modify(FSBase, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (down && button == 1 && PlayLayer::get()) Stream::get()->clicks++;
    }
};

// ============================================================================ hotkey (desktop)
#ifdef GEODE_IS_DESKTOP
class $modify(FSKeys, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(enumKeyCodes key, bool down, bool repeat, double timestamp) {
        if (down && !repeat && key == KEY_H && this->getControlKeyPressed()) {
            Overlay::toggleVisible();
            return true;
        }
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, down, repeat, timestamp);
    }
};
#endif
