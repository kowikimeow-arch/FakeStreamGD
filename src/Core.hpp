#pragma once
#include <cctype>
#include <iterator>
#include <Geode/Geode.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <random>
#include <sstream>
#include <unordered_map>

using namespace geode::prelude;

namespace fake {

// ---------------------------------------------------------------- random
inline std::mt19937& rng() {
    static std::mt19937 r{std::random_device{}()};
    return r;
}
inline int rnd(int a, int b) {
    if (b < a) std::swap(a, b);
    return std::uniform_int_distribution<int>(a, b)(rng());
}
inline float rndf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng()); }
inline bool chance(float p) { return rndf(0.f, 1.f) < p; }
template <class T>
inline T const& pickOf(std::vector<T> const& v) {
    return v[rnd(0, (int)v.size() - 1)];
}

// ---------------------------------------------------------------- settings
inline int SI(char const* k) { return (int)Mod::get()->getSettingValue<int64_t>(k); }
inline float SF(char const* k) { return (float)Mod::get()->getSettingValue<double>(k); }
inline bool SB(char const* k) { return Mod::get()->getSettingValue<bool>(k); }
inline std::string SS(char const* k) { return Mod::get()->getSettingValue<std::string>(k); }

// ---------------------------------------------------------------- text utils
inline std::string upperUtf8(std::string const& s) {
    std::string o;
    o.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) {
            o.push_back((char)std::toupper(c));
            i++;
        } else if ((c == 0xD0 || c == 0xD1) && i + 1 < s.size()) {
            unsigned cp = ((c & 0x1Fu) << 6) | ((unsigned char)s[i + 1] & 0x3Fu);
            if (cp >= 0x430 && cp <= 0x44F) cp -= 0x20;
            else if (cp >= 0x450 && cp <= 0x45F) cp -= 0x50;
            o.push_back((char)(0xC0 | (cp >> 6)));
            o.push_back((char)(0x80 | (cp & 0x3F)));
            i += 2;
        } else {
            o.push_back(s[i]);
            i++;
        }
    }
    return o;
}

inline std::string lowerAscii(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

inline void popCodepoint(std::string& s) {
    while (!s.empty() && (((unsigned char)s.back()) & 0xC0) == 0x80) s.pop_back();
    if (!s.empty()) s.pop_back();
}

inline CCLabelBMFont* mkLabel(std::string const& s, char const* font, float scale, ccColor3B col = {255, 255, 255}) {
    auto l = CCLabelBMFont::create(s.c_str(), font);
    l->setScale(scale);
    l->setColor(col);
    return l;
}

// Sets text and cuts it so that it fits into maxW (in scaled units)
inline void fitLabel(CCLabelBMFont* l, std::string text, float scale, float maxW) {
    l->setScale(scale);
    l->setString(text.c_str());
    float w = l->getContentSize().width * scale;
    if (w > maxW && w > 1.f) {
        size_t keep = (size_t)(text.size() * (maxW / w));
        while (text.size() > keep && text.size() > 1) popCodepoint(text);
        l->setString(text.c_str());
        int guard = 0;
        while (l->getContentSize().width * scale > maxW && text.size() > 1 && guard++ < 40) {
            popCodepoint(text);
            l->setString(text.c_str());
        }
    }
}

inline std::string compactNumber(int n) {
    if (n >= 1000000) return fmt::format("{:.1f}M", n / 1000000.0);
    if (n >= 10000) return fmt::format("{:.1f}K", n / 1000.0);
    return std::to_string(n);
}

inline std::string spacedNumber(int n) {
    std::string s = std::to_string(n), o;
    int c = 0;
    for (int i = (int)s.size() - 1; i >= 0; i--) {
        o.push_back(s[i]);
        if (++c % 3 == 0 && i > 0) o.push_back(' ');
    }
    std::reverse(o.begin(), o.end());
    return o;
}

// ---------------------------------------------------------------- layout storage
struct LE {
    float x, y, s, o;
};

inline std::vector<std::string> const& elementIds() {
    static std::vector<std::string> v{"channel", "chat", "viewers", "webcam", "pulse", "donation"};
    return v;
}
inline std::vector<std::string> const& presetNames() {
    static std::vector<std::string> v{"Twitch", "YouTube", "TikTok", "My"};
    return v;
}

inline std::string platformPrefix() {
#ifdef GEODE_IS_DESKTOP
    return "pc/";
#else
    return "mob/";
#endif
}

inline LE presetEntry(std::string const& preset, std::string const& id) {
    static std::map<std::string, std::map<std::string, LE>> t = {
        {"Twitch",
         {{"channel", {0.145f, 0.955f, 1, 1}},
          {"chat", {0.17f, 0.715f, 1, 1}},
          {"viewers", {0.105f, 0.500f, 1, 1}},
          {"webcam", {0.915f, 0.800f, 1, 1}},
          {"pulse", {0.915f, 0.585f, 1, 1}},
          {"donation", {0.5f, 0.5f, 1, 1}}}},
        {"YouTube",
         {{"channel", {0.14f, 0.07f, 1, 1}},
          {"chat", {0.82f, 0.45f, 1, 1}},
          {"viewers", {0.11f, 0.15f, 1, 1}},
          {"webcam", {0.085f, 0.82f, 1, 1}},
          {"pulse", {0.085f, 0.60f, 1, 1}},
          {"donation", {0.5f, 0.55f, 1, 1}}}},
        {"TikTok",
         {{"channel", {0.14f, 0.95f, 1, 1}},
          {"chat", {0.19f, 0.30f, 1, 1}},
          {"viewers", {0.90f, 0.95f, 1, 1}},
          {"webcam", {0.915f, 0.78f, 1, 1}},
          {"pulse", {0.915f, 0.58f, 1, 1}},
          {"donation", {0.5f, 0.45f, 1, 1}}}},
    };
    return t[preset][id];
}

inline std::string layoutKey(std::string const& id, char const* field, std::string const& root = "") {
    return root + platformPrefix() + id + "/" + field;
}

inline LE getLE(std::string const& id, std::string const& root = "") {
    LE d = presetEntry("Twitch", id);
    auto m = Mod::get();
    return {
        (float)m->getSavedValue<double>(layoutKey(id, "x", root), d.x),
        (float)m->getSavedValue<double>(layoutKey(id, "y", root), d.y),
        (float)m->getSavedValue<double>(layoutKey(id, "s", root), d.s),
        (float)m->getSavedValue<double>(layoutKey(id, "o", root), d.o),
    };
}

inline void setLE(std::string const& id, LE e, std::string const& root = "") {
    auto m = Mod::get();
    m->setSavedValue<double>(layoutKey(id, "x", root), e.x);
    m->setSavedValue<double>(layoutKey(id, "y", root), e.y);
    m->setSavedValue<double>(layoutKey(id, "s", root), e.s);
    m->setSavedValue<double>(layoutKey(id, "o", root), e.o);
}

inline void applyPreset(std::string const& name) {
    for (auto& id : elementIds()) {
        if (name == "My") {
            setLE(id, getLE(id, "my/"));
        } else {
            setLE(id, presetEntry(name, id));
        }
    }
}

inline void saveMyPreset() {
    for (auto& id : elementIds()) setLE(id, getLE(id), "my/");
}

// ---------------------------------------------------------------- phrases
struct Phrase {
    std::string t;
    char c = 'n';  // n normal, h hype, t toxic, f funny, s swear
};

struct Ctx {
    int percent = 0, attempts = 0, best = 0, raid = 0, deaths = 0, mins = 0, clicks = 0, total = 0;
    std::string ch, lvl, by;
};

class Phrases {
public:
    static Phrases& get() {
        static Phrases p;
        return p;
    }

    void ensure() {
        if (loaded) return;
        loaded = true;
        auto res = utils::file::readString(Mod::get()->getResourcesDir() / "phrases.txt");
        if (res.isOk()) parse(res.unwrap());
        else log::error("FakeStream: cannot read phrases.txt");

        auto lv = utils::file::readString(Mod::get()->getResourcesDir() / "levels.txt");
        if (lv.isOk()) parse(lv.unwrap());
        else log::error("FakeStream: cannot read levels.txt");

        auto custom = Mod::get()->getSaveDir() / "custom_phrases.txt";
        auto r = utils::file::readString(custom);
        if (r.isOk()) parse(r.unwrap());
        else (void)utils::file::writeString(custom, customTemplate());
    }

    Phrase const* pick(std::string const& ev, std::string const& lang, std::string const& allowed) const {
        if (auto p = tryPick(chat, ev, lang, allowed)) return p;
        return tryPick(chat, "generic", lang, allowed);
    }

    static std::string normLevel(std::string const& s) {
        std::string o;
        for (unsigned char ch : s)
            if (std::isalnum(ch)) o += (char)std::tolower(ch);
        return o;
    }

    // level database lookup: exact alias first, then the longest alias contained in the name
    std::string findLevel(std::string const& name) const {
        auto n = normLevel(name);
        if (n.size() < 3) return "";
        auto it = aliases.find(n);
        if (it != aliases.end()) return it->second;
        std::string best;
        size_t bl = 0;
        for (auto& [a, k] : aliases)
            if (a.size() >= 7 && a.size() > bl && n.find(a) != std::string::npos) { best = k; bl = a.size(); }
        return best;
    }

    std::string pickDonation(std::string const& ev, std::string const& lang, std::string const& allowed) const {
        auto p = tryPick(don, ev, lang, allowed);
        if (!p) p = tryPick(don, "random", lang, allowed);
        return p ? p->t : "...";
    }

    std::string fill(std::string t, Ctx const& c, std::string const& lang) const {
        for (int g = 0; g < 10; g++) {
            auto a = t.find('{');
            if (a == std::string::npos) break;
            auto b = t.find('}', a);
            if (b == std::string::npos) break;
            auto key = t.substr(a + 1, b - a - 1);
            std::string rep;
            if (key == "p") rep = std::to_string(c.percent);
            else if (key == "att") rep = std::to_string(c.attempts);
            else if (key == "best") rep = std::to_string(c.best);
            else if (key == "raid") rep = std::to_string(c.raid);
            else if (key == "deaths") rep = std::to_string(c.deaths);
            else if (key == "mins") rep = std::to_string(c.mins);
            else if (key == "clicks") rep = std::to_string(c.clicks);
            else if (key == "total") rep = std::to_string(c.total);
            else if (key == "lvl") rep = c.lvl.empty() ? "this level" : c.lvl;
            else if (key == "by") rep = c.by.empty() ? "someone" : c.by;
            else if (key == "ch") rep = c.ch.empty() ? "stream" : c.ch;
            else if (key == "n") rep = std::to_string(rnd(2, 99));
            else if (auto l = findList(key, lang)) rep = pickOf(*l);
            t.replace(a, b - a + 1, rep);
        }
        return t;
    }

private:
    using Map = std::unordered_map<std::string, std::vector<Phrase>>;
    Map chat, don;
    std::unordered_map<std::string, std::vector<std::string>> lists;
    std::unordered_map<std::string, std::string> aliases;  // normalized level name -> key
    bool loaded = false;

    static std::string customTemplate() {
        return "# Fake Stream - your own phrases (restart the game after editing)\n"
               "# Format:\n"
               "#   [event lang]      e.g. [death_90 en]  (lang: ru or en)\n"
               "#   h|text            category: n normal, h hype, t toxic, f funny, s swear (default n)\n"
               "#   [don:event lang]  donation texts\n"
               "#   [list:name any]   word lists used as {name}\n"
               "# Placeholders: {p} percent, {att} attempts, {best} best %, {ch} channel, {n} number, {raid}, {lvl} level name, {by} creator, {deaths} {mins} {clicks} {total}\n"
               "# Known levels: [alias:key any] + one level name per line, then [lvl:key ru] / [lvl:key en] phrases\n"
               "# Events list: see phrases.txt inside the mod\n"
               "\n"
               "[generic en]\n"
               "h|this line is from custom_phrases.txt\n";
    }

    static Phrase const* tryPick(Map const& m, std::string const& ev, std::string const& lang, std::string const& allowed) {
        auto it = m.find(ev + "|" + lang);
        if (it == m.end() || it->second.empty()) return nullptr;
        auto& v = it->second;
        for (int i = 0; i < 14; i++) {
            auto& p = v[rnd(0, (int)v.size() - 1)];
            if (allowed.find(p.c) != std::string::npos) return &p;
        }
        for (auto& p : v)
            if (allowed.find(p.c) != std::string::npos) return &p;
        return nullptr;
    }

    std::vector<std::string> const* findList(std::string const& key, std::string const& lang) const {
        auto it = lists.find(key + "|" + lang);
        if (it != lists.end() && !it->second.empty()) return &it->second;
        it = lists.find(key + "|any");
        if (it != lists.end() && !it->second.empty()) return &it->second;
        return nullptr;
    }

    void parse(std::string const& txt) {
        std::istringstream in(txt);
        std::string line, key;
        int kind = 0;  // 1 chat, 2 don, 3 list, 4 level alias
        std::string aliasKey;
        while (std::getline(in, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            if (line[0] == '[') {
                auto e = line.find(']');
                if (e == std::string::npos) continue;
                std::string head = line.substr(1, e - 1), name = head, lang = "any";
                auto sp = head.find(' ');
                if (sp != std::string::npos) {
                    name = head.substr(0, sp);
                    lang = head.substr(sp + 1);
                }
                if (name.rfind("list:", 0) == 0) { kind = 3; name = name.substr(5); }
                else if (name.rfind("don:", 0) == 0) { kind = 2; name = name.substr(4); }
                else if (name.rfind("alias:", 0) == 0) { kind = 4; aliasKey = name.substr(6); name = "alias"; lang = "any"; }
                else kind = 1;
                key = name + "|" + lang;
                continue;
            }
            if (key.empty()) continue;
            if (kind == 4) { aliases[normLevel(line)] = aliasKey; continue; }
            Phrase p;
            p.t = line;
            if (line.size() > 2 && line[1] == '|' && std::strchr("nhtfs", line[0])) {
                p.c = line[0];
                p.t = line.substr(2);
            }
            if (kind == 1) chat[key].push_back(std::move(p));
            else if (kind == 2) don[key].push_back(std::move(p));
            else if (kind == 3) lists[key].push_back(p.t);
        }
    }
};

}  // namespace fake
