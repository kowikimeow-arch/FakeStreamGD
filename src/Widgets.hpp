#pragma once
#include "Stream.hpp"

namespace fake {

#define FAKE_CREATE(Class)                       \
    static Class* create() {                     \
        auto r = new Class();                    \
        if (r && r->init()) {                    \
            r->autorelease();                    \
            return r;                            \
        }                                        \
        delete r;                                \
        return nullptr;                          \
    }

// ============================================================================
class Element : public CCNodeRGBA {
public:
    std::string id;
    GLubyte lastOp = 255;

    virtual char const* enabledKey() = 0;
    virtual void refresh() {}
    virtual void tick(float) {}
    bool enabled() { return SB(enabledKey()); }

protected:
    bool initBase(std::string const& i, CCSize size) {
        if (!CCNodeRGBA::init()) return false;
        id = i;
        setCascadeOpacityEnabled(true);
        ignoreAnchorPointForPosition(false);
        setAnchorPoint({0.5f, 0.5f});
        setContentSize(size);
        return true;
    }
};

inline CCLayerColor* rect(CCNode* parent, float x, float y, float w, float h, ccColor4B c) {
    auto l = CCLayerColor::create(c, w, h);
    l->setPosition(x, y);
    parent->addChild(l);
    return l;
}

inline CCNodeRGBA* container(CCNode* parent, CCSize size) {
    auto n = CCNodeRGBA::create();
    n->setCascadeOpacityEnabled(true);
    n->setContentSize(size);
    if (parent) parent->addChild(n);
    return n;
}

// ============================================================================
class ChatWidget : public Element {
    static constexpr float W = 210.f;
    int maxMsgs = 0;
    float fs = 0.f;
    int bgOp = -1;
    float lineH = 14.f;
    CCLayerColor* bg = nullptr;
    CCNodeRGBA* root = nullptr;
    std::deque<CCNodeRGBA*> lines;

    float height() const { return lineH * maxMsgs + 8.f; }

public:
    FAKE_CREATE(ChatWidget)
    char const* enabledKey() override { return "enable_chat"; }

    bool init() override {
        if (!initBase("chat", {W, 130.f})) return false;
        rebuild();
        return true;
    }

    void rebuild() {
        maxMsgs = SI("chat_max_msgs");
        if (SB("performance_mode")) maxMsgs = std::min(maxMsgs, 6);
        fs = SF("chat_font_scale");
        lineH = 14.f * fs;
        lines.clear();
        this->removeAllChildren();
        setContentSize({W, height()});
        bgOp = SI("chat_bg_opacity");
        bg = CCLayerColor::create({0, 0, 0, 255}, W, height());
        bg->setOpacity((GLubyte)(bgOp * 2.55f));
        addChild(bg);
        root = container(this, {W, height()});
    }

    void refresh() override {
        int m = SI("chat_max_msgs");
        if (SB("performance_mode")) m = std::min(m, 6);
        if (m != maxMsgs || SF("chat_font_scale") != fs) rebuild();
        int op = SI("chat_bg_opacity");
        if (op != bgOp) {
            bgOp = op;
            bg->setOpacity((GLubyte)(op * 2.55f));
        }
    }

    void push(Msg const& m) {
        if (!root) return;
        auto line = container(root, {W, lineH});
        float sc = 0.42f * fs, x = 4.f;

        if (m.mention) {
            auto hl = CCLayerColor::create({145, 70, 255, 70}, W - 4.f, lineH);
            hl->setPosition(2.f, 0.f);
            line->addChild(hl);
        }
        if (SB("chat_badges") && m.badge) {
            float bs = 7.f * fs;
            struct B { int bit; ccColor4B c; };
            for (auto b : {B{1, {0, 173, 3, 255}}, B{2, {145, 70, 255, 255}}, B{4, {224, 5, 185, 255}}}) {
                if (!(m.badge & b.bit)) continue;
                rect(line, x, (lineH - bs) / 2.f, bs, bs, b.c);
                x += bs + 2.f;
            }
        }
        auto nick = mkLabel(m.nick + ":", "chatFont.fnt", sc, m.col);
        nick->setAnchorPoint({0.f, 0.5f});
        nick->setPosition(x, lineH / 2.f);
        line->addChild(nick);
        x += nick->getContentSize().width * sc + 3.f;

        auto text = CCLabelBMFont::create("", "chatFont.fnt");
        fitLabel(text, m.text, sc, W - x - 4.f);
        text->setAnchorPoint({0.f, 0.5f});
        text->setPosition(x, lineH / 2.f);
        line->addChild(text);

        line->setPosition(0.f, 4.f - lineH * 0.5f);
        lines.push_back(line);
        while ((int)lines.size() > maxMsgs) {
            lines.front()->removeFromParent();
            lines.pop_front();
        }
        bool smooth = !SB("performance_mode");
        int n = (int)lines.size();
        for (int i = 0; i < n; i++) {
            float ty = 4.f + (n - 1 - i) * lineH;
            lines[i]->stopAllActions();
            if (smooth) lines[i]->runAction(CCMoveTo::create(0.07f, {0.f, ty}));
            else lines[i]->setPosition(0.f, ty);
        }
    }
};

// ============================================================================
class ChannelWidget : public Element {
    std::string lastName;
    int lastSubs = -2;
    bool lastShow = false;
    std::string lastLang;

public:
    FAKE_CREATE(ChannelWidget)
    char const* enabledKey() override { return "enable_channel"; }

    bool init() override {
        if (!initBase("channel", {150.f, 34.f})) return false;
        rebuild();
        return true;
    }

    void refresh() override {
        auto n = SS("channel_name");
        bool show = SB("show_subs");
        int subs = SI("subs_count");
        auto lang = SS("language");
        if (n != lastName || show != lastShow || subs != lastSubs || lang != lastLang) rebuild();
    }

    void rebuild() {
        lastName = SS("channel_name");
        lastShow = SB("show_subs");
        lastSubs = SI("subs_count");
        lastLang = SS("language");
        removeAllChildren();

        std::string name = lastName.empty() ? "channel" : lastName;
        auto nameL = mkLabel(name, "chatFont.fnt", 0.7f);
        float nw = nameL->getContentSize().width * 0.7f;
        std::string caption = lastLang == "English" ? "followers" : "подписчиков";
        auto subL = mkLabel(compactNumber(lastSubs) + " " + caption, "chatFont.fnt", 0.4f, {200, 200, 200});
        float sw = lastShow ? subL->getContentSize().width * 0.4f : 0.f;
        float w = std::max({90.f, nw + 18.f, sw + 18.f});
        float h = lastShow ? 34.f : 24.f;
        setContentSize({w, h});

        auto bg = CCLayerColor::create({0, 0, 0, 150}, w, h);
        addChild(bg);
        rect(this, 0, 0, 3, h, {145, 70, 255, 255});
        nameL->setAnchorPoint({0.f, 0.5f});
        nameL->setPosition(9.f, lastShow ? h - 11.f : h / 2.f);
        addChild(nameL);
        if (lastShow) {
            subL->setAnchorPoint({0.f, 0.5f});
            subL->setPosition(9.f, 9.f);
            addChild(subL);
        }
    }
};

// ============================================================================
class ViewerWidget : public Element {
    CCLabelBMFont* num = nullptr;
    CCLabelBMFont* cap = nullptr;
    int lastV = -1;
    std::string lastLang;

public:
    FAKE_CREATE(ViewerWidget)
    char const* enabledKey() override { return "enable_viewers"; }

    bool init() override {
        if (!initBase("viewers", {96.f, 22.f})) return false;
        auto bg = CCLayerColor::create({0, 0, 0, 140}, 96.f, 22.f);
        addChild(bg);
        num = mkLabel("0", "bigFont.fnt", 0.4f);
        num->setAnchorPoint({0.f, 0.5f});
        num->setPosition(7.f, 11.f);
        addChild(num);
        cap = mkLabel("", "chatFont.fnt", 0.4f, {200, 200, 200});
        cap->setAnchorPoint({0.f, 0.5f});
        addChild(cap);
        return true;
    }

    void tick(float) override {
        int v = Stream::get()->viewers;
        auto lang = SS("language");
        if (v == lastV && lang == lastLang) return;
        lastV = v;
        lastLang = lang;
        num->setString(spacedNumber(v).c_str());
        cap->setString(lang == "English" ? "viewers" : "зрителей");
        float nw = num->getContentSize().width * 0.4f;
        cap->setPosition(7.f + nw + 4.f, 10.f);
        float w = 7.f + nw + 4.f + cap->getContentSize().width * 0.4f + 7.f;
        setContentSize({w, 22.f});
        if (auto bg = getChildByType<CCLayerColor>(0)) bg->setContentSize({w, 22.f});
    }
};

// ============================================================================
class WebcamWidget : public Element {
    static constexpr float S = 84.f;
    float T = 3.f, kick = 0.f, t = 0.f, lastDark = -1.f, lastFrame = -1.f;
    int dir = 1, lastClicks = 0;
    bool lastRoom = true;
    ccColor3B lastCol{0, 0, 0};
    CCNodeRGBA* holder = nullptr;

public:
    FAKE_CREATE(WebcamWidget)
    char const* enabledKey() override { return "enable_webcam"; }

    bool init() override {
        if (!initBase("webcam", {S + 6.f, S + 6.f})) return false;
        lastClicks = Stream::get()->clicks;
        rebuild();
        return true;
    }

    void refresh() override {
        auto col = Mod::get()->getSettingValue<ccColor3B>("cam_frame_color");
        bool sameCol = col.r == lastCol.r && col.g == lastCol.g && col.b == lastCol.b;
        if (SF("cam_frame") != lastFrame || SF("cam_dark") != lastDark || SB("cam_room") != lastRoom || !sameCol)
            rebuild();
    }

    void rebuild() {
        T = lastFrame = SF("cam_frame");
        lastDark = SF("cam_dark");
        lastRoom = SB("cam_room");
        lastCol = Mod::get()->getSettingValue<ccColor3B>("cam_frame_color");
        float br = lastDark;
        removeAllChildren();
        setContentSize({S + 2 * T, S + 2 * T});

        rect(this, 0, 0, S + 2 * T, S + 2 * T, {lastCol.r, lastCol.g, lastCol.b, 255});
        auto inner = container(this, {S, S});
        inner->setPosition(T, T);

        auto C = [&](int r, int g, int b) { return ccColor4B{(GLubyte)(r * br), (GLubyte)(g * br), (GLubyte)(b * br), 255}; };

        if (lastRoom) {
            rect(inner, 0, 0, S, S, C(46, 40, 58));                      // wall
            rect(inner, 0, 0, S, S * 0.28f, C(30, 26, 34));              // floor
            rect(inner, S * 0.68f, S * 0.52f, S * 0.24f, S * 0.17f, C(70, 110, 150));  // monitor glow
            rect(inner, S * 0.08f, S * 0.58f, S * 0.18f, S * 0.22f, C(38, 34, 48));    // window/poster
            rect(inner, S * 0.35f, S * 0.30f, S * 0.30f, S * 0.40f, C(70, 34, 44));    // chair back
        } else {
            rect(inner, 0, 0, S, S, C(24, 24, 28));
        }

        holder = container(inner, {1, 1});
        holder->setPosition(S / 2.f, S * 0.40f);
        auto gm = GameManager::get();
        auto cube = SimplePlayer::create(gm->getPlayerFrame());
        cube->setColor(gm->colorForIdx(gm->getPlayerColor()));
        cube->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
        if (gm->getPlayerGlow()) cube->setGlowOutline(gm->colorForIdx(gm->getPlayerGlowColor()));
        cube->setScale(S * 0.30f / 30.f);
        holder->addChild(cube);

        if (lastRoom) {
            rect(inner, S * 0.30f, S * 0.24f, S * 0.40f, S * 0.07f, C(80, 40, 50));   // seat
            rect(inner, 0, 0, S, S * 0.23f, C(84, 60, 42));                              // desk
            rect(inner, 0, S * 0.23f - 2.f, S, 3.f, C(112, 84, 58));                     // desk edge
        }
    }

    void tick(float dt) override {
        auto st = Stream::get();
        float amp = SF("cam_sway");
        if (st->clicks != lastClicks) {
            lastClicks = st->clicks;
            kick += 0.6f * amp * dir;
            dir = -dir;
            kick = std::clamp(kick, -2.f, 2.f);
        }
        if (st->shock > 0.f) {
            kick += st->shock * 2.0f * amp * dir;
            dir = -dir;
            st->shock = 0.f;
            kick = std::clamp(kick, -4.f, 4.f);
        }
        kick *= std::exp(-dt * 12.f);

        float jx = 0.f, jr = 0.f;
        if (SB("cam_shake") && st->nearEnd()) {
            jx = rndf(-1.1f, 1.1f);
            jr = rndf(-2.2f, 2.2f);
        }
        if (holder) {
            holder->setRotation(kick + jr);
            holder->setPosition(S / 2.f + jx + kick * 0.3f, S * 0.40f + std::fabs(kick) * 0.5f);
        }
    }
};

// ============================================================================
class PulseWidget : public Element {
    CCDrawNode* heart = nullptr;
    CCLabelBMFont* num = nullptr;
    int lastBpm = -1;
    float phase = 0.f;
    GLubyte curOp = 255;

public:
    FAKE_CREATE(PulseWidget)
    char const* enabledKey() override { return "enable_pulse"; }

    bool init() override {
        if (!initBase("pulse", {88.f, 28.f})) return false;
        addChild(CCLayerColor::create({0, 0, 0, 140}, 88.f, 28.f));
        heart = CCDrawNode::create();
        heart->setPosition(17.f, 14.f);
        addChild(heart);
        num = mkLabel("72", "bigFont.fnt", 0.5f);
        num->setAnchorPoint({0.f, 0.5f});
        num->setPosition(32.f, 14.f);
        addChild(num);
        auto unit = mkLabel("BPM", "chatFont.fnt", 0.35f, {210, 210, 210});
        unit->setAnchorPoint({0.f, 0.5f});
        unit->setPosition(62.f, 11.f);
        addChild(unit);
        drawHeart();
        return true;
    }

    void setOpacity(GLubyte o) override {
        CCNodeRGBA::setOpacity(o);
        curOp = o;
        drawHeart();
    }

    void drawHeart() {
        if (!heart) return;
        heart->clear();
        float a = curOp / 255.f;
        ccColor4F c{0.95f, 0.15f, 0.2f, a};
        float u = 7.f;
        heart->drawDot({-u * 0.5f, u * 0.3f}, u * 0.58f, c);
        heart->drawDot({u * 0.5f, u * 0.3f}, u * 0.58f, c);
        CCPoint tri[3] = {{-u * 1.02f, u * 0.1f}, {u * 1.02f, u * 0.1f}, {0.f, -u * 1.0f}};
        heart->drawPolygon(tri, 3, c, 0.f, ccColor4F{0, 0, 0, 0});
    }

    void tick(float dt) override {
        auto st = Stream::get();
        phase += dt * st->bpm / 60.f;
        float k = std::fmod(phase, 1.f);
        float beat = k < 0.2f ? std::sin(k / 0.2f * 3.14159f) : 0.f;
        if (heart) heart->setScale(1.f + 0.25f * beat);
        int b = (int)std::round(st->bpm);
        if (b != lastBpm) {
            lastBpm = b;
            num->setString(std::to_string(b).c_str());
        }
    }
};

// ============================================================================
class DonationWidget : public Element {
    CCNodeRGBA* panel = nullptr;
    bool showing = false, preview = false;

public:
    FAKE_CREATE(DonationWidget)
    char const* enabledKey() override { return "enable_donations"; }

    bool init() override { return initBase("donation", {240.f, 80.f}); }

    bool isShowing() const { return showing; }

    void setPreview(bool on) {
        preview = on;
        if (on) {
            clearPanel();
            build({"Viewer123", "$5", "This is how a donation looks like"});
            panel->setOpacity(255);
            showing = true;
        } else {
            clearPanel();
            showing = false;
        }
    }

    void show(Donation const& d) {
        if (showing) return;
        showing = true;
        build(d);
        panel->setOpacity(0);
        panel->setPosition(120.f + rndf(-55.f, 55.f), 40.f + rndf(-28.f, 28.f));
        panel->runAction(CCSequence::create(
            CCFadeTo::create(0.3f, 255),
            CCDelayTime::create(SF("donate_duration")),
            CCFadeTo::create(0.4f, 0),
            CCCallFunc::create(this, callfunc_selector(DonationWidget::onDone)),
            nullptr));
    }

    void onDone() {
        clearPanel();
        showing = false;
    }

private:
    void clearPanel() {
        if (panel) {
            panel->stopAllActions();
            panel->removeFromParent();
            panel = nullptr;
        }
    }

    void build(Donation const& d) {
        constexpr float W = 220.f, pad = 8.f, ts = 0.42f;
        auto text = CCLabelBMFont::create(d.text.c_str(), "chatFont.fnt");
        text->setScale(ts);
        text->setWidth((W - pad * 2) / ts);
        text->setAnchorPoint({0.f, 1.f});
        float th = text->getContentSize().height * ts;
        float H = 26.f + th + pad;

        panel = container(this, {W, H});
        panel->ignoreAnchorPointForPosition(false);
        panel->setAnchorPoint({0.5f, 0.5f});
        panel->setPosition(120.f, 40.f);
        panel->addChild(CCLayerColor::create({0, 0, 0, 185}, W, H));
        rect(panel, 0, H - 3.f, W, 3.f, {145, 70, 255, 255});

        auto name = mkLabel(d.name, "chatFont.fnt", 0.55f);
        name->setAnchorPoint({0.f, 0.5f});
        name->setPosition(pad, H - 14.f);
        panel->addChild(name);
        auto amt = mkLabel(d.amount, "chatFont.fnt", 0.55f, {255, 215, 0});
        amt->setAnchorPoint({0.f, 0.5f});
        amt->setPosition(pad + name->getContentSize().width * 0.55f + 6.f, H - 14.f);
        panel->addChild(amt);
        text->setPosition(pad, H - 24.f);
        panel->addChild(text);
    }
};

}  // namespace fake
