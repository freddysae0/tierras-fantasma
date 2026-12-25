#include "game/systems/s08_creatures/boss_script.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>
#include <utility>

namespace tf::s08 {

using nlohmann::json;
using namespace script;

namespace {

constexpr float kMaxSize = 128.0f;           // tiles
constexpr std::uint32_t kMaxMs = 3'600'000;  // one hour
constexpr std::size_t kMaxText = 255;        // what the chat takes

template <class E>
struct Named {
    const char* name;
    E value;
};

constexpr Named<ActionType> kActions[] = {
    {"cast", ActionType::cast}, {"summon", ActionType::summon}, {"say", ActionType::say},
    {"zone", ActionType::zone}, {"push", ActionType::push}, {"shield_until_dead", ActionType::shield_until_dead},
    {"set_phase", ActionType::set_phase}, {"enrage", ActionType::enrage}, {"hazard_map", ActionType::hazard_map},
};
constexpr Named<SpellTarget> kTargets[] = {
    {"victim", SpellTarget::victim}, {"random", SpellTarget::random}, {"farthest", SpellTarget::farthest},
    {"self", SpellTarget::self}, {"lowest_ally", SpellTarget::lowest_ally},
};
constexpr Named<Place::From> kPlaces[] = {
    {"boss", Place::From::boss}, {"home", Place::From::home}, {"victim", Place::From::victim},
    {"random", Place::From::random_player}, {"farthest", Place::From::farthest_player},
    {"each_player", Place::From::each_player},
};
constexpr Named<GroundShape> kShapes[] = {
    {"circle", GroundShape::GROUND_CIRCLE}, {"ring", GroundShape::GROUND_RING},
    {"line", GroundShape::GROUND_LINE}, {"cone", GroundShape::GROUND_CONE},
};
constexpr Named<GroundStyle> kStyles[] = {
    {"danger", GroundStyle::GROUND_DANGER}, {"safe", GroundStyle::GROUND_SAFE}, {"fire", GroundStyle::GROUND_FIRE},
    {"poison", GroundStyle::GROUND_POISON}, {"water", GroundStyle::GROUND_WATER}, {"shadow", GroundStyle::GROUND_SHADOW},
    {"holy", GroundStyle::GROUND_HOLY}, {"ink", GroundStyle::GROUND_INK},
};
constexpr Named<DamageSchool> kSchools[] = {  // the names of the spell files (06)
    {"PHYSICAL", DamageSchool::physical}, {"HOLY", DamageSchool::holy}, {"FIRE", DamageSchool::fire},
    {"NATURE", DamageSchool::nature}, {"FROST", DamageSchool::frost}, {"SHADOW", DamageSchool::shadow},
    {"VEIL", DamageSchool::arcane},
};
constexpr Named<HazardMap::Mode> kModes[] = {
    {"once", HazardMap::Mode::once}, {"loop", HazardMap::Mode::loop}, {"ping_pong", HazardMap::Mode::ping_pong},
};
constexpr Named<Movement> kMovements[] = {
    {"chase", Movement::chase}, {"stay", Movement::stay}, {"home", Movement::home},
};

float radians(float degrees) { return degrees * std::numbers::pi_v<float> / 180.0f; }

std::string trimmed(double v) {
    std::string text = std::to_string(v);
    text.erase(text.find_last_not_of('0') + 1);
    if (!text.empty() && text.back() == '.') text.pop_back();
    return text;
}

// One JSON object being read: remembers which fields were asked for, so that
// done() can complain about the ones nobody knows.
class Reader {
public:
    Reader(const json& node, std::string where, std::vector<std::string>& errors)
        : node_(node), where_(std::move(where)), errors_(errors) {
        if (!node_.is_object()) error("", "must be an object { ... }");
    }

    const std::string& where() const { return where_; }
    std::vector<std::string>& errors() { return errors_; }
    std::string at(const std::string& key) const { return where_.empty() ? key : where_ + "." + key; }
    void error(const std::string& key, const std::string& problem) {
        const std::string path = key.empty() ? where_ : at(key);
        errors_.push_back(path.empty() ? problem : path + ": " + problem);
    }

    // The field, or nullptr if it is not there.
    const json* get(const std::string& key) {
        known_.insert(key);
        if (!node_.is_object()) return nullptr;
        auto it = node_.find(key);
        return it == node_.end() ? nullptr : &*it;
    }
    bool has(const std::string& key) const { return node_.is_object() && node_.contains(key); }

    float number(const std::string& key, float fallback, double low, double high) {
        const json* value = get(key);
        if (!value) return fallback;
        if (!value->is_number()) {
            error(key, "must be a number");
            return fallback;
        }
        const double v = value->get<double>();
        if (v < low || v > high) {
            error(key, "must be between " + trimmed(low) + " and " + trimmed(high) + " (it is " + trimmed(v) + ")");
            return fallback;
        }
        return static_cast<float>(v);
    }
    std::uint32_t whole(const std::string& key, std::uint32_t fallback, std::uint32_t low, std::uint32_t high) {
        const json* value = get(key);
        if (!value) return fallback;
        if (!value->is_number_unsigned()) {
            error(key, "must be a whole number, without decimals or sign");
            return fallback;
        }
        const auto v = value->get<std::uint64_t>();
        if (v < low || v > high) {
            error(key, "must be between " + std::to_string(low) + " and " + std::to_string(high) + " (it is " + std::to_string(v) + ")");
            return fallback;
        }
        return static_cast<std::uint32_t>(v);
    }
    std::uint32_t ms(const std::string& key, std::uint32_t fallback, std::uint32_t low = 0) { return whole(key, fallback, low, kMaxMs); }
    bool flag(const std::string& key, bool fallback = false) {
        const json* value = get(key);
        if (!value) return fallback;
        if (!value->is_boolean()) {
            error(key, "must be true or false");
            return fallback;
        }
        return value->get<bool>();
    }
    std::string text(const std::string& key) {
        const json* value = get(key);
        if (!value) return {};
        if (!value->is_string()) {
            error(key, "must be a text");
            return {};
        }
        return value->get<std::string>();
    }
    void require(const std::string& key) {
        if (!has(key)) error(key, "missing");
    }

    template <class E, std::size_t N>
    std::optional<E> name(const std::string& key, const Named<E> (&table)[N]) {
        if (!get(key)) return std::nullopt;
        const std::string code = text(key);
        for (const auto& entry : table) {
            if (code == entry.name) return entry.value;
        }
        std::string options;
        for (const auto& entry : table) options += (options.empty() ? "" : ", ") + std::string(entry.name);
        error(key, "there is no '" + code + "' (" + options + ")");
        return std::nullopt;
    }

    // Calls fn(element, "where.key[i]") for a list; a single value counts as a list of one if `loose`.
    template <class Fn>
    void each(const std::string& key, Fn fn, bool loose = false) {
        const json* value = get(key);
        if (!value) return;
        if (!value->is_array()) {
            if (loose) fn(*value, at(key));
            else error(key, "must be a list [ ... ]");
            return;
        }
        for (std::size_t i = 0; i < value->size(); ++i) fn((*value)[i], at(key) + "[" + std::to_string(i) + "]");
    }

    void done() {
        if (!node_.is_object()) return;
        for (const auto& [key, value] : node_.items()) {
            if (key != "notes" && !known_.contains(key)) error(key, "unknown field");
        }
    }

private:
    const json& node_;
    std::string where_;
    std::vector<std::string>& errors_;
    std::set<std::string> known_;
};

class Parser {
public:
    Parser(const ScriptReferences& references, std::vector<std::string>& errors) : references_(references), errors_(errors) {}

    BossScript script(const std::string& key, const json& data) {
        BossScript out;
        out.key = key;
        Reader r(data, "", errors_);
        r.text("name");  // for whoever reads the file
        out.place = r.text("place");
        out.arena_radius = r.number("arena_radius", out.arena_radius, 5, kMaxSize);

        // The ids first: set_phase and next may point forwards.
        r.each("phases", [&](const json& node, const std::string& where) {
            const std::string id = node.is_object() && node.contains("id") && node["id"].is_string() ? node["id"].get<std::string>() : "";
            if (id.empty()) errors_.push_back(where + ".id: missing");
            else if (std::find(phase_ids_.begin(), phase_ids_.end(), id) != phase_ids_.end()) errors_.push_back(where + ".id: '" + id + "' is repeated");
            phase_ids_.push_back(id);
        });
        if (phase_ids_.empty()) r.error("phases", "at least one phase is needed");
        if (phase_ids_.size() > 250) r.error("phases", "too many phases");

        out.on_start = actions(r, "on_start");
        out.timers = timers(r, "timers");
        r.each("phases", [&](const json& node, const std::string& where) { out.phases.push_back(phase(node, where, out.phases.size())); });
        words(r, "on_death", out.on_death);
        words(r, "on_reset", out.on_reset);
        r.done();

        for (const auto& [group, where] : shields_) {
            if (!group.empty() && !groups_.contains(group)) errors_.push_back(where + ".group: no summon uses the group '" + group + "'");
            if (group.empty() && !summons_) errors_.push_back(where + ": the script summons nobody");
        }
        return out;
    }

private:
    void words(Reader& r, const std::string& key, std::vector<std::string>& out) {
        r.each(key, [&](const json& node, const std::string& where) {
            if (!node.is_string() || node.get<std::string>().empty() || node.get<std::string>().size() > kMaxText) {
                errors_.push_back(where + ": must be a text of up to 255 bytes");
            } else {
                out.push_back(node.get<std::string>());
            }
        }, true);
    }

    std::size_t phase_index(Reader& r, const std::string& key, std::size_t fallback) {
        if (!r.has(key)) return fallback;
        const std::string id = r.text(key);
        auto it = std::find(phase_ids_.begin(), phase_ids_.end(), id);
        if (it == phase_ids_.end()) {
            r.error(key, "there is no phase '" + id + "'");
            return fallback;
        }
        return static_cast<std::size_t>(it - phase_ids_.begin());
    }

    Phase phase(const json& node, const std::string& where, std::size_t index) {
        Phase p;
        Reader r(node, where, errors_);
        p.id = r.text("id");
        p.health_below_pct = static_cast<std::uint8_t>(r.whole("health_below_pct", 0, 1, 99));
        if (index == 0 && p.health_below_pct != 0) r.error("health_below_pct", "the fight starts in the first phase: health cannot ask for it");
        p.duration_ms = r.ms("duration_ms", 0, 1000);
        p.next = phase_index(r, "next", index + 1);
        if (r.has("next") && p.duration_ms == 0) r.error("next", "only with duration_ms");
        if (p.duration_ms != 0 && p.next >= phase_ids_.size()) r.error("duration_ms", "the last phase needs next");
        p.movement = r.name("movement", kMovements).value_or(Movement::chase);
        p.on_enter = actions(r, "on_enter");
        p.timers = timers(r, "timers");
        r.done();
        return p;
    }

    std::vector<Timer> timers(Reader& parent, const std::string& key) {
        std::vector<Timer> out;
        parent.each(key, [&](const json& node, const std::string& where) {
            Reader r(node, where, errors_);
            Timer t;
            t.every_ms = r.ms("every_ms", 0, 250);
            t.at_ms = r.ms("at_ms", t.every_ms);
            t.times = r.whole("times", 0, 1, 100000);
            if (!r.has("at_ms") && !r.has("every_ms")) r.error("", "needs at_ms, every_ms or both");
            if (r.has("times") && t.every_ms == 0) r.error("times", "only with every_ms");
            t.actions = actions(r, "actions");
            if (t.actions.empty()) r.error("actions", "needs at least one action");
            r.done();
            out.push_back(std::move(t));
        });
        return out;
    }

    std::vector<Action> actions(Reader& parent, const std::string& key) {
        std::vector<Action> out;
        parent.each(key, [&](const json& node, const std::string& where) {
            Reader r(node, where, errors_);
            r.require("action");
            const auto type = r.name("action", kActions);
            if (!type) return;  // without knowing what it is, the rest says nothing
            Action a;
            a.type = *type;
            a.where = where;
            a.delay_ms = r.ms("delay_ms", 0);
            switch (a.type) {
                case ActionType::cast: cast(r, a); break;
                case ActionType::summon: summon(r, a); break;
                case ActionType::say: say(r, a); break;
                case ActionType::zone: zone(r, a); break;
                case ActionType::push: push(r, a); break;
                case ActionType::shield_until_dead: shield(r, a); break;
                case ActionType::set_phase:
                    r.require("phase");
                    a.phase = phase_index(r, "phase", 0);
                    break;
                case ActionType::enrage: enrage(r, a); break;
                case ActionType::hazard_map: hazard_map(r, a); break;
            }
            r.done();
            out.push_back(std::move(a));
        });
        return out;
    }

    std::uint32_t spell(Reader& r, const std::string& key) {
        const auto id = r.whole(key, 0, 1, 0xFFFF'FFFF);
        if (id != 0 && references_.spell && !references_.spell(id)) r.error(key, "there is no spell " + std::to_string(id) + " in s06_spells/spells");
        return id;
    }

    void cast(Reader& r, Action& a) {
        r.require("spell_id");
        a.spell_id = spell(r, "spell_id");
        a.target = r.name("target", kTargets).value_or(SpellTarget::victim);
        a.wait_ms = r.ms("wait_ms", a.wait_ms);
    }

    void summon(Reader& r, Action& a) {
        r.require("entry");
        a.entry = r.whole("entry", 0, 1, 0xFFFF'FFFF);
        if (a.entry != 0 && references_.creature && !references_.creature(a.entry)) r.error("entry", "there is no creature " + std::to_string(a.entry));
        a.zone.at = places(r, "at", Place::From::boss);
        a.level = static_cast<std::uint8_t>(r.whole("level", 0, 1, 63));
        a.max_alive = r.whole("max_alive", 0, 1, 100);
        a.group = r.text("group");
        groups_.insert(a.group);
        summons_ = true;
    }

    void say(Reader& r, Action& a) {
        r.require("text");
        a.text = r.text("text");
        if (r.has("text") && (a.text.empty() || a.text.size() > kMaxText)) r.error("text", "must have between 1 and 255 bytes");
        a.yell = r.flag("yell", true);
    }

    void shield(Reader& r, Action& a) {
        a.group = r.text("group");
        a.damage_taken_pct = r.number("damage_taken_pct", 0, 0, 99);
        a.aura = spell(r, "aura");
        shields_.emplace_back(a.group, r.where());
    }

    void enrage(Reader& r, Action& a) {
        a.damage_pct = r.number("damage_pct", 0, 0, 10000);
        a.haste_pct = r.number("haste_pct", 0, 0, 400);
        a.aura = spell(r, "aura");
        if (!r.has("damage_pct") && !r.has("haste_pct")) r.error("", "needs damage_pct, haste_pct or both");
    }

    // ---- areas ---

    void hit(Reader& r, Hit& h) {
        if (const json* damage = r.get("damage")) {
            const bool range = damage->is_array() && damage->size() == 2 && (*damage)[0].is_number_unsigned() && (*damage)[1].is_number_unsigned();
            if (range) {
                h.damage_min = (*damage)[0].get<std::uint32_t>();
                h.damage_max = (*damage)[1].get<std::uint32_t>();
            } else if (damage->is_number_unsigned()) {
                h.damage_min = h.damage_max = damage->get<std::uint32_t>();
            } else {
                r.error("damage", "must be a whole number or [minimum, maximum]");
            }
            if (h.damage_min > h.damage_max) r.error("damage", "the minimum is above the maximum");
        }
        h.damage_pct = r.number("damage_pct", 0, 0, 100);
        h.school = r.name("school", kSchools).value_or(DamageSchool::physical);
        h.spell_id = spell(r, "spell_id");
        h.aura = spell(r, "aura");
        h.knockback = r.number("knockback", 0, 0, 20);
    }

    void timing(Reader& r, Zone& z) {
        z.warn_ms = r.ms("warn_ms", z.warn_ms);
        z.active_ms = r.ms("active_ms", 0);
        z.tick_ms = r.ms("tick_ms", z.tick_ms, 100);
        z.until_reset = r.flag("until_reset");
        if (z.until_reset && r.has("active_ms")) r.error("active_ms", "not with until_reset");
    }

    void shape(Reader& r, Zone& z, GroundStyle default_style) {
        z.safe = r.flag("safe");
        z.style = r.name("style", kStyles).value_or(z.safe ? GroundStyle::GROUND_SAFE : default_style);
        z.at = places(r, "at", Place::From::boss);
        const auto size = [&](const char* key, bool required = true) {
            if (required) r.require(key);
            const float v = r.number(key, 0, 0, kMaxSize);
            if (required && r.has(key) && v <= 0) r.error(key, "must be above 0");
            return v;
        };
        if (!z.shape) return;
        switch (*z.shape) {
            case GroundShape::GROUND_CIRCLE: z.size_a = size("radius"); break;
            case GroundShape::GROUND_RING:
                z.size_a = size("radius");
                z.size_b = size("inner_radius");
                if (z.size_b >= z.size_a) r.error("inner_radius", "must be below radius");
                break;
            case GroundShape::GROUND_LINE:
                z.size_a = size("length");
                z.size_b = size("width");
                break;
            case GroundShape::GROUND_CONE:
                z.size_a = size("length");
                r.require("opening");
                z.size_b = radians(r.number("opening", 90, 5, 360));
                break;
            case GroundShape::GROUND_TILES: break;  // hazard_map
        }
        if (*z.shape == GroundShape::GROUND_LINE || *z.shape == GroundShape::GROUND_CONE) {
            z.angle = angle(r, "angle", Angle::To::victim);
            z.arms = static_cast<std::uint8_t>(r.whole("arms", 1, 1, 16));
        }
    }

    void sweep(Reader& r, Zone& z) {
        const json* node = r.get("sweep");
        if (!node) return;
        Reader s(*node, r.at("sweep"), errors_);
        s.require("steps");
        s.require("step_ms");
        z.steps = s.whole("steps", 1, 2, 1000);
        z.step_ms = s.ms("step_ms", 500, 50);
        z.step_angle = radians(s.number("angle", 0, -360, 360));
        z.step_dx = s.number("dx", 0, -kMaxSize, kMaxSize);
        z.step_dy = s.number("dy", 0, -kMaxSize, kMaxSize);
        z.step_grow = s.number("grow", 0, 0, kMaxSize);
        if (z.step_angle == 0 && z.step_dx == 0 && z.step_dy == 0 && z.step_grow == 0) s.error("", "needs angle, dx, dy or grow");
        s.done();
    }

    void zone(Reader& r, Action& a) {
        Zone& z = a.zone;
        r.require("shape");
        z.shape = r.name("shape", kShapes);
        timing(r, z);
        hit(r, z.hit);
        shape(r, z, GroundStyle::GROUND_DANGER);
        sweep(r, z);
        a.keep = r.flag("keep") || z.until_reset;
        if (!z.hit.harms() && !z.safe) r.error("", "does nothing: needs damage, damage_pct, aura or knockback");
        if (!z.hit.harms() && z.safe) r.error("", "a safe place needs damage, damage_pct, aura or knockback for those outside");
    }

    void push(Reader& r, Action& a) {
        Zone& z = a.zone;
        Push p;
        z.shape = r.name("shape", kShapes);
        z.warn_ms = r.ms("warn_ms", 1500);
        r.require("duration_ms");
        z.active_ms = r.ms("duration_ms", 1000, 50);
        r.require("speed");
        p.speed = r.number("speed", 1, 0.1, 40);
        if (!z.shape && r.has("safe")) r.error("safe", "needs shape");
        shape(r, z, GroundStyle::GROUND_WATER);
        const json* direction = r.get("direction");
        if (!direction) {
            r.error("direction", "missing (degrees, \"away\" or \"toward\")");
        } else if (*direction == "away") {
            p.way = Push::Way::away;
        } else if (*direction == "toward") {
            p.way = Push::Way::toward;
        } else {
            p.direction = angle(r, "direction", Angle::To::fixed);
        }
        z.push = p;
        a.keep = r.flag("keep");
    }

    void hazard_map(Reader& r, Action& a) {
        Zone& z = a.zone;
        HazardMap& h = a.hazard;
        z.shape = GroundShape::GROUND_TILES;
        timing(r, z);
        hit(r, z.hit);
        shape(r, z, GroundStyle::GROUND_DANGER);
        if (r.has("tiles") == r.has("frames")) r.error("", "needs tiles (one drawing) or frames (several), not both");
        std::size_t total = 0;
        const auto drawing = [&](const json& node, const std::string& where) {
            std::vector<HazardMap::Tile> tiles;
            if (!node.is_array() || node.empty()) {
                errors_.push_back(where + ": a drawing is a list of rows of text");
                return;
            }
            for (std::size_t y = 0; y < node.size(); ++y) {
                const std::string at = where + "[" + std::to_string(y) + "]";
                if (!node[y].is_string()) {
                    errors_.push_back(at + ": each row is a text");
                    return;
                }
                const auto row = node[y].get<std::string>();
                for (std::size_t x = 0; x < row.size(); ++x) {
                    if (row[x] == '#') tiles.push_back({static_cast<int>(x), static_cast<int>(y)});
                    else if (row[x] != '.' && row[x] != ' ') {
                        errors_.push_back(at + ": only '#' (marked tile) and '.' or space (free tile)");
                        return;
                    }
                }
                h.width = std::max(h.width, static_cast<int>(row.size()));
            }
            h.height = std::max(h.height, static_cast<int>(node.size()));
            total += tiles.size();
            h.frames.push_back(std::move(tiles));
        };
        if (const json* tiles = r.get("tiles")) drawing(*tiles, r.at("tiles"));
        r.each("frames", drawing);
        if (h.width > 128 || h.height > 128) r.error("", "a drawing is at most 128 x 128 tiles");
        if (!h.frames.empty() && total == 0) r.error("", "no drawing has tiles marked with '#'");
        const std::string anchor = r.text("anchor");
        if (!anchor.empty() && anchor != "center" && anchor != "top_left") r.error("anchor", "must be center or top_left");
        h.centred = anchor != "top_left";
        h.mode = r.name("mode", kModes).value_or(HazardMap::Mode::once);
        h.step_ms = r.ms("step_ms", std::max<std::uint32_t>(z.warn_ms + z.active_ms, 100), 100);
        h.times = r.whole("times", 0, 1, 100000);
        if (r.has("times") && h.mode == HazardMap::Mode::once) r.error("times", "only with mode loop or ping_pong");
        a.keep = r.flag("keep") || z.until_reset;
        if (!z.hit.harms()) r.error("", "does nothing: needs damage, damage_pct, aura or knockback");
    }

    // ---- places and angles ---

    Angle angle(Reader& r, const std::string& key, Angle::To fallback) {
        Angle out;
        out.to = fallback;
        const json* node = r.get(key);
        if (!node) return out;
        if (node->is_number()) {
            out.to = Angle::To::fixed;
            out.offset = radians(node->get<float>());
            return out;
        }
        if (node->is_string()) {
            const auto code = node->get<std::string>();
            if (code == "victim") out.to = Angle::To::victim;
            else if (code == "random_player") out.to = Angle::To::random_player;
            else if (code == "random") out.to = Angle::To::random;
            else r.error(key, "there is no '" + code + "' (degrees, victim, random_player or random)");
            return out;
        }
        r.error(key, "must be a number of degrees, \"victim\", \"random_player\" or \"random\"");
        return out;
    }

    std::vector<Place> places(Reader& r, const std::string& key, Place::From fallback) {
        std::vector<Place> out;
        r.each(key, [&](const json& node, const std::string& where) { out.push_back(place(node, where)); }, true);
        if (r.has(key) && out.empty()) r.error(key, "the list is empty");
        if (out.empty()) {
            Place p;
            p.from = fallback;
            out.push_back(p);
        }
        return out;
    }

    Place place(const json& node, const std::string& where) {
        Place p;
        if (node.is_string()) {
            const json wrapped = {{"from", node}};
            Reader r(wrapped, where, errors_);
            if (const auto from = r.name("from", kPlaces)) p.from = *from;
            return p;
        }
        Reader r(node, where, errors_);
        const int origins = int(r.has("from")) + int(r.has("mark")) + int(r.has("x") || r.has("y"));
        if (origins != 1) r.error("", "a place is from, mark or x and y (one of the three)");
        if (r.has("from")) {
            p.from = r.name("from", kPlaces).value_or(Place::From::boss);
        } else if (r.has("mark")) {
            p.from = Place::From::mark;
            p.mark = r.text("mark");
            p.place = r.text("place");
        } else {
            p.from = Place::From::absolute;
            r.require("x");
            r.require("y");
            p.x = r.number("x", 0, 0, 1e6);
            p.y = r.number("y", 0, 0, 1e6);
        }
        p.dx = r.number("dx", 0, -kMaxSize, kMaxSize);
        p.dy = r.number("dy", 0, -kMaxSize, kMaxSize);
        p.distance = r.number("distance", 0, 0, kMaxSize);
        p.angle = radians(r.number("angle", 0, -360, 360));
        p.scatter = r.number("scatter", 0, 0, kMaxSize);
        p.count = static_cast<std::uint8_t>(r.whole("count", 1, 1, 40));
        if (p.count > 1 && p.scatter <= 0 && p.distance <= 0) r.error("count", "several places need scatter (at random) or distance (in a circle)");
        r.done();
        return p;
    }

    const ScriptReferences& references_;
    std::vector<std::string>& errors_;
    std::vector<std::string> phase_ids_;
    std::set<std::string> groups_;
    bool summons_ = false;
    std::vector<std::pair<std::string, std::string>> shields_;  // group, where
};

}  // namespace

std::optional<SpellTarget> parse_spell_target(const std::string& code) {
    for (const auto& entry : kTargets) {
        if (code == entry.name) return entry.value;
    }
    return std::nullopt;
}

const Phase* BossScript::phase(const std::string& id) const {
    auto it = std::find_if(phases.begin(), phases.end(), [&](const Phase& p) { return p.id == id; });
    return it == phases.end() ? nullptr : &*it;
}

std::optional<BossScript> parse_script(const std::string& key, const json& data, const ScriptReferences& references,
                                       std::vector<std::string>& errors) {
    std::vector<std::string> problems;
    BossScript out = Parser(references, problems).script(key, data);
    for (auto& problem : problems) errors.push_back("script " + key + ": " + problem);
    if (!problems.empty()) return std::nullopt;
    return out;
}

}  // namespace tf::s08
