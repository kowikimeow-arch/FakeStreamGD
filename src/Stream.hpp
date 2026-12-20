#pragma once
#include "Core.hpp"
#include <optional>
#include <deque>

namespace fake {

struct Msg {
    std::string nick, text;
    ccColor3B col{255, 255, 255};
    int badge = 0;  // bit 1 mod, bit 2 sub, bit 4 vip
    bool mention = false;
};

struct Donation {
    std::string name, amount, text;
};

struct Snap {
    int mode = 0;  // 0 cube 1 ship 2 ball 3 ufo 4 wave 5 robot 6 spider 7 swing
    bool mini = false, flip = false, dual = false;
    float speed = 1.f;
};

class Stream {
public:
    static Stream* get() {
        static Stream s;
        return &s;
    }

    // outputs (set by overlay)
    std::function<void(Msg const&)> onMsg;
    std::function<void(Donation const&)> onDonate;

    // readouts for widgets
    bool inLevel = false;
    int percent = 0;
    float bpm = 72.f;
    int viewers = 5000;
    int clicks = 0;
    float shock = 0.f;

    bool nearEnd() const { return inLevel && percent >= 95; }

    // ------------------------------------------------------------ game events
    void onLevelEnter(GJGameLevel* l) {
        ensureInit();
        inLevel = true;
        percent = 0;
        attempts = 0;
        streak = 0;
        lastDeathPct = -10;
        sameCount = 0;
        snapValid = false;
        platformer = l->isPlatformer();
        best = platformer ? 0 : l->m_normalPercent.value();
        totalAttempts = l->m_attempts.value();
        computeTier(l);
        ctx.lvl = l->m_levelName;
        ctx.by = l->m_creatorName;
        ctx.total = totalAttempts;
        lvlKey = SB("level_db") ? Phrases::get().findLevel(l->m_levelName) : std::string();
        lastClicks = clicks;
        lastClickT = clock;
        syncCtx();
        say("level_start", cnt(rnd(6, 11)), 0.1f, 0.5f);
        say(diffEv(), cnt(rnd(3, 6)), 0.15f, 0.6f, 1.0f);
        if (!lvlKey.empty()) say("lvl:" + lvlKey, cnt(rnd(6, 10)), 0.1f, 0.6f, 1.2f);
        else if (SB("level_db") && !ctx.lvl.empty() && chance(0.6f)) say("lvl_unknown", cnt(rnd(2, 4)), 0.15f, 0.8f, 1.5f);
        if (SB("milestones")) {
            if (totalAttempts == 0) say("lvl_new", cnt(rnd(2, 4)), 0.2f, 0.8f, 2.5f);
            else if (totalAttempts >= 300) say("lvl_veteran", cnt(rnd(2, 4)), 0.2f, 0.8f, 2.5f);
        }
        tryDonate("level_start", 0.12f);
        heat = 0.3f;
        bpmKick = 8.f;
    }

    void onRespawn() {
        percent = 0;
        snapValid = false;
        if (attempts > 0) say("respawn", cnt(rnd(1, 3)), 0.1f, 0.6f);
    }

    void onDeath(int pct) {
        if (clock - lastDeathT < 0.4) return;
        lastDeathT = clock;
        attempts++;
        streak++;
        shock += 1.f;
        bpmKick += 10.f + pct * 0.35f + 16.f * (tier / 6.f);
        percent = pct;
        sessionDeaths++;
        ctx.deaths = sessionDeaths;
        syncCtx();

        std::string ev;
        if (platformer) ev = "death_low";
        else if (pct < 10) ev = "death_early";
        else if (pct < 50) ev = "death_low";
        else if (pct < 70) ev = "death_50";
        else if (pct < 90) ev = "death_70";
        else ev = "death_90";

        bool spam = chance(SI("chat_spam_chance") / 100.f);
        if (ev == "death_90") {
            if (spam) { spamBurst(ev, cnt(rnd(14, 24))); say(ev, cnt(rnd(4, 8)), 0.05f, 0.25f, 0.2f); chain(ev); }
            else say(ev, cnt(rnd(8, 14)), 0.05f, 0.3f);
            heat += 0.8f;
            tryDonate(ev, 0.20f);
        } else if (ev == "death_70") {
            say(ev, cnt(rnd(4, 8)), 0.08f, 0.4f);
            if (spam && chance(0.3f)) chain(ev);
            heat += 0.4f;
            tryDonate(ev, 0.08f);
        } else if (ev == "death_50") {
            say(ev, cnt(rnd(3, 6)), 0.1f, 0.5f);
            heat += 0.25f;
        } else if (ev == "death_early") {
            say(ev, cnt(rnd(1, 3)), 0.1f, 0.6f);
            tryDonate(ev, 0.03f);
        } else {
            say(ev, cnt(rnd(2, 4)), 0.1f, 0.6f);
        }

        bool newBest = !platformer && pct > best && pct >= 5;
        if (newBest) {
            best = pct;
            ctx.best = best;
            say("new_best", cnt(rnd(6, 12)), 0.08f, 0.4f, 0.5f);
            if (SB("milestones") && streak >= 15) say("comeback", cnt(rnd(5, 9)), 0.08f, 0.4f, 1.2f);
            tryDonate("new_best", 0.30f);
            vBoost(0.08f);
            heat += 0.3f;
            streak = 0;
        } else if (!platformer && best > 0 && best - pct <= 3 && pct >= 30) {
            say("near_best", cnt(rnd(4, 8)), 0.1f, 0.5f, 0.4f);
            tryDonate("near_best", 0.08f);
        }

        if (!platformer && lastDeathPct >= 0 && std::abs(pct - lastDeathPct) <= 1) {
            sameCount++;
            if (sameCount >= 1) {
                say("death_same", cnt(rnd(4, 8)), 0.1f, 0.5f, 0.6f);
                tryDonate("death_same", 0.10f);
            }
        } else {
            sameCount = 0;
        }
        lastDeathPct = pct;

        if (streak >= 10 && streak % 10 == 0) {
            say("long_fail", cnt(rnd(6, 12)), 0.1f, 0.5f, 0.8f);
            tryDonate("long_fail", 0.30f);
        }
        if (pct >= 95) vBoost(0.03f);

        if (!lvlKey.empty() && pct >= 50 && chance(0.3f)) say("lvl:" + lvlKey, cnt(rnd(2, 4)), 0.2f, 0.8f, 1.8f);
        if (SB("milestones")) {
            static const int ms[] = {10, 25, 50, 100, 200, 300, 500, 1000, 2000};
            for (int m : ms)
                if (sessionDeaths == m) { say("milestone_deaths", cnt(rnd(4, 8)), 0.1f, 0.5f, 1.5f); break; }
        }
    }

    void onComplete() {
        syncCtx();
        ctx.percent = 100;
        if (chance(SI("chat_spam_chance") / 100.f)) spamBurst("win", cnt(rnd(18, 28)));
        say("win", cnt(rnd(8, 14)), 0.05f, 0.3f);
        chain("win");
        if (attempts == 0) say("win_first", cnt(rnd(6, 10)), 0.06f, 0.3f, 0.6f);
        if (attempts + totalAttempts >= 100 || attempts >= 50) say("win_many", cnt(rnd(8, 14)), 0.06f, 0.3f, 0.8f);
        if (!lvlKey.empty()) say("lvl:" + lvlKey, cnt(rnd(4, 7)), 0.1f, 0.6f, 2.f);
        tryDonate(attempts >= 50 ? "win_many" : "win", 0.85f);
        if (chance(0.40f)) raid();
        bpmKick += 25.f;
        heat += 1.f;
        vBoost(0.2f);
        best = 100;
    }

    void onPractice(bool on) {
        practice = on;
        say(on ? "practice_on" : "practice_off", cnt(rnd(2, 5)), 0.1f, 0.5f);
        if (on) tryDonate("practice", 0.05f);
    }

    void onCheckpoint() {
        if (!lastCheck(1.5) || !chance(0.6f)) return;
        say("checkpoint", rnd(1, 3), 0.1f, 0.4f);
    }

    void onPause() {
        say("pause", cnt(rnd(2, 5)), 0.1f, 0.5f);
        tryDonate("pause", 0.06f);
    }

    void onExit(int pct) {
        inLevel = false;
        if (pct >= 70) {
            say("exit_late", cnt(rnd(6, 12)), 0.06f, 0.3f);
            vTargetPenalty = 0.1f;
        } else {
            say("exit", cnt(rnd(2, 5)), 0.1f, 0.5f);
        }
        percent = 0;
    }

    void onFrame(int pct, Snap const& s) {
        percent = pct;
        syncCtx();
        if (!snapValid) {
            prev = s;
            snapValid = true;
            return;
        }
        // portal reactions: 20% chance each, and never two portal reactions at once
        bool portal = false;
        if (s.mode != prev.mode) portal |= cdSay(std::string("mode_") + modeNames[s.mode], rnd(2, 4));
        if (s.mini != prev.mini) portal |= cdSay(s.mini ? "size_mini" : "size_big", rnd(1, 3));
        if (s.dual != prev.dual) portal |= cdSay(s.dual ? "dual_on" : "dual_off", rnd(2, 4));
        if (s.speed > prev.speed + 0.01f) portal |= cdSay("speed_up", rnd(2, 4));
        else if (s.speed < prev.speed - 0.01f) portal |= cdSay("speed_down", rnd(1, 3));
        (void)portal;
        prev = s;
    }

    // ------------------------------------------------------------ chat primitives
    void say(std::string const& ev, int count, float a, float b, float delay = 0.f) {
        float t = delay;
        for (int i = 0; i < count; i++) {
            queue(makeMsg(ev, pickLang()), t);
            t += rndf(a, b);
        }
    }

    // many nicks, same phrase
    void spamBurst(std::string const& ev, int count) {
        auto lang = pickLang();
        auto base = makeMsg(ev, lang, false);
        float t = 0.f;
        for (int i = 0; i < count; i++) {
            Msg m = makeMsg(ev, lang, false);
            m.text = chance(0.75f) ? base.text : makeMsg(ev, lang, false).text;
            queue(m, t);
            t += rndf(0.02f, 0.12f);
        }
    }

    // one writes, others echo
    void chain(std::string const& ev) {
        auto lang = pickLang();
        auto first = makeMsg(ev, lang, false);
        queue(first, 0.f);
        int echoes = rnd(2, 5);
        float t = 0.25f;
        for (int i = 0; i < echoes; i++) {
            Msg e = makeMsg(ev, lang, false);
            e.text = chance(0.7f) ? first.text : (chance(0.5f) ? "+" : "^");
            queue(e, t);
            t += rndf(0.1f, 0.4f);
        }
    }

    // ------------------------------------------------------------ main loop
    void update(float dt) {
        ensureInit();
        clock += dt;

        for (size_t i = 0; i < pending.size();) {
            pending[i].t -= dt;
            if (pending[i].t <= 0.f) {
                Msg m = std::move(pending[i].m);
                pending.erase(pending.begin() + i);
                if (onMsg) onMsg(m);
            } else {
                i++;
            }
        }

        ambientT -= dt;
        if (ambientT <= 0.f) {
            ambient();
            ambientT = nextAmbient();
        }

        heat = std::max(0.f, heat - dt * 0.25f);
        sinceDonate += dt;

        if (SB("milestones")) {
            static const int tm[] = {15, 30, 60, 90, 120, 180, 240, 360};
            static const int cm[] = {500, 1000, 2500, 5000, 10000, 25000, 50000, 100000};
            int mins = (int)(clock / 60.0);
            if (timeMs < std::size(tm) && mins >= tm[timeMs]) {
                ctx.mins = tm[timeMs++];
                say("milestone_time", cnt(rnd(4, 8)), 0.1f, 0.6f);
                tryDonate("random", 0.3f);
            }
            if (clickMs < std::size(cm) && clicks >= cm[clickMs]) {
                ctx.clicks = cm[clickMs++];
                say("milestone_clicks", cnt(rnd(3, 6)), 0.1f, 0.6f);
            }
        }
        if (inLevel && SB("afk_comments")) {
            if (clicks != lastClicks) { lastClicks = clicks; lastClickT = clock; }
            else if (clock - lastClickT > 25.0 && clock - lastAfkT > 60.0) {
                lastAfkT = clock;
                say("afk", cnt(rnd(3, 6)), 0.2f, 1.f);
            }
        }

        if (pendingDon && (pendingDon->first -= dt) <= 0.f) {
            auto d = pendingDon->second;
            pendingDon.reset();
            if (onDonate) onDonate(d);
            say("donate_react", cnt(rnd(3, 7)), 0.2f, 0.9f, 1.0f);
        }

        if (inLevel) {
            randDonateT -= dt;
            if (randDonateT <= 0.f) {
                randDonateT = rndf(200.f, 420.f);
                tryDonate("random", 0.6f);
            }
            raidT -= dt;
            if (raidT <= 0.f) {
                raidT = rndf(360.f, 900.f);
                if (percent >= 40 && chance(0.5f)) raid();
            }
        }

        updateStats(dt);
    }

private:
    struct Pending {
        float t;
        Msg m;
    };
    struct Regular {
        std::string nick;
    };
    static constexpr char const* modeNames[8] = {"cube", "ship", "ball", "ufo", "wave", "robot", "spider", "swing"};
    static constexpr char const* tierNames[7] = {"easy", "normal", "hard", "harder", "insane", "demon", "extreme"};

    std::vector<Pending> pending;
    std::optional<std::pair<float, Donation>> pendingDon;
    std::vector<std::string> regulars;
    std::unordered_map<std::string, double> lastSay;
    Ctx ctx;
    Snap prev;
    double clock = 0, lastDeathT = -10, lastCheckT = -10, lastPortalT = -10, lastClickT = 0, lastAfkT = 0;
    std::string lvlKey;
    std::deque<std::string> recent;
    int sessionDeaths = 0, lastClicks = 0;
    size_t timeMs = 0, clickMs = 0;
    float ambientT = 2.f, noiseT = 1.f, sinceDonate = 999.f, randDonateT = 300.f, raidT = 500.f;
    float heat = 0.f, bpmKick = 0.f, raidBoost = 0.f, vNow = 5000.f, vTargetPenalty = 0.f, bpmNoise = 0.f;
    int tier = 1, best = 0, attempts = 0, streak = 0, lastDeathPct = -10, sameCount = 0, totalAttempts = 0;
    bool platformer = false, snapValid = false, practice = false, inited = false;

    // ------------------------------------------------------------ helpers
    int cnt(int n) const { return SB("performance_mode") ? std::max(1, n / 2) : n; }

    void ensureInit() {
        if (inited) return;
        inited = true;
        Phrases::get().ensure();
        auto saved = Mod::get()->getSavedValue<std::string>("regulars", "");
        std::istringstream in(saved);
        std::string l;
        while (std::getline(in, l))
            if (!l.empty()) regulars.push_back(l);
        if (regulars.empty()) {
            std::string joined;
            for (int i = 0; i < 14; i++) {
                regulars.push_back(genNick());
                joined += regulars.back() + "\n";
            }
            Mod::get()->setSavedValue<std::string>("regulars", joined);
        }
        vNow = (float)SI("viewers_base");
    }

    void syncCtx() {
        ctx.percent = percent;
        ctx.attempts = attempts + 1;
        ctx.best = best;
        ctx.ch = SS("channel_name");
    }

    bool lastCheck(double gap) {
        if (clock - lastCheckT < gap) return false;
        lastCheckT = clock;
        return true;
    }

    bool cdSay(std::string const& ev, int count, double gap = 1.0, float prob = 0.2f) {
        if (clock - lastPortalT < 1.2) return false;
        auto it = lastSay.find(ev);
        if (it != lastSay.end() && clock - it->second < gap) return false;
        lastSay[ev] = clock;
        if (!chance(prob)) return false;
        lastPortalT = clock;
        say(ev, cnt(count), 0.1f, 0.5f);
        return true;
    }

    void computeTier(GJGameLevel* l) {
        int stars = l->m_stars.value();
        if (stars > 0) {
            if (stars <= 2) tier = 0;
            else if (stars == 3) tier = 1;
            else if (stars <= 5) tier = 2;
            else if (stars <= 7) tier = 3;
            else if (stars <= 9) tier = 4;
            else tier = (l->m_demonDifficulty == 6) ? 6 : 5;
        } else {
            switch ((int)l->m_difficulty) {
                case 2: tier = 1; break;
                case 3: tier = 2; break;
                case 4: tier = 3; break;
                case 5: tier = 4; break;
                case 6: tier = 5; break;
                default: tier = 0; break;
            }
        }
    }

    std::string diffEv() const { return std::string("diff_") + tierNames[tier]; }

    std::string pickLang() const {
        auto l = SS("language");
        if (l == "Russian") return "ru";
        if (l == "English") return "en";
        return chance(0.6f) ? "ru" : "en";
    }

    std::string allowed() const {
        auto m = SS("mood");
        std::string a;
        if (m == "Kind") a = "nh";
        else if (m == "Toxic") a = "nt";
        else if (m == "Funny") a = "nhf";
        else a = "nhtf";
        if (SB("swearuk")) a += 's';
        return a;
    }

    // ------------------------------------------------------------ nicks
    static std::string genNick() {
        static const std::vector<std::string> pre{"Dark", "Pro", "Mega", "Cool", "Sad", "Lil", "Big", "Mr", "Tiny", "Epic", "Ice", "Fire", "Neo", "Toxic", "Cyber", "Wave", "Cube", "Spike", "Chill", "Glitch", "Lazy", "Fast", "Nova", "Kek", "Ultra", "Salty"};
        static const std::vector<std::string> base{"Wolf", "Cat", "Gamer", "Dash", "Jumper", "Ninja", "Frog", "Bread", "Potato", "Pixel", "Demon", "Orbit", "Moth", "Duck", "Tank", "Ghost", "Cookie", "Rocket", "Sock", "Raven", "Bunny", "Shadow", "Waffle", "Goblin", "Panda", "Spider"};
        static const std::vector<std::string> names{"Vasya", "Sanya", "Kolyan", "Dimon", "Tema", "Lyokha", "Zhenya", "Borya", "Gena", "Nastya", "Katya", "Vova", "Max", "Artem", "Ilya", "Misha", "Kirill", "Danya", "Egor", "Lera"};
        static const std::vector<std::string> suf{"_gd", "228", "_pro", "777", "xD", "_off", "1337", "_play", "_tv", "_yt"};
        switch (rnd(0, 5)) {
            case 0: return pickOf(pre) + pickOf(base) + (chance(0.5f) ? std::to_string(rnd(1, 99)) : "");
            case 1: return pickOf(names) + pickOf(suf);
            case 2: return lowerAscii(pickOf(base)) + "_" + lowerAscii(pickOf(names));
            case 3: return "xX" + pickOf(base) + "Xx";
            case 4: return pickOf(names) + std::to_string(rnd(1, 2012));
            default: return lowerAscii(pickOf(pre)) + pickOf(base) + std::to_string(rnd(1, 999));
        }
    }

    static ccColor3B nickColor(std::string const& n) {
        static const ccColor3B pal[] = {{255, 0, 0}, {30, 144, 255}, {0, 255, 127}, {178, 34, 34}, {255, 127, 80}, {154, 205, 50}, {255, 69, 0}, {46, 139, 87}, {218, 165, 32}, {210, 105, 30}, {95, 158, 160}, {255, 105, 180}, {138, 43, 226}, {0, 200, 255}, {255, 215, 0}};
        return pal[std::hash<std::string>{}(n) % (sizeof(pal) / sizeof(pal[0]))];
    }

    static int regularBadge(std::string const& n) {
        switch ((std::hash<std::string>{}(n) >> 8) % 5) {
            case 0: return 1;
            case 1: return 2;
            case 2: return 4;
            default: return 0;
        }
    }

    Msg makeMsg(std::string ev, std::string const& lang, bool allowMention = true) {
        Msg m;
        ctx.ch = SS("channel_name");
        if (!regulars.empty() && chance(0.35f)) {
            m.nick = pickOf(regulars);
            m.badge = regularBadge(m.nick);
        } else {
            m.nick = genNick();
            m.badge = chance(0.12f) ? (chance(0.7f) ? 2 : (chance(0.5f) ? 1 : 4)) : 0;
        }
        m.col = nickColor(m.nick);
        if (allowMention && !SS("channel_name").empty() && chance(SI("chat_mention_chance") / 100.f * 0.5f)) {
            ev = "mention";
            m.mention = true;
        }
        auto& db = Phrases::get();
        std::string t;
        for (int g = 0; g < 8; g++) {  // avoid repeating recently shown messages
            auto ph = db.pick(ev, lang, allowed());
            t = ph ? db.fill(ph->t, ctx, lang) : "...";
            if (std::find(recent.begin(), recent.end(), t) == recent.end()) break;
        }
        recent.push_back(t);
        if (recent.size() > 80) recent.pop_front();
        if (chance(SI("chat_caps_chance") / 100.f)) t = upperUtf8(t);
        m.text = t;
        return m;
    }

    void queue(Msg m, float delay) {
        if (delay <= 0.001f) {
            if (onMsg) onMsg(m);
        } else if (pending.size() < 150) {
            pending.push_back({delay, std::move(m)});
        }
    }

    // ------------------------------------------------------------ ambient chat
    float intensity() const {
        float I = inLevel ? 0.22f + 0.45f * percent / 100.f + 0.03f * tier + heat : 0.1f + heat * 0.4f;
        return std::clamp(I, 0.08f, 1.f);
    }

    float nextAmbient() const {
        float I = intensity();
        float base = 6.f + (0.45f - 6.f) * I;
        return std::max(0.15f, base * rndf(0.6f, 1.4f) / std::max(0.1f, SF("chat_speed")));
    }

    void ambient() {
        if (!inLevel) {
            say("menu", 1, 0.f, 0.f);
            return;
        }
        float r = rndf(0.f, 1.f);
        std::string ev;
        if (percent >= 90) ev = "p_high";
        else if (r < 0.3f) ev = diffEv();
        else if (r < 0.55f) ev = percent < 30 ? "p_low" : (percent < 70 ? "p_mid" : "p_high");
        else ev = "idle_calm";
        if (!lvlKey.empty() && chance(0.18f)) ev = "lvl:" + lvlKey;
        int n = intensity() > 0.7f ? rnd(2, 3) : 1;
        say(ev, cnt(n), 0.05f, 0.3f);
    }

    // ------------------------------------------------------------ viewers / pulse
    void vBoost(float f) { raidBoost += f; }

    void raid() {
        if (!SB("raids")) return;
        ctx.raid = rnd(300, 3000);
        raidBoost += std::min(0.6f, ctx.raid / std::max(500.f, (float)SI("viewers_base")) * 0.25f + 0.1f);
        say("raid", cnt(rnd(6, 10)), 0.08f, 0.3f, 0.5f);
        tryDonate("random", 0.3f);
    }

    void updateStats(float dt) {
        float base = (float)SI("viewers_base");
        float progress = inLevel ? 0.85f + 0.5f * percent / 100.f : 0.75f;
        float penalty = 1.f - std::min(0.15f, streak * 0.005f) - vTargetPenalty;
        float fame = lvlKey.empty() ? 1.f : 1.2f;  // everybody wants to watch a famous level
        float target = base * (1.f + 0.45f * tier) * progress * (1.f + raidBoost) * penalty * fame;
        raidBoost *= std::exp(-dt * 0.04f);
        vTargetPenalty *= std::exp(-dt * 0.05f);
        noiseT -= dt;
        if (noiseT <= 0.f) {
            noiseT = 1.2f;
            vNow *= 1.f + rndf(-0.006f, 0.006f);
        }
        vNow += (target - vNow) * std::min(1.f, dt * 0.5f);
        viewers = std::max(1, (int)vNow);

        // heart rate: depends on difficulty, progress, fail streak, current gamemode / speed and the final stretch
        float diffF = tier / 6.f;
        float bt = 70.f + tier * 2.5f;
        if (inLevel) {
            float prog = percent / 100.f;
            bt += tier * 4.f;
            bt += std::pow(prog, 1.2f) * (30.f + 70.f * diffF);
            bt += std::min(streak, 40) * (0.35f + 0.4f * diffF);
            if (percent >= 85) bt += (percent - 85) * (0.7f + 1.3f * diffF);
            if (best > 20 && percent >= best - 6) bt += 6.f + 10.f * diffF;
            if (snapValid) {
                static const float modeT[8] = {0.f, 2.f, 3.f, 5.f, 8.f, 2.f, 4.f, 7.f};
                bt += modeT[prev.mode] * (0.6f + diffF);
                if (prev.dual) bt += 4.f + 6.f * diffF;
                if (prev.mini) bt += 2.f;
                bt += std::clamp((prev.speed - 0.9f) * 14.f, -3.f, 10.f);
            }
            if (practice) bt -= 10.f;
        }
        bt += bpmKick;
        bpmKick *= std::exp(-dt * 0.4f);
        bpmNoise = bpmNoise * 0.95f + rndf(-0.6f, 0.6f);
        bt += bpmNoise;
        bpm += (bt - bpm) * std::min(1.f, dt * (bt > bpm ? 3.2f : 1.6f));
        bpm = std::clamp(bpm, (float)SI("pulse_min"), (float)SI("pulse_max"));
    }

    // ------------------------------------------------------------ donations
    std::string amountStr() const {
        auto cur = SS("currency");
        if (cur == "Mixed") {
            int r = rnd(1, 100);
            cur = r <= 55 ? "RUB" : (r <= 85 ? "USD" : "EUR");
        }
        static const std::vector<int> rub{50, 100, 100, 150, 200, 250, 300, 500, 500, 777, 1000, 1500, 2000, 5000, 10000};
        static const std::vector<int> usd{1, 2, 3, 5, 5, 10, 10, 15, 20, 25, 50, 100};
        auto& v = cur == "RUB" ? rub : usd;
        float u = std::pow(rndf(0.f, 1.f), 1.7f);
        int val = v[std::min((int)(u * v.size()), (int)v.size() - 1)];
        if (cur == "RUB") return std::to_string(val) + " RUB";
        if (cur == "EUR") return std::to_string(val) + " EUR";
        return "$" + std::to_string(val);
    }

    void tryDonate(std::string const& ev, float p) {
        if (!SB("enable_donations") || pendingDon) return;
        if (sinceDonate < (float)SI("donate_cooldown")) return;
        if (!chance(p * SF("donate_rate"))) return;
        sinceDonate = 0.f;
        auto lang = pickLang();
        Donation d;
        if (chance(0.12f)) d.name = lang == "ru" ? "Аноним" : "Anonymous";
        else if (!regulars.empty() && chance(0.3f)) d.name = pickOf(regulars);
        else d.name = genNick();
        d.amount = amountStr();
        auto& db = Phrases::get();
        d.text = db.fill(db.pickDonation(ev, lang, allowed()), ctx, lang);
        if (chance(SI("chat_caps_chance") / 100.f * 0.5f)) d.text = upperUtf8(d.text);
        pendingDon = std::make_pair(rndf(0.6f, 2.2f), d);
    }
};

}  // namespace fake
