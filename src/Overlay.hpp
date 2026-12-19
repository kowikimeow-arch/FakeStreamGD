#pragma once
#include <Geode/ui/OverlayManager.hpp>
#include "Widgets.hpp"

namespace fake {

class Overlay : public CCLayer {
public:
    inline static Overlay* inst = nullptr;

    static void ensure() {
        if (inst) return;
        auto o = new Overlay();
        if (o && o->init()) {
            o->autorelease();
            inst = o;
            OverlayManager::get()->addChild(o);
        } else {
            delete o;
        }
    }

    static void toggleVisible() {
        ensure();
        if (!inst) return;
        inst->userVisible = !inst->userVisible;
        Notification::create(inst->userVisible ? "Fake Stream: ON" : "Fake Stream: OFF", NotificationIcon::None, 1.f)->show();
    }

    bool isEditing() const { return editMode; }

    bool init() override {
        if (!CCLayer::init()) return false;
        setID("fakestream-overlay");
        setZOrder(10000);

        chat = ChatWidget::create();
        donation = DonationWidget::create();
        els = {ChannelWidget::create(), chat, ViewerWidget::create(), WebcamWidget::create(), PulseWidget::create(), donation};
        for (auto e : els) addChild(e);

        outline = CCDrawNode::create();
        addChild(outline, 100);

        auto st = Stream::get();
        st->onMsg = [this](Msg const& m) { chat->push(m); };
        st->onDonate = [this](Donation const& d) {
            if (donation->enabled()) donation->show(d);
        };

        applyLayout();
        scheduleUpdate();
        return true;
    }

    // ------------------------------------------------------------ frame
    void update(float dt) override {
        auto st = Stream::get();
        if (!PlayLayer::get()) st->inLevel = false;

        // pause edge detection
        auto scene = CCDirector::get()->getRunningScene();
        bool paused = scene && scene->getChildByType<PauseLayer>(0) != nullptr;
        if (paused && !wasPaused) st->onPause();
        wasPaused = paused;

        st->update(dt);
        for (auto e : els) e->tick(dt);

        refreshT += dt;
        if (refreshT >= 0.5f) {
            refreshT = 0.f;
            for (auto e : els) e->refresh();
            applyLayout();
        }
        if (editMode) drawOutlines();
    }

    // ------------------------------------------------------------ visibility
    bool shouldShow() {
        if (!SB("enabled") || !userVisible) return false;
        auto scene = CCDirector::get()->getRunningScene();
        if (scene && scene->getChildByType<LevelEditorLayer>(0)) return false;
        if (editMode) return true;
        auto pl = PlayLayer::get();
        if (!pl && SB("hide_in_menus")) return false;
        if (pl && SB("hide_in_practice") && pl->m_isPracticeMode) return false;
        if (scene && SB("hide_in_pause") && scene->getChildByType<PauseLayer>(0)) return false;
        return true;
    }

    void applyLayout() {
        auto ws = CCDirector::get()->getWinSize();
        bool show = shouldShow();
        for (auto e : els) {
            if (dragging && e == selected) continue;
            LE le = getLE(e->id);
            bool en = e->enabled();
            e->setScale(le.s);
            float op = le.o * ((editMode && !en) ? 0.35f : 1.f);
            GLubyte o8 = (GLubyte)(std::clamp(op, 0.f, 1.f) * 255.f);
            if (o8 != e->lastOp) {
                e->lastOp = o8;
                e->setOpacity(o8);
            }
            e->setPosition({le.x * ws.width, le.y * ws.height});
            e->setVisible(show && (en || editMode));
        }
    }

    // ------------------------------------------------------------ edit mode
    void beginEdit() {
        if (editMode) return;
        editMode = true;
        selected = nullptr;
        setTouchMode(kCCTouchesOneByOne);
        setTouchEnabled(true);
        buildToolbar();
        donation->setPreview(true);
        Stream::get()->say("idle_calm", 6, 0.02f, 0.05f);
        applyLayout();
    }

    void endEdit() {
        if (!editMode) return;
        editMode = false;
        dragging = false;
        selected = nullptr;
        setTouchEnabled(false);
        if (toolbar) { toolbar->removeFromParent(); toolbar = nullptr; }
        if (info) { info->removeFromParent(); info = nullptr; }
        outline->clear();
        donation->setPreview(false);
        applyLayout();
    }

    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this, -150, true);
    }

    bool ccTouchBegan(CCTouch* t, CCEvent*) override {
        if (!editMode) return false;
        auto p = convertTouchToNodeSpace(t);
        selected = nullptr;
        for (auto it = els.rbegin(); it != els.rend(); ++it) {
            auto e = *it;
            if (e->isVisible() && e->boundingBox().containsPoint(p)) {
                selected = e;
                break;
            }
        }
        if (selected) {
            dragging = true;
            dragOff = selected->getPosition() - p;
        }
        updateInfo();
        return true;  // swallow everything while editing
    }

    void ccTouchMoved(CCTouch* t, CCEvent*) override {
        if (!dragging || !selected) return;
        auto ws = CCDirector::get()->getWinSize();
        auto p = convertTouchToNodeSpace(t) + dragOff;
        auto box = selected->boundingBox();
        float hw = box.size.width / 2.f, hh = box.size.height / 2.f;
        float x = std::clamp(p.x, hw, ws.width - hw);
        float y = std::clamp(p.y, hh, ws.height - hh);
        auto snap = [](float v, float target, float r) { return std::fabs(v - target) < r ? target : v; };
        x = snap(x, hw, 6.f); x = snap(x, ws.width - hw, 6.f); x = snap(x, ws.width / 2.f, 6.f);
        y = snap(y, hh, 6.f); y = snap(y, ws.height - hh, 6.f); y = snap(y, ws.height / 2.f, 6.f);
        selected->setPosition({x, y});
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override { finishDrag(); }
    void ccTouchCancelled(CCTouch*, CCEvent*) override { finishDrag(); }

private:
    std::vector<Element*> els;
    ChatWidget* chat = nullptr;
    DonationWidget* donation = nullptr;
    CCDrawNode* outline = nullptr;
    CCMenu* toolbar = nullptr;
    CCLabelBMFont* info = nullptr;
    Element* selected = nullptr;
    CCPoint dragOff;
    bool userVisible = true, editMode = false, dragging = false, wasPaused = false;
    float refreshT = 0.f;
    int presetIdx = 0;

    void finishDrag() {
        if (dragging && selected) {
            auto ws = CCDirector::get()->getWinSize();
            LE le = getLE(selected->id);
            le.x = selected->getPositionX() / ws.width;
            le.y = selected->getPositionY() / ws.height;
            setLE(selected->id, le);
        }
        dragging = false;
    }

    void updateInfo() {
        if (!info) return;
        std::string s = selected ? fmt::format("{}  scale {:.1f}  opacity {:.1f}", selected->id, getLE(selected->id).s, getLE(selected->id).o)
                                 : std::string("Drag an element. Tap to select.");
        info->setString(s.c_str());
    }

    void drawOutlines() {
        outline->clear();
        for (auto e : els) {
            if (!e->isVisible()) continue;
            auto b = e->boundingBox();
            CCPoint v[4] = {{b.getMinX(), b.getMinY()}, {b.getMaxX(), b.getMinY()}, {b.getMaxX(), b.getMaxY()}, {b.getMinX(), b.getMaxY()}};
            bool sel = e == selected;
            outline->drawPolygon(v, 4, ccColor4F{sel ? 1.f : 1.f, sel ? 0.9f : 1.f, sel ? 0.2f : 1.f, 0.08f}, 1.f,
                                 sel ? ccColor4F{1.f, 0.9f, 0.2f, 1.f} : ccColor4F{1.f, 1.f, 1.f, 0.6f});
        }
    }

    template <class F>
    void addBtn(char const* txt, float x, float y, F cb) {
        auto spr = ButtonSprite::create(txt);
        spr->setScale(0.5f);
        auto b = CCMenuItemExt::createSpriteExtra(spr, cb);
        b->setPosition(x, y);
        toolbar->addChild(b);
    }

    void buildToolbar() {
        auto ws = CCDirector::get()->getWinSize();
        float cx = ws.width / 2.f;
        toolbar = CCMenu::create();
        toolbar->setPosition(0.f, 0.f);
        toolbar->setTouchPriority(-200);
        addChild(toolbar, 200);

        info = mkLabel("", "bigFont.fnt", 0.3f);
        info->setPosition(cx, 62.f);
        addChild(info, 200);
        updateInfo();

        float y1 = 40.f, y2 = 18.f;
        addBtn("Done", cx - 99, y1, [this](CCMenuItemSpriteExtra*) { endEdit(); });
        addBtn("Reset", cx - 33, y1, [this](CCMenuItemSpriteExtra*) {
            applyPreset("Twitch");
            presetIdx = 0;
            applyLayout();
            updateInfo();
        });
        addBtn("Preset", cx + 33, y1, [this](CCMenuItemSpriteExtra*) {
            presetIdx = (presetIdx + 1) % (int)presetNames().size();
            applyPreset(presetNames()[presetIdx]);
            applyLayout();
            Notification::create("Preset: " + presetNames()[presetIdx], NotificationIcon::None, 0.8f)->show();
        });
        addBtn("Save My", cx + 99, y1, [this](CCMenuItemSpriteExtra*) {
            saveMyPreset();
            Notification::create("Saved to preset 'My'", NotificationIcon::Success, 0.8f)->show();
        });
        addBtn("Size+", cx - 112, y2, [this](CCMenuItemSpriteExtra*) { tweak(+0.1f, 0.f); });
        addBtn("Size-", cx - 56, y2, [this](CCMenuItemSpriteExtra*) { tweak(-0.1f, 0.f); });
        addBtn("On/Off", cx, y2, [this](CCMenuItemSpriteExtra*) {
            if (!selected) return;
            auto k = selected->enabledKey();
            Mod::get()->setSettingValue<bool>(k, !SB(k));
            applyLayout();
        });
        addBtn("Op+", cx + 56, y2, [this](CCMenuItemSpriteExtra*) { tweak(0.f, +0.1f); });
        addBtn("Op-", cx + 112, y2, [this](CCMenuItemSpriteExtra*) { tweak(0.f, -0.1f); });
    }

    void tweak(float ds, float dop) {
        if (!selected) return;
        LE le = getLE(selected->id);
        le.s = std::clamp(le.s + ds, 0.3f, 3.f);
        le.o = std::clamp(le.o + dop, 0.1f, 1.f);
        setLE(selected->id, le);
        applyLayout();
        updateInfo();
    }
};

}  // namespace fake
